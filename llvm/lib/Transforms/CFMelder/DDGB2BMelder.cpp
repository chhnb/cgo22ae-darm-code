#include "DDGB2BMelder.h"
#include "CFMelderUtils.h"
#include "InstructionMatch.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Analysis/MemoryLocation.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/GetElementPtrTypeIterator.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/Format.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <vector>

using namespace llvm;

namespace {

// Exact Maximum-Weight Partial Bipartite Matching via 1-indexed Hungarian
// (Jonker-Volgenant / Kuhn-Munkres) algorithm in O(N^2 * M) where
// N = min(Rows, Cols) and M = max(Rows, Cols). Weights <= 0 are treated as
// unmatched (clamped to 0 during assignment, dropped afterward).
static SmallVector<std::pair<unsigned, unsigned>, 32>
solveMaxWeightBipartiteMatching(unsigned Rows, unsigned Cols,
                                const std::vector<double> &Weights) {
  SmallVector<std::pair<unsigned, unsigned>, 32> Result;
  if (Rows == 0 || Cols == 0)
    return Result;

  bool Transposed = (Rows > Cols);
  unsigned N = Transposed ? Cols : Rows;
  unsigned M = Transposed ? Rows : Cols;

  auto rawW = [&](unsigned R, unsigned C) -> double {
    return Transposed ? Weights[C * Cols + R] : Weights[R * Cols + C];
  };

  double MaxW = 0.0;
  for (unsigned I = 0; I < N; ++I)
    for (unsigned J = 0; J < M; ++J)
      MaxW = std::max(MaxW, rawW(I, J));
  if (MaxW <= 1e-9)
    return Result;

  const double INF = 1e18;
  std::vector<double> U(N + 1, 0.0), V(M + 1, 0.0);
  std::vector<unsigned> P(M + 1, 0), Way(M + 1, 0);
  std::vector<double> MinV(M + 1);
  std::vector<uint8_t> Used(M + 1);

  for (unsigned I = 1; I <= N; ++I) {
    P[0] = I;
    unsigned J0 = 0;
    std::fill(MinV.begin(), MinV.end(), INF);
    std::fill(Used.begin(), Used.end(), 0);
    do {
      Used[J0] = 1;
      unsigned I0 = P[J0];
      double Delta = INF;
      unsigned J1 = 0;
      for (unsigned J = 1; J <= M; ++J) {
        if (!Used[J]) {
          double W = std::max(0.0, rawW(I0 - 1, J - 1));
          double Cur = (MaxW - W) - U[I0] - V[J];
          if (Cur < MinV[J]) {
            MinV[J] = Cur;
            Way[J] = J0;
          }
          if (MinV[J] < Delta) {
            Delta = MinV[J];
            J1 = J;
          }
        }
      }
      for (unsigned J = 0; J <= M; ++J) {
        if (Used[J]) {
          U[P[J]] += Delta;
          V[J] -= Delta;
        } else {
          MinV[J] -= Delta;
        }
      }
      J0 = J1;
    } while (P[J0] != 0);
    do {
      unsigned J1 = Way[J0];
      P[J0] = P[J1];
      J0 = J1;
    } while (J0 != 0);
  }

  for (unsigned J = 1; J <= M; ++J) {
    if (P[J] != 0) {
      unsigned R = Transposed ? (J - 1) : (P[J] - 1);
      unsigned C = Transposed ? (P[J] - 1) : (J - 1);
      if (Weights[R * Cols + C] > 1e-9)
        Result.push_back({R, C});
    }
  }
  return Result;
}

} // namespace

#define DEBUG_TYPE "cfmelder"

namespace llvm {

cl::opt<CFMelderB2BMode> B2BMeldingMode(
    "cfmelder-b2b-mode", cl::init(CFMelderB2BMode::SW), cl::Hidden,
    cl::desc("Select B2B melding algorithm (sw = original Smith-Waterman, "
             "ddg = DDG co-scheduling + GPU NetGain + 3-state CodeGen)"),
    cl::values(clEnumValN(CFMelderB2BMode::SW, "sw",
                          "Original DARM Smith-Waterman B2B melding"),
               clEnumValN(CFMelderB2BMode::DDG, "ddg",
                          "DDG co-scheduling + GPU NetGain + 3-state CodeGen")));

cl::opt<bool> SkipUniformBranchInDDG(
    "darm-skip-uniform-branch", cl::init(true), cl::Hidden,
    cl::desc("Skip branches proven uniform by GPUDivergenceAnalysis in DDG mode"));

cl::opt<bool> DumpB2BPlan(
    "darm-dump-b2b-plan", cl::init(false), cl::Hidden,
    cl::desc("Dump detailed DDG B2B merge plan and GPU NetGain breakdown"));

static cl::opt<double> CostSelectUnit(
    "darm-cost-select", cl::init(1.0), cl::Hidden,
    cl::desc("Normalized cost per 32-bit divergent select (v_cndmask_b32)"));

static cl::opt<double> CostSplit1Way(
    "darm-cost-split-1way", cl::init(4.0), cl::Hidden,
    cl::desc("Normalized AMDGPU EXEC mask + branch cost for a 1-way if split"));

static cl::opt<double> CostSplit2Way(
    "darm-cost-split-2way", cl::init(7.0), cl::Hidden,
    cl::desc("Normalized AMDGPU EXEC mask + branch cost for a 2-way if-else split"));

static cl::opt<double> CostSpecFactor(
    "darm-cost-spec-factor", cl::init(0.25), cl::Hidden,
    cl::desc("Resource overhead factor for speculating safe pure I-G insts"));

static cl::opt<double> CostRegWeight(
    "darm-cost-reg-weight", cl::init(0.5), cl::Hidden,
    cl::desc("Per-VGPR penalty weight for peak live register pressure delta"));

static cl::opt<int> RegDeltaThreshold(
    "darm-reg-delta-thresh", cl::init(4), cl::Hidden,
    cl::desc("VGPR delta above which steep occupancy penalty applies"));

static cl::opt<double> MinNetGainThreshold(
    "darm-min-net-gain", cl::init(1.0), cl::Hidden,
    cl::desc("Minimum GPU NetGain required to commit a B2B merge"));

static cl::opt<bool> EnablePureDiamondFlatten(
    "darm-enable-pure-diamond-flatten", cl::init(true), cl::Hidden,
    cl::desc("Enable bottom-up branchless flattening of divergent pure "
             "diamonds and multi-way GEP/ALU ladders in DDG mode"));

static cl::opt<unsigned> PureFlatMaxBlockInsts(
    "darm-pure-flat-max-insts", cl::init(96), cl::Hidden,
    cl::desc("Maximum non-terminator instructions in a block after pure "
             "diamond/ladder flattening"));

static cl::opt<unsigned> PureFlatMaxSelects(
    "darm-pure-flat-max-selects", cl::init(8), cl::Hidden,
    cl::desc("Maximum non-trivial PHI selects per flattened pure branch"));

static cl::opt<double> PureFlatBranchBenefit(
    "darm-pure-flat-branch-benefit", cl::init(8.0), cl::Hidden,
    cl::desc("AMDGPU EXEC-mask + branch elimination benefit for pure "
             "diamond/ladder flattening"));

static cl::opt<double> CoalesceBonusWeight(
    "darm-coalesce-bonus", cl::init(3.0), cl::Hidden,
    cl::desc("Bonus for merging memory ops on the same underlying object"));

static cl::opt<double> MaxSpecPureCost(
    "darm-max-spec-cost", cl::init(4.0), cl::Hidden,
    cl::desc("Max base cost of a pure instruction eligible for speculation"));

static cl::opt<unsigned> ReadyWindowSize(
    "darm-ready-window", cl::init(64), cl::Hidden,
    cl::desc("Compile-time sliding DDG ready window bound on large basic blocks"));

static cl::opt<unsigned> LargeBlockThreshold(
    "darm-large-block-thresh", cl::init(160), cl::Hidden,
    cl::desc("Block size above which sliding ready window activates"));

static cl::opt<int> SchedVGPRThrottle(
    "darm-sched-vgpr-throttle", cl::init(48), cl::Hidden,
    cl::desc("Live VGPR threshold above which consumer-first scheduling throttles new defs"));

static cl::opt<int> SpecVGPRCap(
    "darm-spec-vgpr-cap", cl::init(64), cl::Hidden,
    cl::desc("Live VGPR cap above which speculative pure I-G emission is paused"));

static cl::opt<int> MaxBlockVGPRPeak(
    "darm-max-block-vgpr-peak", cl::init(64), cl::Hidden,
    cl::desc("AMDGPU VGPR occupancy cliff threshold for legacy fallback"));

static cl::opt<bool> EnableOccupancyAwareCost(
    "darm-enable-occupancy-cost", cl::init(true), cl::Hidden,
    cl::desc("Enable function-wide live-in VGPR + AMDGPU occupancy-tier drop "
             "penalty in DDG NetGain model"));

static cl::opt<double> OccDropWeight(
    "darm-occ-drop-weight", cl::init(80.0), cl::Hidden,
    cl::desc("Penalty multiplier for fractional AMDGPU waves/SIMD occupancy drop"));

static cl::opt<bool> ProtectHotLoopColdPath(
    "darm-protect-hot-loop-cold-path", cl::init(true), cl::Hidden,
    cl::desc("Guard cold LoopDepth==0 merges in kernels containing hot loops "
             "from inflating global VGPR allocation and hurting loop occupancy"));

static cl::opt<unsigned> MaxBranchSplitsPerBlock(
    "darm-max-branch-splits", cl::init(16), cl::Hidden,
    cl::desc("Reject a single B2B merge if it shatters 1 divergent branch "
             "into more than this many EXEC-mask branch splits"));

static cl::opt<bool> AuditDDGScheduler(
    "darm-audit-ddg", cl::init(false), cl::Hidden,
    cl::desc("Emit structured audit counters for DDG matching & branch coalescing"));

static cl::opt<bool> EnableBranchCoalescing(
    "darm-coalesce-branches", cl::init(true), cl::Hidden,
    cl::desc("Coalesce legally reorderable fragmented BRANCH segments using "
             "exact DDG reachability partitioning"));

static cl::opt<bool> EnableAcyclicSeedGrow(
    "darm-acyclic-seed-grow", cl::init(true), cl::Hidden,
    cl::desc("Enforce contracted-DAG acyclicity in Seed-and-Grow and use "
             "symmetric lagging-side deadlock recovery"));

static cl::opt<bool> EnableMWBMSeedMatch(
    "darm-mwbm-match", cl::init(true), cl::Hidden,
    cl::desc("Use Sub-DAG-weighted Hungarian Maximum-Weight Bipartite Matching "
             "with anchor-respecting acyclic chain growing"));

static cl::opt<bool> EnableFrankWolfeQAP(
    "darm-qap-fw", cl::init(true), cl::Hidden,
    cl::desc("Solve Acyclic-QAP matching via bidirectional Frank-Wolfe "
             "iterative linear assignment (bucketed Hungarian, zero decay constants)"));

static cl::opt<bool> EnableExactQAPOracle(
    "darm-qap-exact", cl::init(true), cl::Hidden,
    cl::desc("Branch B: Exact Acyclic-QAP Branch-and-Bound Oracle with "
             "bucketed Hungarian upper bounds and contracted-DAG acyclicity"));

static cl::opt<unsigned> ExactQAPMaxInsts(
    "darm-qap-exact-max-n", cl::init(64), cl::Hidden,
    cl::desc("Maximum max(NL, NR) block size to run Exact Acyclic-QAP B&B"));

static cl::opt<unsigned> ExactQAPNodeBudget(
    "darm-qap-exact-budget", cl::init(100000), cl::Hidden,
    cl::desc("Maximum Branch-and-Bound nodes per block pair for Exact QAP"));

static cl::opt<bool> AuditExactQAPOracle(
    "darm-qap-exact-audit", cl::init(false), cl::Hidden,
    cl::desc("Emit ORACLE_EXACT optimality-gap certificates per block pair"));

} // namespace llvm

//===----------------------------------------------------------------------===//
// Debug printing helpers
//===----------------------------------------------------------------------===//

void B2BCostBreakdown::print(raw_ostream &OS) const {
  OS << "  [DDG-B2B NetGain Breakdown]\n";
  OS << "    DivBenefit      : +" << format("%.2f", DivBenefit) << "\n";
  OS << "    SelectCost      : -" << format("%.2f", SelectCost)
     << " (" << NumSelects << " selects, " << NumCommutativeSwaps
     << " comm-swaps)\n";
  OS << "    SplitCostDelta  : " << (SplitCostDelta >= 0 ? "-" : "+")
     << format("%.2f", std::abs(SplitCostDelta))
     << " (1-way=" << NumBranch1Way << ", 2-way=" << NumBranch2Way << ")\n";
  OS << "    SpecCost        : -" << format("%.2f", SpecCost)
     << " (specL=" << NumSpecL << ", specR=" << NumSpecR << ")\n";
  OS << "    RegPressureCost : -" << format("%.2f", RegPressureCost)
     << " (VGPR: liveIn=" << LiveAcrossVGPR << " + local " << PeakVGPROrig
     << " -> " << PeakVGPRNew << ", waves/SIMD: " << WavesOrig << " -> "
     << WavesNew << ")\n";
  OS << "    MergedPairs     : " << NumMerged << "\n";
  OS << "    => TotalNetGain : " << format("%.2f", getNetGain())
     << " (threshold=" << format("%.2f", (double)MinNetGainThreshold) << ")\n";
}

bool B2BPlan::isProfitable() const {
  unsigned TotalSplits = Cost.NumBranch1Way + Cost.NumBranch2Way;
  if (Cost.NumMerged == 0 && TotalSplits > 0)
    return false;
  if (TotalSplits > MaxBranchSplitsPerBlock)
    return false;
  return Cost.getNetGain() >= MinNetGainThreshold;
}

void B2BPlan::print(raw_ostream &OS) const {
  OS << "=== DDG B2B Plan: " << LeftBB->getName() << " <-> "
     << RightBB->getName()
     << (IsCanonicalDiamond ? " [CanonicalDiamond]" : " [RegionBlockPair]")
     << " ===\n";
  for (unsigned S = 0; S < Segments.size(); ++S) {
    const auto &Seg = Segments[S];
    if (!Seg.IsBranch) {
      OS << "  Segment #" << S << " [SHARED] (" << Seg.SharedSteps.size()
         << " steps):\n";
      for (const auto &St : Seg.SharedSteps) {
        if (St.StepKind == B2BStep::MERGE) {
          OS << "    MERGE" << (St.SwapRightOperands ? "(SWAP)" : "") << ":\n"
             << "      L:" << *St.LeftI << "\n"
             << "      R:" << *St.RightI << "\n";
        } else if (St.StepKind == B2BStep::SPECULATE_L) {
          OS << "    SPEC_L:" << *St.LeftI << "\n";
        } else {
          OS << "    SPEC_R:" << *St.RightI << "\n";
        }
      }
    } else {
      OS << "  Segment #" << S << " [BRANCH "
         << ((!Seg.BranchLeftInsts.empty() && !Seg.BranchRightInsts.empty())
                 ? "2-WAY"
                 : "1-WAY")
         << "] (L=" << Seg.BranchLeftInsts.size()
         << ", R=" << Seg.BranchRightInsts.size() << "):\n";
      for (auto *I : Seg.BranchLeftInsts)
        OS << "    BR_L:" << *I << "\n";
      for (auto *I : Seg.BranchRightInsts)
        OS << "    BR_R:" << *I << "\n";
    }
  }
  Cost.print(OS);
}

//===----------------------------------------------------------------------===//
// Internal DDG representation
//===----------------------------------------------------------------------===//

namespace {

struct BlockDDG {
  BasicBlock *BB = nullptr;
  SmallVector<Instruction *, 32> Insts;
  DenseMap<const Instruction *, unsigned> InstToIdx;
  SmallVector<SmallVector<unsigned, 4>, 32> Succs;
  SmallVector<SmallVector<unsigned, 4>, 32> Preds;
  SmallVector<unsigned, 32> InDegree;
  // Total users of each instruction (inside BB + outside BB) for live tracking
  SmallVector<unsigned, 32> TotalUseCount;
  // Number of users OUTSIDE this BB (e.g., MergeBB PHIs)
  SmallVector<unsigned, 32> ExternalUseCount;

  void build(BasicBlock *Block, AAResults *AA) {
    BB = Block;
    for (Instruction &I : *BB) {
      if (isa<PHINode>(&I) || I.isTerminator())
        continue;
      unsigned Idx = Insts.size();
      Insts.push_back(&I);
      InstToIdx[&I] = Idx;
    }

    unsigned N = Insts.size();
    Succs.resize(N);
    Preds.resize(N);
    InDegree.assign(N, 0);
    TotalUseCount.assign(N, 0);
    ExternalUseCount.assign(N, 0);

    auto addEdge = [&](unsigned U, unsigned V) {
      if (U >= V)
        return;
      if (std::find(Succs[U].begin(), Succs[U].end(), V) != Succs[U].end())
        return;
      Succs[U].push_back(V);
      Preds[V].push_back(U);
      InDegree[V]++;
    };

    // 1. SSA data-dependence edges and use counts
    for (unsigned V = 0; V < N; ++V) {
      Instruction *InstV = Insts[V];
      for (Use &Op : InstV->operands()) {
        if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
          auto It = InstToIdx.find(OpI);
          if (It != InstToIdx.end()) {
            addEdge(It->second, V);
          }
        }
      }
      for (User *Usr : InstV->users()) {
        TotalUseCount[V]++;
        auto *UsrI = dyn_cast<Instruction>(Usr);
        if (!UsrI || UsrI->getParent() != BB || UsrI->isTerminator())
          ExternalUseCount[V]++;
      }
    }

    // 2. Alias-aware memory & side-effect dependence edges
    auto isMemBarrierOrOpaque = [](const Instruction *I) -> bool {
      if (auto *CB = dyn_cast<CallBase>(I)) {
        if (CB->isConvergent() || CB->mayHaveSideEffects() ||
            CB->mayReadOrWriteMemory())
          return true;
      }
      if (isa<FenceInst>(I) || isa<AtomicRMWInst>(I) ||
          isa<AtomicCmpXchgInst>(I) || I->mayThrow())
        return true;
      if (auto *LI = dyn_cast<LoadInst>(I))
        return LI->isVolatile() || LI->isAtomic();
      if (auto *SI = dyn_cast<StoreInst>(I))
        return SI->isVolatile() || SI->isAtomic();
      // Trapping / UB-on-execute instructions (e.g. sdiv/udiv/srem/urem)
      // must stay ordered relative to memory ops, calls, and barriers.
      if (!isSafeToSpeculativelyExecute(I))
        return true;
      return I->mayHaveSideEffects();
    };

    SmallVector<unsigned, 16> MemNodes;
    for (unsigned I = 0; I < N; ++I) {
      Instruction *Inst = Insts[I];
      bool IsConvergentCall =
          isa<CallBase>(Inst) && cast<CallBase>(Inst)->isConvergent();
      if (Inst->mayReadOrWriteMemory() || Inst->mayHaveSideEffects() ||
          Inst->mayThrow() || IsConvergentCall ||
          !isSafeToSpeculativelyExecute(Inst))
        MemNodes.push_back(I);
    }

    for (unsigned A = 0; A < MemNodes.size(); ++A) {
      unsigned U = MemNodes[A];
      Instruction *InstU = Insts[U];
      bool UOpaque = isMemBarrierOrOpaque(InstU);
      auto LocU = MemoryLocation::getOrNone(InstU);

      for (unsigned B = A + 1; B < MemNodes.size(); ++B) {
        unsigned V = MemNodes[B];
        Instruction *InstV = Insts[V];
        bool VOpaque = isMemBarrierOrOpaque(InstV);

        if (UOpaque || VOpaque) {
          addEdge(U, V);
          continue;
        }

        // Two plain non-volatile/non-atomic loads never conflict!
        if (isa<LoadInst>(InstU) && isa<LoadInst>(InstV))
          continue;

        // At least one is a StoreInst: query AliasAnalysis if available
        auto LocV = MemoryLocation::getOrNone(InstV);
        if (AA && LocU && LocV) {
          if (AA->alias(*LocU, *LocV) == NoAlias)
            continue;
        }
        addEdge(U, V);
      }
    }
  }
};

static bool isCommutativeBinOp(const Instruction *I) {
  return isa<BinaryOperator>(I) && I->isCommutative();
}

/// Estimate peak VGPR pressure when executing a single basic block linearly.
static int estimateSingleBBPeakVGPR(
    const BlockDDG &DDG, const DataLayout &DL,
    const GPUDivergenceAnalysis *GPUDA,
    const SmallPtrSetImpl<const BasicBlock *> &FreshDivergentBBs) {
  DenseMap<const Value *, unsigned> RemainingUses;
  DenseSet<const Value *> LiveSet;
  int CurVGPR = 0;
  int PeakVGPR = 0;

  auto isVGPR = [&](const Value *V) -> bool {
    if (!V || isa<Constant>(V) || isa<BasicBlock>(V) || isa<Function>(V))
      return false;
    int Slots = DDGB2BMelder::getVGPRSlots(V->getType(), DL);
    if (Slots <= 0)
      return false;
    if (GPUDA) {
      auto *VI = dyn_cast<Instruction>(V);
      if ((!VI || !FreshDivergentBBs.count(VI->getParent())) &&
          GPUDA->isUniform(*V))
        return false;
    }
    return true;
  };

  // Count uses inside the BB (+1 if live out)
  for (unsigned Idx = 0; Idx < DDG.Insts.size(); ++Idx) {
    Instruction *I = DDG.Insts[Idx];
    for (Use &Op : I->operands()) {
      Value *V = Op.get();
      if (isVGPR(V)) {
        RemainingUses[V]++;
        // Values defined outside BB are live-in from the start
        auto *OpI = dyn_cast<Instruction>(V);
        if (!OpI || OpI->getParent() != DDG.BB) {
          if (LiveSet.insert(V).second)
            CurVGPR += DDGB2BMelder::getVGPRSlots(V->getType(), DL);
        }
      }
    }
    if (DDG.ExternalUseCount[Idx] > 0 && isVGPR(I))
      RemainingUses[I] += DDG.ExternalUseCount[Idx];
  }
  PeakVGPR = std::max(PeakVGPR, CurVGPR);

  for (unsigned Idx = 0; Idx < DDG.Insts.size(); ++Idx) {
    Instruction *I = DDG.Insts[Idx];
    if (isVGPR(I) && RemainingUses.lookup(I) > 0) {
      if (LiveSet.insert(I).second)
        CurVGPR += DDGB2BMelder::getVGPRSlots(I->getType(), DL);
    }
    PeakVGPR = std::max(PeakVGPR, CurVGPR);

    for (Use &Op : I->operands()) {
      Value *V = Op.get();
      auto It = RemainingUses.find(V);
      if (It != RemainingUses.end()) {
        if (--It->second == 0 && LiveSet.erase(V))
          CurVGPR -= DDGB2BMelder::getVGPRSlots(V->getType(), DL);
      }
    }
  }
  return PeakVGPR;
}

} // namespace

//===----------------------------------------------------------------------===//
// DDGB2BMelder Implementation
//===----------------------------------------------------------------------===//

DDGB2BMelder::DDGB2BMelder(const TargetTransformInfo *TTI,
                           const GPUDivergenceAnalysis *GPUDA, AAResults *AA,
                           const DominatorTree *DT, const LoopInfo *LI)
    : TTI(TTI), GPUDA(GPUDA), AA(AA), DT(DT), LI(LI) {}

GPUOccupancyProfile DDGB2BMelder::getOccupancyProfile(const Function *F) {
  GPUOccupancyProfile P; // Default: AMD GCN / gfx906 (256 VGPRs, gran=4, 10w)
  if (!F || !F->getParent())
    return P;

  Triple TT(F->getParent()->getTargetTriple());
  StringRef CPU = F->getFnAttribute("target-cpu").getValueAsString();
  StringRef Feats = F->getFnAttribute("target-features").getValueAsString();

  if (TT.isNVPTX()) {
    // NVIDIA SM_70 / SM_80 / SM_90: 65536 32-bit regs/SM across 4 warp
    // schedulers -> 512 warp-regs/scheduler, 8-reg/thread granularity, max 16
    // warps/scheduler (12 on sm_75/sm_86/sm_89).
    P.RegsPerSIMD = 512;
    P.Granularity = 8;
    P.MaxRegsPerThread = 255;
    P.MaxWavesPerSIMD =
        (CPU.startswith("sm_75") || CPU.startswith("sm_86") ||
         CPU.startswith("sm_89"))
            ? 12
            : 16;
    P.HighPressureFloor = 200;
    P.ArchName = "nvptx";
    return P;
  }

  if (TT.isAMDGPU() || !CPU.empty()) {
    // AMD CDNA2 / CDNA3 (MI200 gfx90a, MI300 gfx940/941/942):
    // 512 unified VGPRs/SIMD, 8-VGPR granularity, max 8 waves/SIMD.
    if (CPU.startswith("gfx90a") || CPU.startswith("gfx94")) {
      P.RegsPerSIMD = 512;
      P.Granularity = 8;
      P.MaxRegsPerThread = 256;
      P.MaxWavesPerSIMD = 8;
      P.HighPressureFloor = 200;
      P.ArchName = "amdgpu-cdna2+";
      return P;
    }
    // AMD CDNA1 (MI100 gfx908): 256 ArchVGPRs/SIMD, 4-VGPR granularity, max 8w.
    if (CPU.startswith("gfx908")) {
      P.RegsPerSIMD = 256;
      P.Granularity = 4;
      P.MaxRegsPerThread = 256;
      P.MaxWavesPerSIMD = 8;
      P.HighPressureFloor = 100;
      P.ArchName = "amdgpu-cdna1";
      return P;
    }
    // AMD RDNA3 (gfx11xx): 1536 VGPRs/SIMD32 (Wave32, gran=12) or 768 (Wave64,
    // gran=6), max 16 waves/SIMD.
    if (CPU.startswith("gfx11")) {
      bool Wave64 = Feats.contains("+wavefrontsize64");
      P.RegsPerSIMD = Wave64 ? 768 : 1536;
      P.Granularity = Wave64 ? 6 : 12;
      P.MaxRegsPerThread = 256;
      P.MaxWavesPerSIMD = 16;
      P.HighPressureFloor = 200;
      P.ArchName = Wave64 ? "amdgpu-rdna3-w64" : "amdgpu-rdna3-w32";
      return P;
    }
    // AMD RDNA1 / RDNA2 (gfx10xx): 1024 VGPRs/SIMD32 (Wave32, gran=8) or 512
    // (Wave64, gran=4), max 16 waves/SIMD (20 on gfx101x).
    if (CPU.startswith("gfx10")) {
      bool Wave64 = Feats.contains("+wavefrontsize64");
      P.RegsPerSIMD = Wave64 ? 512 : 1024;
      P.Granularity = Wave64 ? 4 : 8;
      P.MaxRegsPerThread = 256;
      P.MaxWavesPerSIMD = CPU.startswith("gfx101") ? 20 : 16;
      P.HighPressureFloor = 200;
      P.ArchName = Wave64 ? "amdgpu-rdna2-w64" : "amdgpu-rdna2-w32";
      return P;
    }
  }
  return P;
}

unsigned DDGB2BMelder::estimateWavesPerSIMD(int VGPRs, const Function *F) {
  GPUOccupancyProfile P = getOccupancyProfile(F);
  if (VGPRs <= 0)
    return P.MaxWavesPerSIMD;
  unsigned Gran = std::max(1u, P.Granularity);
  unsigned Alloc =
      ((static_cast<unsigned>(VGPRs) + Gran - 1) / Gran) * Gran;
  if (Alloc > P.MaxRegsPerThread || Alloc > P.RegsPerSIMD)
    return 1;
  return std::min(P.MaxWavesPerSIMD, std::max(1u, P.RegsPerSIMD / Alloc));
}

unsigned DDGB2BMelder::estimateAMDGPUWavesPerSIMD(int VGPRs) {
  return estimateWavesPerSIMD(VGPRs, nullptr);
}

int DDGB2BMelder::estimateLiveAcrossVGPR(BasicBlock *DivergentBB,
                                         BasicBlock *LeftBB,
                                         BasicBlock *RightBB,
                                         const DominatorTree *DT,
                                         const GPUDivergenceAnalysis *GPUDA,
                                         const LoopInfo *LI) {
  if (!DivergentBB || !DT)
    return 0;
  Function *F = DivergentBB->getParent();
  if (!F)
    return 0;
  const DataLayout &DL = F->getParent()->getDataLayout();
  const Loop *DivLoop = LI ? LI->getLoopFor(DivergentBB) : nullptr;

  int LiveThrough = 0;
  int LiveInArmsOnly = 0;

  // Walk the dominator chain from DivergentBB up to EntryBB (O(DomDepth)).
  for (DomTreeNode *Node = DT->getNode(DivergentBB); Node;
       Node = Node->getIDom()) {
    BasicBlock *BB = Node->getBlock();
    if (!BB || BB == LeftBB || BB == RightBB)
      continue;
    bool DefOutsideDivLoop = DivLoop && !DivLoop->contains(BB);
    for (Instruction &I : *BB) {
      if (I.isTerminator() || I.getType()->isVoidTy())
        continue;
      // Zero-cost SSA casts and address-calculation GEPs (which fold into
      // VMEM/LDS offsets or rematerialize cheaply on AMDGPU) do not occupy
      // distinct persistent physical VGPRs across branches.
      if (isa<BitCastInst>(&I) || isa<AddrSpaceCastInst>(&I) ||
          isa<PtrToIntInst>(&I) || isa<IntToPtrInst>(&I) ||
          isa<GetElementPtrInst>(&I))
        continue;
      int Slots = getVGPRSlots(I.getType(), DL);
      if (Slots <= 0)
        continue;
      if (GPUDA && GPUDA->isUniform(I))
        continue;

      bool UsedOutside = false;
      bool UsedInArms = false;
      for (const User *U : I.users()) {
        auto *UI = dyn_cast<Instruction>(U);
        if (!UI)
          continue;
        const BasicBlock *UseBB = UI->getParent();
        // A loop-invariant value used anywhere inside DivLoop remains live
        // across every block of DivLoop (needed on subsequent iterations).
        if (DefOutsideDivLoop && DivLoop->contains(UseBB)) {
          UsedOutside = true;
          break;
        }
        if (UseBB == LeftBB || UseBB == RightBB) {
          UsedInArms = true;
          continue;
        }
        if (UseBB == DivergentBB)
          continue;
        if (auto *PN = dyn_cast<PHINode>(UI)) {
          for (unsigned K = 0; K < PN->getNumIncomingValues(); ++K) {
            if (PN->getIncomingValue(K) == &I) {
              const BasicBlock *IncBB = PN->getIncomingBlock(K);
              if (IncBB == LeftBB || IncBB == RightBB) {
                UsedInArms = true;
              } else if (IncBB != DivergentBB &&
                         !DT->dominates(IncBB, DivergentBB)) {
                UsedOutside = true;
              }
            }
          }
          continue;
        }
        if (!DT->dominates(UseBB, DivergentBB))
          UsedOutside = true;
      }

      if (UsedOutside)
        LiveThrough += Slots;
      else if (UsedInArms)
        LiveInArmsOnly += Slots;
    }
  }

  // Values used after the merge remain live throughout LeftBB/RightBB;
  // values consumed inside the arms contribute ~half their slots on average.
  return LiveThrough + (LiveInArmsOnly / 2);
}

int DDGB2BMelder::estimateHotLoopPeakVGPR(Function &F, const DominatorTree *DT,
                                          const LoopInfo *LI,
                                          const GPUDivergenceAnalysis *GPUDA) {
  if (!DT || !LI || LI->empty())
    return 0;
  const DataLayout &DL = F.getParent()->getDataLayout();
  int MaxLoopVGPR = 0;
  for (BasicBlock &BB : F) {
    if (LI->getLoopDepth(&BB) == 0)
      continue;
    int LiveIn = estimateLiveAcrossVGPR(&BB, nullptr, nullptr, DT, GPUDA, LI);
    int LocalDefs = 0;
    for (Instruction &I : BB) {
      if (I.isTerminator() || I.getType()->isVoidTy())
        continue;
      if (GPUDA && GPUDA->isUniform(I))
        continue;
      LocalDefs += getVGPRSlots(I.getType(), DL);
    }
    // Conservative estimate of peak concurrent VGPRs in loop block
    int Est = LiveIn + std::min(LocalDefs, 16);
    MaxLoopVGPR = std::max(MaxLoopVGPR, Est);
  }
  return MaxLoopVGPR;
}

int DDGB2BMelder::getCachedHotLoopPeakVGPR(Function &F) const {
  if (CachedHotLoopFunc == &F && CachedHotLoopPeakVGPR >= 0)
    return CachedHotLoopPeakVGPR;
  CachedHotLoopFunc = &F;
  CachedHotLoopPeakVGPR = estimateHotLoopPeakVGPR(F, DT, LI, GPUDA);
  return CachedHotLoopPeakVGPR;
}

bool DDGB2BMelder::isColdPathInHotLoopKernel(BasicBlock *BB,
                                             const LoopInfo *LI) {
  if (!BB || !LI || LI->empty())
    return false;
  return LI->getLoopDepth(BB) == 0;
}

bool DDGB2BMelder::shouldProtectColdPathOccupancy(
    BasicBlock *BB, int LocalPeakNew, int LocalPeakOrig,
    const DominatorTree *DT, const LoopInfo *LI,
    const GPUDivergenceAnalysis *GPUDA, int *CachedHotPeak) {
  if (!ProtectHotLoopColdPath || !EnableOccupancyAwareCost || !DT || !LI)
    return false;
  if (!isColdPathInHotLoopKernel(BB, LI))
    return false;
  if (LocalPeakNew <= LocalPeakOrig)
    return false;

  Function *F = BB->getParent();
  int LiveIn = estimateLiveAcrossVGPR(BB, nullptr, nullptr, DT, GPUDA, LI);
  int TotalOrig = LiveIn + LocalPeakOrig;
  int TotalNew = LiveIn + LocalPeakNew;
  int HotPeak = 0;
  if (CachedHotPeak && *CachedHotPeak >= 0) {
    HotPeak = *CachedHotPeak;
  } else {
    HotPeak = estimateHotLoopPeakVGPR(*F, DT, LI, GPUDA);
    if (CachedHotPeak)
      *CachedHotPeak = HotPeak;
  }
  unsigned WavesOrig = estimateWavesPerSIMD(TotalOrig, F);
  unsigned WavesNew = estimateWavesPerSIMD(TotalNew, F);
  unsigned HotWaves = estimateWavesPerSIMD(HotPeak, F);

  // Protect the hot loop's occupancy tier: reject cold-path VGPR growth that
  // drops below the cold block's own tier when near/above HotPeak, or drops
  // below the hot loop's occupancy tier.
  if (HotPeak > 0 && WavesNew < HotWaves)
    return true;
  if (WavesNew < WavesOrig && (HotPeak <= 0 || TotalNew + 4 >= HotPeak))
    return true;
  return false;
}

int DDGB2BMelder::getVGPRSlots(Type *Ty, const DataLayout &DL) {
  if (!Ty || Ty->isVoidTy() || Ty->isLabelTy() || Ty->isMetadataTy() ||
      Ty->isTokenTy())
    return 0;
  // On AMDGPU, i1 values are wave masks in SGPR/VCC, not VGPRs.
  if (Ty->isIntegerTy(1))
    return 0;
  if (!Ty->isSized())
    return 0;
  uint64_t Bits = DL.getTypeSizeInBits(Ty);
  if (Bits == 0)
    return 0;
  return static_cast<int>((Bits + 31) / 32);
}

bool DDGB2BMelder::canMatchInstructions(Instruction *L, Instruction *R) {
  if (!L || !R)
    return false;
  if (isa<PHINode>(L) || isa<PHINode>(R) || L->isTerminator() ||
      R->isTerminator() || isa<AllocaInst>(L) || isa<AllocaInst>(R) ||
      isa<LandingPadInst>(L) || isa<LandingPadInst>(R) || isa<VAArgInst>(L) ||
      isa<VAArgInst>(R) || isa<FenceInst>(L) || isa<FenceInst>(R))
    return false;
  if (L->getType()->isTokenTy() || R->getType()->isTokenTy())
    return false;

  // Allow merging LoadInst / StoreInst with differing alignments (e.g., align 4
  // vs align 8/16 in unrolled GPU loops); codegen emits min(AlignL, AlignR) and
  // intersects metadata via combineMetadataForCSE.
  if (auto *LI1 = dyn_cast<LoadInst>(L)) {
    auto *LI2 = dyn_cast<LoadInst>(R);
    if (!LI2)
      return false;
    return LI1->getType() == LI2->getType() &&
           LI1->getPointerOperandType() == LI2->getPointerOperandType() &&
           LI1->isVolatile() == LI2->isVolatile() &&
           LI1->getOrdering() == LI2->getOrdering() &&
           LI1->getPointerAddressSpace() == LI2->getPointerAddressSpace() &&
           LI1->getSyncScopeID() == LI2->getSyncScopeID();
  }
  if (auto *SI1 = dyn_cast<StoreInst>(L)) {
    auto *SI2 = dyn_cast<StoreInst>(R);
    if (!SI2)
      return false;
    return SI1->getValueOperand()->getType() ==
               SI2->getValueOperand()->getType() &&
           SI1->getPointerOperandType() == SI2->getPointerOperandType() &&
           SI1->isVolatile() == SI2->isVolatile() &&
           SI1->getOrdering() == SI2->getOrdering() &&
           SI1->getPointerAddressSpace() == SI2->getPointerAddressSpace() &&
           SI1->getSyncScopeID() == SI2->getSyncScopeID();
  }

  if (!InstructionMatch::match(L, R))
    return false;

  // GEP: source element type, pointer address space, and any struct field
  // indices (which MUST remain ConstantInt in LLVM IR) must match.
  if (auto *GEP1 = dyn_cast<GetElementPtrInst>(L)) {
    auto *GEP2 = cast<GetElementPtrInst>(R);
    if (GEP1->getSourceElementType() != GEP2->getSourceElementType() ||
        GEP1->getPointerAddressSpace() != GEP2->getPointerAddressSpace())
      return false;
    auto It1 = gep_type_begin(GEP1);
    auto It2 = gep_type_begin(GEP2);
    for (; It1 != gep_type_end(GEP1) && It2 != gep_type_end(GEP2);
         ++It1, ++It2) {
      if (It1.isStruct() || It2.isStruct()) {
        if (!It1.isStruct() || !It2.isStruct())
          return false;
        if (It1.getOperand() != It2.getOperand())
          return false;
      }
    }
  }

  // ShuffleVector mask must be identical constant mask.
  if (auto *SV1 = dyn_cast<ShuffleVectorInst>(L)) {
    auto *SV2 = cast<ShuffleVectorInst>(R);
    if (SV1->getShuffleMask() != SV2->getShuffleMask())
      return false;
  }

  // CallInst: respect convergent calls, operand bundles, musttail, attributes,
  // token/label args, and immarg parameters (critical for AMDGPU intrinsics!).
  if (auto *CI1 = dyn_cast<CallInst>(L)) {
    auto *CI2 = cast<CallInst>(R);
    if (CI1->isConvergent() || CI2->isConvergent())
      return false;
    if (CI1->hasOperandBundles() || CI2->hasOperandBundles())
      return false;
    if (CI1->isMustTailCall() || CI2->isMustTailCall())
      return false;
    if (CI1->getAttributes() != CI2->getAttributes())
      return false;
    if (CI1->getNumArgOperands() != CI2->getNumArgOperands())
      return false;
    for (unsigned I = 0; I < CI1->getNumArgOperands(); ++I) {
      Value *Arg1 = CI1->getArgOperand(I);
      Value *Arg2 = CI2->getArgOperand(I);
      if (Arg1->getType()->isTokenTy() || Arg2->getType()->isTokenTy() ||
          Arg1->getType()->isLabelTy() || Arg2->getType()->isLabelTy())
        return false;
      if (isa<MetadataAsValue>(Arg1) || isa<MetadataAsValue>(Arg2)) {
        if (Arg1 != Arg2)
          return false;
      }
      if (CI1->paramHasAttr(I, Attribute::ImmArg) ||
          CI2->paramHasAttr(I, Attribute::ImmArg)) {
        if (Arg1 != Arg2)
          return false;
      }
    }
  }

  return true;
}

void DDGB2BMelder::sanitizeSpeculatedInst(Instruction *I) {
  if (!I)
    return;
  I->dropPoisonGeneratingFlags();
  // LLVM 12's dropPoisonGeneratingFlags() does not clear FastMathFlags
  // (nnan / ninf) on FPMathOperators; clear them explicitly.
  if (isa<FPMathOperator>(I)) {
    I->setHasNoNaNs(false);
    I->setHasNoInfs(false);
  }
  I->dropUnknownNonDebugMetadata();
}

void DDGB2BMelder::finalizeMergedInst(Instruction *NewI, Instruction *U,
                                      Instruction *V) {
  NewI->andIRFlags(V);
  if (auto *NewLI = dyn_cast<LoadInst>(NewI)) {
    NewLI->setAlignment(std::min(cast<LoadInst>(U)->getAlign(),
                                 cast<LoadInst>(V)->getAlign()));
  } else if (auto *NewSI = dyn_cast<StoreInst>(NewI)) {
    NewSI->setAlignment(std::min(cast<StoreInst>(U)->getAlign(),
                                 cast<StoreInst>(V)->getAlign()));
  } else if (auto *NewCI = dyn_cast<CallInst>(NewI)) {
    auto *CI1 = cast<CallInst>(U);
    auto *CI2 = cast<CallInst>(V);
    if (CI1->getTailCallKind() == CI2->getTailCallKind() &&
        CI1->getTailCallKind() != CallInst::TCK_MustTail)
      NewCI->setTailCallKind(CI1->getTailCallKind());
    else
      NewCI->setTailCallKind(CallInst::TCK_None);
  }
  combineMetadataForCSE(NewI, V, /*DoesKMove=*/true);
  // LLVM 12's combineMetadataForCSE propagates !invariant.group even if only
  // one arm carried it; keep it only when identical on both arms.
  if (U->getMetadata(LLVMContext::MD_invariant_group) !=
      V->getMetadata(LLVMContext::MD_invariant_group))
    NewI->setMetadata(LLVMContext::MD_invariant_group, nullptr);
}

bool DDGB2BMelder::isCanonicalDiamond(BasicBlock *DivergentBB,
                                      BasicBlock *LeftBB, BasicBlock *RightBB,
                                      BasicBlock *&OutMergeBB) {
  OutMergeBB = nullptr;
  if (!DivergentBB || !LeftBB || !RightBB || LeftBB == RightBB)
    return false;

  auto *DivBr = dyn_cast<BranchInst>(DivergentBB->getTerminator());
  if (!DivBr || !DivBr->isConditional())
    return false;
  if (DivBr->getSuccessor(0) != LeftBB || DivBr->getSuccessor(1) != RightBB)
    return false;

  if (LeftBB->getSinglePredecessor() != DivergentBB ||
      RightBB->getSinglePredecessor() != DivergentBB)
    return false;

  // Require no internal PHIs inside LeftBB / RightBB for canonical diamond
  if (!LeftBB->phis().empty() || !RightBB->phis().empty())
    return false;

  BasicBlock *SuccL = LeftBB->getSingleSuccessor();
  BasicBlock *SuccR = RightBB->getSingleSuccessor();
  if (!SuccL || !SuccR || SuccL != SuccR)
    return false;

  // Terminators must be plain unconditional branches
  auto *BrL = dyn_cast<BranchInst>(LeftBB->getTerminator());
  auto *BrR = dyn_cast<BranchInst>(RightBB->getTerminator());
  if (!BrL || !BrR || !BrL->isUnconditional() || !BrR->isUnconditional())
    return false;

  OutMergeBB = SuccL;
  return true;
}

double DDGB2BMelder::getInstructionBenefit(const Instruction *I) const {
  if (!I || isa<PHINode>(I) || I->isTerminator())
    return 0.0;

  const DataLayout &DL = I->getModule()->getDataLayout();
  double W = 1.0;

  if (auto *LI = dyn_cast<LoadInst>(I)) {
    unsigned AS = LI->getPointerAddressSpace();
    if (AS == 1 || AS == 0)
      W = 10.0; // Global / Flat VMEM
    else if (AS == 5)
      W = 6.0; // Private / Scratch
    else if (AS == 3)
      W = 5.0; // LDS
    else if (AS == 4)
      W = 2.0; // Constant / SMEM
    else
      W = 8.0;
  } else if (auto *SI = dyn_cast<StoreInst>(I)) {
    unsigned AS = SI->getPointerAddressSpace();
    if (AS == 1 || AS == 0)
      W = 10.0;
    else if (AS == 5)
      W = 6.0;
    else if (AS == 3)
      W = 5.0;
    else
      W = 8.0;
  } else if (isa<AtomicRMWInst>(I) || isa<AtomicCmpXchgInst>(I)) {
    W = 12.0;
  } else if (auto *CI = dyn_cast<CallInst>(I)) {
    if (auto *II = dyn_cast<IntrinsicInst>(CI)) {
      switch (II->getIntrinsicID()) {
      case Intrinsic::fma:
      case Intrinsic::fmuladd:
        W = 2.0;
        break;
      case Intrinsic::sqrt:
      case Intrinsic::sin:
      case Intrinsic::cos:
      case Intrinsic::exp:
      case Intrinsic::exp2:
      case Intrinsic::log:
      case Intrinsic::log2:
      case Intrinsic::pow:
      case Intrinsic::powi:
        W = 6.0;
        break;
      case Intrinsic::fabs:
      case Intrinsic::copysign:
      case Intrinsic::minnum:
      case Intrinsic::maxnum:
        W = 1.0;
        break;
      default:
        // Target memory intrinsics (e.g., AMDGPU image.sample / buffer.load /
        // ds_*) execute on VMEM/TMEM/LDS units with full memory latency.
        W = II->mayReadOrWriteMemory() ? 10.0 : 4.0;
        break;
      }
    } else {
      W = 10.0; // General function call
    }
  } else if (isa<GetElementPtrInst>(I) || isa<BitCastInst>(I) ||
             isa<PtrToIntInst>(I) || isa<IntToPtrInst>(I) ||
             isa<AddrSpaceCastInst>(I)) {
    // Address calculations / casts often fold into AMDGPU addressing modes.
    W = 0.5;
  } else if (isa<SelectInst>(I)) {
    // AMDGPU v_cndmask_b32 executes at full VALU rate (1 slot per 32-bit word),
    // even for double/i64 values (2 x v_cndmask_b32, not quarter-rate FP64).
    W = std::max(1.0, static_cast<double>(getVGPRSlots(I->getType(), DL)));
  } else if (I->getOpcode() == Instruction::FDiv ||
             I->getOpcode() == Instruction::UDiv ||
             I->getOpcode() == Instruction::SDiv ||
             I->getOpcode() == Instruction::URem ||
             I->getOpcode() == Instruction::SRem ||
             I->getOpcode() == Instruction::FRem) {
    // 64-bit FP64/i64 div/rem has no native hardware divider on AMDGPU and
    // expands to a 20+ instruction multi-step sequence (~3x 32-bit div cost).
    W = (getVGPRSlots(I->getType(), DL) >= 2) ? 18.0 : 6.0;
  } else {
    if (TTI) {
      int TCost = TTI->getInstructionCost(I, TTI::TCK_RecipThroughput);
      if (TCost >= 0)
        W = std::min(8.0, std::max(0.5, static_cast<double>(TCost)));
    }
    if (I->getType()->isDoubleTy())
      W = std::max(W, 4.0);
    else if (I->getOpcode() == Instruction::Mul)
      W = std::max(W, 1.5);
    else if (I->getOpcode() == Instruction::FMul ||
             I->getOpcode() == Instruction::FAdd ||
             I->getOpcode() == Instruction::FSub)
      W = std::max(W, 1.0);
    else {
      int Slots = getVGPRSlots(I->getType(), DL);
      if (Slots > 1)
        W = std::max(W, static_cast<double>(Slots));
    }
  }

  // Uniform instructions execute on SALU/SMEM without SIMT serialization.
  if (GPUDA && !FreshDivergentBBs.count(I->getParent()) &&
      GPUDA->isUniform(*I))
    W *= 0.2;

  return W;
}

double DDGB2BMelder::getCoalescingBonus(const Instruction *L,
                                        const Instruction *R) const {
  const Value *PtrL = nullptr;
  const Value *PtrR = nullptr;
  unsigned AS = 0;

  if (auto *LI1 = dyn_cast<LoadInst>(L)) {
    auto *LI2 = dyn_cast<LoadInst>(R);
    if (!LI2)
      return 0.0;
    PtrL = LI1->getPointerOperand();
    PtrR = LI2->getPointerOperand();
    AS = LI1->getPointerAddressSpace();
  } else if (auto *SI1 = dyn_cast<StoreInst>(L)) {
    auto *SI2 = dyn_cast<StoreInst>(R);
    if (!SI2)
      return 0.0;
    PtrL = SI1->getPointerOperand();
    PtrR = SI2->getPointerOperand();
    AS = SI1->getPointerAddressSpace();
  } else {
    return 0.0;
  }

  // Coalescing matters most for Global (1), Flat (0), and LDS (3)
  if (AS != 0 && AS != 1 && AS != 3)
    return 0.0;

  const Value *ObjL = getUnderlyingObject(PtrL);
  const Value *ObjR = getUnderlyingObject(PtrR);
  if (ObjL && ObjL == ObjR)
    return CoalesceBonusWeight;

  return 0.0;
}

double DDGB2BMelder::getCostSelectUnit() { return CostSelectUnit; }
double DDGB2BMelder::getCostSplit1Way() { return CostSplit1Way; }
double DDGB2BMelder::getCostSplit2Way() { return CostSplit2Way; }
double DDGB2BMelder::getCostSpecFactor() { return CostSpecFactor; }
double DDGB2BMelder::getMinNetGainThreshold() { return MinNetGainThreshold; }

bool DDGB2BMelder::isSafeToSpeculateUnconditionally(const Instruction *I) {
  if (!I || isa<PHINode>(I) || I->isTerminator())
    return false;
  if (I->getType()->isTokenTy())
    return false;
  if (auto *CB = dyn_cast<CallBase>(I)) {
    if (CB->isConvergent() || CB->hasOperandBundles())
      return false;
    // Reject calls with UB-inducing return/parameter attributes (e.g. nonnull,
    // noundef, dereferenceable, align) that could trigger immediate UB if
    // speculated with unexecuted-path arguments.
    auto hasUBAttr = [&](const AttributeList &Attrs, unsigned Idx) -> bool {
      return Attrs.hasAttribute(Idx, Attribute::NonNull) ||
             Attrs.hasAttribute(Idx, Attribute::NoUndef) ||
             Attrs.hasAttribute(Idx, Attribute::Dereferenceable) ||
             Attrs.hasAttribute(Idx, Attribute::DereferenceableOrNull) ||
             Attrs.hasAttribute(Idx, Attribute::Alignment);
    };
    const AttributeList &Attrs = CB->getAttributes();
    if (hasUBAttr(Attrs, AttributeList::ReturnIndex))
      return false;
    for (unsigned K = 0; K < CB->arg_size(); ++K) {
      if (hasUBAttr(Attrs, AttributeList::FirstArgIndex + K))
        return false;
    }
    if (auto *II = dyn_cast<IntrinsicInst>(CB)) {
      switch (II->getIntrinsicID()) {
      case Intrinsic::ctlz:
      case Intrinsic::cttz:
      case Intrinsic::abs: {
        // Second operand is poison-on-zero / poison-on-int-min flag.
        auto *Flag = dyn_cast<ConstantInt>(II->getArgOperand(1));
        if (!Flag || !Flag->isZero())
          return false;
        break;
      }
      default:
        break;
      }
    }
  }
  if (I->mayReadOrWriteMemory() || I->mayHaveSideEffects() || I->mayThrow())
    return false;
  return isSafeToSpeculativelyExecute(I);
}

bool DDGB2BMelder::canSafelySpeculate(const Instruction *I) const {
  if (!isSafeToSpeculateUnconditionally(I))
    return false;
  // Never speculate expensive GPU div/rem instructions (even if uniform,
  // FP64/i64 div/rem expands to dozens of VALU instructions).
  switch (I->getOpcode()) {
  case Instruction::FDiv:
  case Instruction::UDiv:
  case Instruction::SDiv:
  case Instruction::FRem:
  case Instruction::URem:
  case Instruction::SRem:
    return false;
  default:
    break;
  }
  return getInstructionBenefit(I) <= MaxSpecPureCost;
}

bool DDGB2BMelder::shouldSpeculateUnmatched(Instruction *I) const {
  return canSafelySpeculate(I);
}

//===----------------------------------------------------------------------===//
// Plan Construction: DDG + Seed-and-Grow + Dual Ready-Queue Co-Scheduling
//===----------------------------------------------------------------------===//

B2BPlan DDGB2BMelder::planBlockPair(BasicBlock *LeftBB, BasicBlock *RightBB,
                                    BasicBlock *DivergentBB,
                                    Value *DivergentCond,
                                    BasicBlock *ExplicitMergeBB) {
  B2BPlan Plan;
  Plan.LeftBB = LeftBB;
  Plan.RightBB = RightBB;
  Plan.DivergentBB = DivergentBB;
  Plan.DivergentCond = DivergentCond;
  if (ExplicitMergeBB) {
    Plan.MergeBB = ExplicitMergeBB;
    Plan.IsCanonicalDiamond = true;
  } else {
    Plan.IsCanonicalDiamond =
        isCanonicalDiamond(DivergentBB, LeftBB, RightBB, Plan.MergeBB);
  }

  const DataLayout &DL = LeftBB->getModule()->getDataLayout();

  // 1. Build alias-aware DDGs for both basic blocks
  BlockDDG DDGL, DDGR;
  DDGL.build(LeftBB, AA);
  DDGR.build(RightBB, AA);

  unsigned NL = DDGL.Insts.size();
  unsigned NR = DDGR.Insts.size();

  // Compute baseline peak VGPR pressure (max of executing L or R)
  int PeakL = estimateSingleBBPeakVGPR(DDGL, DL, GPUDA, FreshDivergentBBs);
  int PeakR = estimateSingleBBPeakVGPR(DDGR, DL, GPUDA, FreshDivergentBBs);
  Plan.Cost.PeakVGPROrig = std::max(PeakL, PeakR);

  if (NL == 0 && NR == 0) {
    if (Plan.IsCanonicalDiamond && Plan.MergeBB) {
      DenseSet<std::pair<const Value *, const Value *>> SeenSel;
      for (PHINode &PN : Plan.MergeBB->phis()) {
        int IdxL = PN.getBasicBlockIndex(LeftBB);
        int IdxR = PN.getBasicBlockIndex(RightBB);
        if (IdxL >= 0 && IdxR >= 0) {
          const Value *VL = PN.getIncomingValue(IdxL);
          const Value *VR = PN.getIncomingValue(IdxR);
          if (VL != VR && !isa<UndefValue>(VL) && !isa<UndefValue>(VR) &&
              SeenSel.insert({VL, VR}).second) {
            Plan.Cost.NumSelects++;
            Plan.Cost.SelectCost +=
                CostSelectUnit * getVGPRSlots(PN.getType(), DL);
          }
        }
      }
      Plan.Cost.SplitCostDelta = -CostSplit2Way;
    }
    return Plan;
  }

  // 2. Plan builder parameterized by anchor matching strategy (Seed-and-Grow vs
  //    Sink-First Sub-DAG Hungarian MWBM), reusing the already-built DDGs.
  B2BPlan BasePlanHeader = Plan;
  using PairKey = std::pair<unsigned, unsigned>;

  // Symmetric pair benefit: merging a uniform op with a divergent op cannot
  // save more SIMT divergence than the cheaper (uniform) side's cost, and
  // keeps planBlockPair(L, R) symmetric with planBlockPair(R, L).
  auto getPairBenefit = [&](const Instruction *L, const Instruction *R) -> double {
    return std::min(getInstructionBenefit(L), getInstructionBenefit(R));
  };

  // Seed source A: MergeBB PHI incoming pairs (strongest semantic anchors!)
  DenseSet<PairKey> MergePhiSeedSet;
  if (BasePlanHeader.IsCanonicalDiamond && BasePlanHeader.MergeBB) {
    for (PHINode &PN : BasePlanHeader.MergeBB->phis()) {
      int IdxInL = PN.getBasicBlockIndex(LeftBB);
      int IdxInR = PN.getBasicBlockIndex(RightBB);
      if (IdxInL < 0 || IdxInR < 0)
        continue;
      auto *InstL = dyn_cast<Instruction>(PN.getIncomingValue(IdxInL));
      auto *InstR = dyn_cast<Instruction>(PN.getIncomingValue(IdxInR));
      if (InstL && InstR && InstL->getParent() == LeftBB &&
          InstR->getParent() == RightBB && canMatchInstructions(InstL, InstR)) {
        MergePhiSeedSet.insert({DDGL.InstToIdx[InstL], DDGR.InstToIdx[InstR]});
      }
    }
  }

  auto buildPlanForMode = [&](bool UseMWBM, std::string *AuditOut) -> B2BPlan {
    B2BPlan Plan = BasePlanHeader;
    DenseMap<PairKey, double> AffinityBonus;
    DenseSet<PairKey> PreferredPairs;
    DenseMap<unsigned, unsigned> PreferredPartnerL;
    DenseMap<unsigned, unsigned> PreferredPartnerR;

    // Collect high-value seeds
    struct SeedCandidate {
      unsigned IdxL;
      unsigned IdxR;
      double Priority;
      bool FromMergePhi;
      unsigned SinkTier;
    };
    SmallVector<SeedCandidate, 16> Seeds;
    DenseMap<unsigned, unsigned> MWBMAnchorL;
    DenseMap<unsigned, unsigned> MWBMAnchorR;

    auto getSeedSinkTier = [&](const Instruction *I, bool IsPhi) -> unsigned {
      if (IsPhi)
        return 4;
      if (isa<StoreInst>(I) || isa<AtomicRMWInst>(I) ||
          isa<AtomicCmpXchgInst>(I))
        return 3;
      if (I->getOpcode() == Instruction::FDiv ||
          I->getOpcode() == Instruction::SDiv ||
          I->getOpcode() == Instruction::UDiv || isa<FPToUIInst>(I) ||
          isa<FPToSIInst>(I))
        return 2;
      if (isa<CallInst>(I))
        return (getInstructionBenefit(I) >= 4.0) ? 2 : 0;
      if (isa<LoadInst>(I))
        return 1;
      return 0;
    };

    if (!EnableFrankWolfeQAP && !UseMWBM) {
      for (const auto &P : MergePhiSeedSet) {
        Instruction *InstL = DDGL.Insts[P.first];
        Instruction *InstR = DDGR.Insts[P.second];
        double Prio = getPairBenefit(InstL, InstR) +
                      getCoalescingBonus(InstL, InstR) + 4.0;
        Seeds.push_back({P.first, P.second, Prio, true, 4});
      }
    }

  // Seed source B: High-value instructions (Store, Load, Call, Div, Atomic,
  // and wide >=64-bit FP<->Int casts which lower to multi-op sequences on GPU)
  auto isHighValueSeed = [&](const Instruction *I) -> bool {
    if (isa<StoreInst>(I) || isa<LoadInst>(I) || isa<CallInst>(I) ||
        isa<AtomicRMWInst>(I) || isa<AtomicCmpXchgInst>(I) ||
        I->getOpcode() == Instruction::FDiv ||
        I->getOpcode() == Instruction::SDiv ||
        I->getOpcode() == Instruction::UDiv)
      return true;
    if (isa<FPToUIInst>(I) || isa<FPToSIInst>(I))
      return getVGPRSlots(I->getType(), DL) >= 2;
    return false;
  };

  if (EnableFrankWolfeQAP) {
    // Handled directly by Bidirectional Frank-Wolfe Acyclic-QAP solver below.
  } else if (!UseMWBM) {
    for (unsigned IL = 0; IL < NL; ++IL) {
      Instruction *InstL = DDGL.Insts[IL];
      if (!isHighValueSeed(InstL))
        continue;
      for (unsigned IR = 0; IR < NR; ++IR) {
        Instruction *InstR = DDGR.Insts[IR];
        if (!canMatchInstructions(InstL, InstR))
          continue;
        double Prio =
            getPairBenefit(InstL, InstR) + getCoalescingBonus(InstL, InstR);
        // Slight tie-breaker favoring similar relative positions in block
        double PosDiff = std::abs(static_cast<double>(IL) / std::max(1u, NL) -
                                  static_cast<double>(IR) / std::max(1u, NR));
        Seeds.push_back({IL, IR, Prio - PosDiff, false, 0});
      }
    }

    std::sort(Seeds.begin(), Seeds.end(),
              [](const SeedCandidate &A, const SeedCandidate &B) {
                return A.Priority > B.Priority;
              });
  } else {
    // Sub-DAG-Weighted Hungarian MWBM (Exp 3):
    // 1. Score each candidate seed pair by recursive depth-bounded sub-DAG
    //    operand similarity (captures shared external operands + isomorphic
    //    upstream chains instead of single-node benefit alone).
    // 2. Partition seed instructions by (Opcode, Type) compatibility bucket so
    //    Hungarian runs in O(sum_c N_c^2 * M_c) with the exact same global
    //    optimum as a monolithic matrix.
    // 3. Emit globally optimal MWBM anchors first (sorted by score), followed
    //    by remaining positive-score fallback pairs in case an anchor is
    //    rejected by contracted-DAG acyclicity.
    auto isMWBMSeed = [&](const Instruction *I) -> bool {
      if (isHighValueSeed(I))
        return true;
      // Include expensive FP64 / wide non-select arithmetic (e.g. double
      // fmul/fadd chains in scientific kernels) so pure FP64 sub-DAGs get
      // global structural matching too.
      if (!isa<SelectInst>(I) && getInstructionBenefit(I) >= 4.0)
        return true;
      return false;
    };

    DenseMap<PairKey, double> SubDAGCache;
    std::function<double(unsigned, unsigned)> evalSubDAG =
        [&](unsigned IL, unsigned IR) -> double {
      auto It = SubDAGCache.find({IL, IR});
      if (It != SubDAGCache.end())
        return It->second;
      Instruction *U = DDGL.Insts[IL];
      Instruction *V = DDGR.Insts[IR];
      if (!canMatchInstructions(U, V))
        return -1e6;

      double Base = getPairBenefit(U, V) + getCoalescingBonus(U, V);
      unsigned NumOps = U->getNumOperands();

      auto evalOps = [&](bool Swap) -> double {
        double Delta = 0.0;
        for (unsigned K = 0; K < NumOps; ++K) {
          Value *OpL = U->getOperand(K);
          Value *OpR = V->getOperand((Swap && NumOps == 2) ? (1 - K) : K);
          int Slots = std::max(1, getVGPRSlots(OpL->getType(), DL));
          double SelCost =
              OpL->getType()->isIntegerTy(1) ? (0.5 * CostSelectUnit)
                                             : (CostSelectUnit * Slots);
          if (OpL == OpR) {
            // Shared external value or constant: zero select + structural bonus
            Delta += 0.5 * SelCost;
            continue;
          }
          auto *OpIL = dyn_cast<Instruction>(OpL);
          auto *OpIR = dyn_cast<Instruction>(OpR);
          if (OpIL && OpIR && OpIL->getParent() == LeftBB &&
              OpIR->getParent() == RightBB &&
              canMatchInstructions(OpIL, OpIR)) {
            bool MismatchedSel = false;
            if (isa<SelectInst>(OpIL) && isa<SelectInst>(OpIR) &&
                OpIL->getOperand(0) != OpIR->getOperand(0)) {
              auto *CL = dyn_cast<Instruction>(OpIL->getOperand(0));
              auto *CR = dyn_cast<Instruction>(OpIR->getOperand(0));
              if (!CL || !CR || CL->getParent() != LeftBB ||
                  CR->getParent() != RightBB || !canMatchInstructions(CL, CR))
                MismatchedSel = true;
            }
            if (!MismatchedSel) {
              double Child =
                  evalSubDAG(DDGL.InstToIdx[OpIL], DDGR.InstToIdx[OpIR]);
              if (Child > 0.0) {
                // Upstream chain matches cleanly (avoids select + adds credit)
                Delta += 0.45 * std::min(16.0, Child);
                continue;
              }
            }
          }
          Delta -= SelCost;
        }
        return Delta;
      };

      double BestOps = evalOps(false);
      if (isCommutativeBinOp(U) && NumOps == 2)
        BestOps = std::max(BestOps, evalOps(true));

      double Score = Base + BestOps;
      SubDAGCache[{IL, IR}] = Score;
      return Score;
    };

    // Bucket seed nodes by (Opcode, Type*)
    using BucketKey = std::pair<unsigned, const Type *>;
    std::map<BucketKey, SmallVector<unsigned, 32>> BucketsL, BucketsR;
    DenseSet<unsigned> SeedSetL, SeedSetR;
    for (const auto &P : MergePhiSeedSet) {
      SeedSetL.insert(P.first);
      SeedSetR.insert(P.second);
    }
    for (unsigned IL = 0; IL < NL; ++IL)
      if (isMWBMSeed(DDGL.Insts[IL]) || SeedSetL.count(IL))
        BucketsL[{DDGL.Insts[IL]->getOpcode(), DDGL.Insts[IL]->getType()}]
            .push_back(IL);
    for (unsigned IR = 0; IR < NR; ++IR)
      if (isMWBMSeed(DDGR.Insts[IR]) || SeedSetR.count(IR))
        BucketsR[{DDGR.Insts[IR]->getOpcode(), DDGR.Insts[IR]->getType()}]
            .push_back(IR);

    SmallVector<SeedCandidate, 64> PrimarySeeds;
    SmallVector<SeedCandidate, 64> FallbackSeeds;

    for (const auto &Entry : BucketsL) {
      auto ItR = BucketsR.find(Entry.first);
      if (ItR == BucketsR.end())
        continue;
      const auto &VecL = Entry.second;
      const auto &VecR = ItR->second;
      unsigned Rows = VecL.size();
      unsigned Cols = VecR.size();
      if (Rows == 0 || Cols == 0)
        continue;

      unsigned MinDim = std::min(Rows, Cols);
      unsigned MaxDim = std::max(Rows, Cols);
      bool UseHungarian =
          (static_cast<uint64_t>(MinDim) * MinDim * MaxDim <= 16000000ULL);

      auto computeEdgeWeight = [&](unsigned IL, unsigned IR) -> double {
        Instruction *U = DDGL.Insts[IL];
        Instruction *V = DDGR.Insts[IR];
        if (!canMatchInstructions(U, V))
          return -1.0;
        double W = evalSubDAG(IL, IR);
        if (MergePhiSeedSet.count({IL, IR})) {
          int Slots = std::max(1, getVGPRSlots(U->getType(), DL));
          W += 4.0 + CostSelectUnit * Slots;
        }
        // Light position tie-breaker only for structurally identical sub-DAGs
        // (e.g. unrolled loop iterations), never overriding real isomorphism.
        double PosDiff = std::abs(static_cast<double>(IL) / std::max(1u, NL) -
                                  static_cast<double>(IR) / std::max(1u, NR));
        W -= 0.02 * PosDiff;
        return W;
      };

      if (UseHungarian) {
        std::vector<double> Mat(static_cast<size_t>(Rows) * Cols, -1.0);
        for (unsigned I = 0; I < Rows; ++I) {
          unsigned IL = VecL[I];
          for (unsigned J = 0; J < Cols; ++J) {
            unsigned IR = VecR[J];
            Mat[static_cast<size_t>(I) * Cols + J] = computeEdgeWeight(IL, IR);
          }
        }
        auto Matches = solveMaxWeightBipartiteMatching(Rows, Cols, Mat);
        DenseSet<PairKey> MatchedSet;
        for (const auto &M : Matches) {
          unsigned IL = VecL[M.first];
          unsigned IR = VecR[M.second];
          double W = Mat[static_cast<size_t>(M.first) * Cols + M.second];
          bool IsPhi = MergePhiSeedSet.count({IL, IR});
          unsigned Tier = getSeedSinkTier(DDGL.Insts[IL], IsPhi);
          PrimarySeeds.push_back({IL, IR, W, IsPhi, Tier});
          MatchedSet.insert({IL, IR});
          // Only protect high-value memory/div/call/PHI anchors (Tier >= 1)
          // from being hijacked during backward chain growth; standalone ALU
          // anchors (Tier 0) should yield to high-value chains that own them.
          if (Tier >= 1) {
            MWBMAnchorL[IL] = IR;
            MWBMAnchorR[IR] = IL;
          }
        }
        // Keep top non-matched positive edges as fallback if a primary anchor
        // is rejected by contracted-DAG acyclicity.
        for (unsigned I = 0; I < Rows; ++I) {
          unsigned IL = VecL[I];
          for (unsigned J = 0; J < Cols; ++J) {
            unsigned IR = VecR[J];
            double W = Mat[static_cast<size_t>(I) * Cols + J];
            if (W > 0.0 && !MatchedSet.count({IL, IR})) {
              bool IsPhi = MergePhiSeedSet.count({IL, IR});
              unsigned Tier = getSeedSinkTier(DDGL.Insts[IL], IsPhi);
              FallbackSeeds.push_back({IL, IR, W, IsPhi, Tier});
            }
          }
        }
      } else {
        for (unsigned IL : VecL) {
          for (unsigned IR : VecR) {
            double W = computeEdgeWeight(IL, IR);
            if (W > 0.0) {
              bool IsPhi = MergePhiSeedSet.count({IL, IR});
              unsigned Tier = getSeedSinkTier(DDGL.Insts[IL], IsPhi);
              FallbackSeeds.push_back({IL, IR, W, IsPhi, Tier});
            }
          }
        }
      }
    }

    auto cmpSeed = [](const SeedCandidate &A, const SeedCandidate &B) {
      if (A.SinkTier != B.SinkTier)
        return A.SinkTier > B.SinkTier;
      return A.Priority > B.Priority;
    };
    std::sort(PrimarySeeds.begin(), PrimarySeeds.end(), cmpSeed);
    std::sort(FallbackSeeds.begin(), FallbackSeeds.end(), cmpSeed);
    Seeds.reserve(PrimarySeeds.size() + FallbackSeeds.size());
    Seeds.append(PrimarySeeds.begin(), PrimarySeeds.end());
    Seeds.append(FallbackSeeds.begin(), FallbackSeeds.end());
  }

  // Exact contracted-DAG acyclicity tracker for PreferredPairs:
  // Contracting (u, v) merges u in DDGL and v in DDGR into canonical node u;
  // an unpaired Right node v has canonical ID NL + v. Because the previously
  // accepted contracted graph is acyclic by induction, any cycle introduced by
  // a candidate chain MUST pass through a node in ChainPairs, so 3-color DFS
  // starting from ChainPairs is both necessary and sufficient.
  unsigned AuditSeedContend = 0;
  unsigned AuditGrowContend = 0;
  unsigned AuditChainsOk = 0;
  unsigned AuditDeadlocks = 0;
  SmallVector<int, 32> AcycPartnerL(NL, -1), AcycPartnerR(NR, -1);
  SmallVector<uint32_t, 64> DfsGrayGen(NL + NR, 0), DfsBlackGen(NL + NR, 0);
  uint32_t DfsGen = 0;
  auto chainCreatesCycle = [&](const SmallVectorImpl<PairKey> &Cand) -> bool {
    for (const auto &P : Cand) {
      AcycPartnerL[P.first] = static_cast<int>(P.second);
      AcycPartnerR[P.second] = static_cast<int>(P.first);
    }
    ++DfsGen;
    if (DfsGen == 0) {
      std::fill(DfsGrayGen.begin(), DfsGrayGen.end(), 0);
      std::fill(DfsBlackGen.begin(), DfsBlackGen.end(), 0);
      DfsGen = 1;
    }
    auto canonR = [&](unsigned V) -> unsigned {
      int P = AcycPartnerR[V];
      return (P >= 0) ? static_cast<unsigned>(P) : (NL + V);
    };
    bool HasCycle = false;
    SmallVector<std::pair<unsigned, bool>, 64> Stack;
    for (const auto &P : Cand) {
      unsigned Start = P.first;
      if (DfsBlackGen[Start] == DfsGen)
        continue;
      Stack.clear();
      Stack.push_back({Start, true});
      while (!Stack.empty() && !HasCycle) {
        auto Top = Stack.pop_back_val();
        unsigned C = Top.first;
        if (!Top.second) {
          DfsGrayGen[C] = 0;
          DfsBlackGen[C] = DfsGen;
          continue;
        }
        if (DfsBlackGen[C] == DfsGen)
          continue;
        if (DfsGrayGen[C] == DfsGen) {
          HasCycle = true;
          break;
        }
        DfsGrayGen[C] = DfsGen;
        Stack.push_back({C, false});
        auto visitNext = [&](unsigned Next) -> bool {
          if (DfsGrayGen[Next] == DfsGen) {
            HasCycle = true;
            return false;
          }
          if (DfsBlackGen[Next] != DfsGen)
            Stack.push_back({Next, true});
          return true;
        };
        if (C < NL) {
          for (unsigned SuccL : DDGL.Succs[C])
            if (!visitNext(SuccL))
              break;
          if (!HasCycle && AcycPartnerL[C] >= 0) {
            unsigned VR = static_cast<unsigned>(AcycPartnerL[C]);
            for (unsigned SuccR : DDGR.Succs[VR])
              if (!visitNext(canonR(SuccR)))
                break;
          }
        } else {
          unsigned VR = C - NL;
          for (unsigned SuccR : DDGR.Succs[VR])
            if (!visitNext(canonR(SuccR)))
              break;
        }
      }
      if (HasCycle)
        break;
    }
    if (HasCycle) {
      for (const auto &P : Cand) {
        AcycPartnerL[P.first] = -1;
        AcycPartnerR[P.second] = -1;
      }
    }
    return HasCycle;
  };

  if (EnableFrankWolfeQAP) {
    //===------------------------------------------------------------------===//
    // Branch A: Exact Acyclic-QAP Relaxation via Bidirectional Frank-Wolfe
    //           (Iterative Reweighted Bucketed Hungarian, zero decay constants)
    //
    // Objective:
    //   F(X) = sum_{u,v} c_{u,v} X_{u,v}
    //        + sum_{u,v} sum_k Sel_{u,k} * X_{u,v} * X_{op_k(u), op_k(v)}
    // where c_{u,v} = Ben(u,v) + Coalesce(u,v) + MergePhiBonus(u,v)
    //               - sum_{k: op_k(u) != op_k(v)} Sel_{u,k} - eps * PosDiff.
    //===------------------------------------------------------------------===//
    auto opSelectCost = [&](const Value *V) -> double {
      if (V->getType()->isIntegerTy(1))
        return 0.5 * CostSelectUnit;
      return CostSelectUnit * std::max(1, getVGPRSlots(V->getType(), DL));
    };

    auto isMismatchedExtSelect = [&](const Instruction *U,
                                     const Instruction *V) -> bool {
      if (!isa<SelectInst>(U) || !isa<SelectInst>(V))
        return false;
      if (U->getOperand(0) == V->getOperand(0))
        return false;
      auto *CL = dyn_cast<Instruction>(U->getOperand(0));
      auto *CR = dyn_cast<Instruction>(V->getOperand(0));
      if (!CL || !CR || CL->getParent() != LeftBB ||
          CR->getParent() != RightBB || !canMatchInstructions(CL, CR))
        return true;
      return false;
    };

    // 1. Partition ALL block instructions into (Opcode, Type*) compatibility
    //    buckets so Hungarian linear assignment is exact and O(sum_c N_c^2 M_c).
    using BucketKey = std::pair<unsigned, const Type *>;
    std::map<BucketKey, unsigned> BucketMap;
    struct FWBucket {
      SmallVector<unsigned, 32> NodesL;
      SmallVector<unsigned, 32> NodesR;
      unsigned Rows = 0, Cols = 0;
      bool UseHungarian = false;
      std::vector<uint8_t> Compat;
      std::vector<double> BaseGain;
      std::vector<double> LinearC;
      std::vector<double> OptimisticC;
      std::vector<double> Grad;
    };
    SmallVector<FWBucket, 16> Buckets;
    SmallVector<std::pair<int, unsigned>, 64> LocL(NL, {-1, 0});
    SmallVector<std::pair<int, unsigned>, 64> LocR(NR, {-1, 0});

    for (unsigned IL = 0; IL < NL; ++IL) {
      BucketKey BK{DDGL.Insts[IL]->getOpcode(), DDGL.Insts[IL]->getType()};
      auto It = BucketMap.find(BK);
      unsigned BIdx;
      if (It == BucketMap.end()) {
        BIdx = Buckets.size();
        BucketMap[BK] = BIdx;
        Buckets.emplace_back();
      } else {
        BIdx = It->second;
      }
      LocL[IL] = {static_cast<int>(BIdx),
                  static_cast<unsigned>(Buckets[BIdx].NodesL.size())};
      Buckets[BIdx].NodesL.push_back(IL);
    }
    for (unsigned IR = 0; IR < NR; ++IR) {
      BucketKey BK{DDGR.Insts[IR]->getOpcode(), DDGR.Insts[IR]->getType()};
      auto It = BucketMap.find(BK);
      if (It == BucketMap.end())
        continue;
      unsigned BIdx = It->second;
      LocR[IR] = {static_cast<int>(BIdx),
                  static_cast<unsigned>(Buckets[BIdx].NodesR.size())};
      Buckets[BIdx].NodesR.push_back(IR);
    }

    // Precompute in-block SSA operand & user adjacency for O(1) sparse scatter
    struct OpEdge {
      unsigned DefIdx;
      unsigned Slot;
      double SelCost;
    };
    struct UserEdge {
      unsigned UserIdx;
      unsigned Slot;
      double SelCost;
    };
    SmallVector<SmallVector<OpEdge, 3>, 64> InOpsL(NL), InOpsR(NR);
    SmallVector<SmallVector<UserEdge, 4>, 64> InUsersL(NL), InUsersR(NR);
    for (unsigned IL = 0; IL < NL; ++IL) {
      Instruction *U = DDGL.Insts[IL];
      DenseSet<unsigned> SeenDef;
      for (unsigned K = 0; K < U->getNumOperands(); ++K) {
        if (auto *OpI = dyn_cast<Instruction>(U->getOperand(K))) {
          if (OpI->getParent() == LeftBB) {
            unsigned DIdx = DDGL.InstToIdx[OpI];
            double SC = opSelectCost(OpI);
            InOpsL[IL].push_back({DIdx, K, SC});
            if (SeenDef.insert(DIdx).second)
              InUsersL[DIdx].push_back({IL, K, SC});
          }
        }
      }
    }
    for (unsigned IR = 0; IR < NR; ++IR) {
      Instruction *V = DDGR.Insts[IR];
      DenseSet<unsigned> SeenDef;
      for (unsigned K = 0; K < V->getNumOperands(); ++K) {
        if (auto *OpI = dyn_cast<Instruction>(V->getOperand(K))) {
          if (OpI->getParent() == RightBB) {
            unsigned DIdx = DDGR.InstToIdx[OpI];
            double SC = opSelectCost(OpI);
            InOpsR[IR].push_back({DIdx, K, SC});
            if (SeenDef.insert(DIdx).second)
              InUsersR[DIdx].push_back({IR, K, SC});
          }
        }
      }
    }

    // 2. Initialize exact LinearC, BaseGain, and optimistic Iter-0 upper bound
    //    Also index external (non-in-block) operands for exact select-caching
    //    submodular amortization: a select(cond, a, b) reused by k merged pairs
    //    costs Sel(a, b) ONCE total, not k times.
    SmallVector<uint8_t, 64> CanSpecL(NL, 0), CanSpecR(NR, 0);
    for (unsigned IL = 0; IL < NL; ++IL)
      CanSpecL[IL] = canSafelySpeculate(DDGL.Insts[IL]) ? 1 : 0;
    for (unsigned IR = 0; IR < NR; ++IR)
      CanSpecR[IR] = canSafelySpeculate(DDGR.Insts[IR]) ? 1 : 0;

    DenseMap<const Value *, SmallVector<std::pair<unsigned, unsigned>, 4>>
        ExtUsersL, ExtUsersR;
    DenseMap<const Value *, unsigned> ExtCountL, ExtCountR;
    auto isInBlockInst = [](const Value *V, const BasicBlock *BB) -> bool {
      auto *I = dyn_cast<Instruction>(V);
      return I && I->getParent() == BB;
    };
    for (unsigned IL = 0; IL < NL; ++IL) {
      Instruction *U = DDGL.Insts[IL];
      DenseSet<const Value *> SeenV;
      for (unsigned K = 0; K < U->getNumOperands(); ++K) {
        Value *Op = U->getOperand(K);
        if (isa<UndefValue>(Op) || isInBlockInst(Op, LeftBB))
          continue;
        ExtUsersL[Op].push_back({IL, K});
        if (SeenV.insert(Op).second)
          ExtCountL[Op]++;
      }
    }
    for (unsigned IR = 0; IR < NR; ++IR) {
      Instruction *V = DDGR.Insts[IR];
      DenseSet<const Value *> SeenV;
      for (unsigned K = 0; K < V->getNumOperands(); ++K) {
        Value *Op = V->getOperand(K);
        if (isa<UndefValue>(Op) || isInBlockInst(Op, RightBB))
          continue;
        ExtUsersR[Op].push_back({IR, K});
        if (SeenV.insert(Op).second)
          ExtCountR[Op]++;
      }
    }

    for (auto &B : Buckets) {
      B.Rows = B.NodesL.size();
      B.Cols = B.NodesR.size();
      if (B.Rows == 0 || B.Cols == 0)
        continue;
      unsigned MinD = std::min(B.Rows, B.Cols);
      unsigned MaxD = std::max(B.Rows, B.Cols);
      // Cap dense matrix size only on extreme >1400x1400 single-opcode buckets
      if (static_cast<uint64_t>(B.Rows) * B.Cols > 2000000ULL) {
        B.Rows = 0;
        B.Cols = 0;
        continue;
      }
      B.UseHungarian =
          (static_cast<uint64_t>(MinD) * MinD * MaxD <= 16000000ULL);
      size_t Sz = static_cast<size_t>(B.Rows) * B.Cols;
      B.Compat.assign(Sz, 0);
      B.BaseGain.assign(Sz, -1e6);
      B.LinearC.assign(Sz, -1e6);
      B.OptimisticC.assign(Sz, -1e6);
      B.Grad.assign(Sz, -1e6);

      for (unsigned I = 0; I < B.Rows; ++I) {
        unsigned IL = B.NodesL[I];
        Instruction *U = DDGL.Insts[IL];
        unsigned NumOps = U->getNumOperands();
        bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
        for (unsigned J = 0; J < B.Cols; ++J) {
          unsigned IR = B.NodesR[J];
          Instruction *V = DDGR.Insts[IR];
          if (!canMatchInstructions(U, V) || isMismatchedExtSelect(U, V))
            continue;
          size_t Cell = static_cast<size_t>(I) * B.Cols + J;
          B.Compat[Cell] = 1;

          // Exact marginal linear benefit matching computePlanNetGain:
          // merging (U, V) earns DivBenefit + CoalesceBonus AND avoids the
          // SpecCost penalty of speculating U and V independently.
          double Base = getPairBenefit(U, V) + getCoalescingBonus(U, V);
          if (CanSpecL[IL])
            Base += CostSpecFactor * getInstructionBenefit(U);
          if (CanSpecR[IR])
            Base += CostSpecFactor * getInstructionBenefit(V);
          if (MergePhiSeedSet.count({IL, IR})) {
            Base += opSelectCost(U);
          }
          double PosDiff = std::abs(static_cast<double>(IL) / std::max(1u, NL) -
                                    static_cast<double>(IR) / std::max(1u, NR));
          Base -= 0.02 * PosDiff;

          auto calcPenalties = [&](bool Swap) -> std::pair<double, double> {
            double FullSel = 0.0, OptSel = 0.0;
            DenseSet<std::pair<const Value *, const Value *>> SeenOp;
            for (unsigned K = 0; K < NumOps; ++K) {
              Value *OpL = U->getOperand(K);
              Value *OpR = V->getOperand((Swap && Comm2) ? (1 - K) : K);
              if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
                continue;
              if (!SeenOp.insert({OpL, OpR}).second)
                continue;
              double SC = opSelectCost(OpL);
              FullSel += SC;
              auto *OpIL = dyn_cast<Instruction>(OpL);
              auto *OpIR = dyn_cast<Instruction>(OpR);
              bool CanMatchOps =
                  (OpIL && OpIR && OpIL->getParent() == LeftBB &&
                   OpIR->getParent() == RightBB &&
                   canMatchInstructions(OpIL, OpIR) &&
                   !isMismatchedExtSelect(OpIL, OpIR));
              if (!CanMatchOps) {
                // External operand pair reused across multiple instructions
                // only pays a single cached select amortized over its uses.
                unsigned Mult = 1;
                if (!isInBlockInst(OpL, LeftBB) &&
                    !isInBlockInst(OpR, RightBB)) {
                  Mult = std::max(1u, std::min(ExtCountL.lookup(OpL),
                                               ExtCountR.lookup(OpR)));
                }
                OptSel += SC / static_cast<double>(Mult);
              }
            }
            return {FullSel, OptSel};
          };

          auto P0 = calcPenalties(false);
          double BestFull = P0.first, BestOpt = P0.second;
          if (Comm2) {
            auto P1 = calcPenalties(true);
            BestFull = std::min(BestFull, P1.first);
            BestOpt = std::min(BestOpt, P1.second);
          }
          B.BaseGain[Cell] = Base;
          B.LinearC[Cell] = Base - BestFull;
          B.OptimisticC[Cell] = Base - BestOpt;
        }
      }
    }

    // Exact linear assignment oracle across all buckets
    auto solveLinearOracle = [&](bool UseOptimistic) -> SmallVector<PairKey, 64> {
      SmallVector<PairKey, 64> Matching;
      for (const auto &B : Buckets) {
        if (B.Rows == 0 || B.Cols == 0)
          continue;
        const std::vector<double> &Mat = UseOptimistic ? B.OptimisticC : B.Grad;
        if (B.UseHungarian) {
          auto Matches = solveMaxWeightBipartiteMatching(B.Rows, B.Cols, Mat);
          for (const auto &M : Matches) {
            size_t Cell = static_cast<size_t>(M.first) * B.Cols + M.second;
            if (B.Compat[Cell] && Mat[Cell] > 1e-9)
              Matching.push_back({B.NodesL[M.first], B.NodesR[M.second]});
          }
        } else {
          // Fast greedy fallback only for huge buckets (> 16M Hungarian ops)
          struct EdgeC {
            unsigned I, J;
            double W;
          };
          SmallVector<EdgeC, 256> Cands;
          for (unsigned I = 0; I < B.Rows; ++I) {
            for (unsigned J = 0; J < B.Cols; ++J) {
              size_t Cell = static_cast<size_t>(I) * B.Cols + J;
              if (B.Compat[Cell] && Mat[Cell] > 1e-9)
                Cands.push_back({I, J, Mat[Cell]});
            }
          }
          std::sort(Cands.begin(), Cands.end(),
                    [](const EdgeC &A, const EdgeC &B) { return A.W > B.W; });
          SmallVector<bool, 64> UsedI(B.Rows, false), UsedJ(B.Cols, false);
          for (const auto &E : Cands) {
            if (!UsedI[E.I] && !UsedJ[E.J]) {
              UsedI[E.I] = true;
              UsedJ[E.J] = true;
              Matching.push_back({B.NodesL[E.I], B.NodesR[E.J]});
            }
          }
        }
      }
      return Matching;
    };

    // Exact sparse bidirectional QAP gradient:
    //   Grad[u, v] = LinearC[u, v]
    //              + sum_k Sel_k * X[op_k(u), op_k(v)]          (forward pull)
    //              + sum_{u',v' in Users} Sel * X[u', v']       (backward pull)
    auto computeSparseGrad = [&](const DenseMap<PairKey, double> &XMap) {
      for (auto &B : Buckets)
        if (B.Rows > 0 && B.Cols > 0)
          B.Grad = B.LinearC;

      for (const auto &Entry : XMap) {
        unsigned IL = Entry.first.first;
        unsigned IR = Entry.first.second;
        double XVal = Entry.second;
        if (XVal <= 1e-9)
          continue;

        // 1. Forward pull: (IL, IR) saves SelectCost for its matched users
        for (const auto &UL : InUsersL[IL]) {
          int BIdxL = LocL[UL.UserIdx].first;
          if (BIdxL < 0 || Buckets[BIdxL].Rows == 0)
            continue;
          unsigned RowU = LocL[UL.UserIdx].second;
          Instruction *UsrL = DDGL.Insts[UL.UserIdx];
          bool Comm2 =
              (isCommutativeBinOp(UsrL) && UsrL->getNumOperands() == 2);
          for (const auto &UR : InUsersR[IR]) {
            if (LocR[UR.UserIdx].first != BIdxL)
              continue;
            if (!Comm2 && UL.Slot != UR.Slot)
              continue;
            unsigned ColU = LocR[UR.UserIdx].second;
            auto &B = Buckets[BIdxL];
            size_t Cell = static_cast<size_t>(RowU) * B.Cols + ColU;
            if (B.Compat[Cell])
              B.Grad[Cell] += UL.SelCost * XVal;
          }
        }

        // 2. Backward pull: (IL, IR) rewards matching its own operands
        Instruction *U = DDGL.Insts[IL];
        Instruction *V = DDGR.Insts[IR];
        unsigned NumOps = U->getNumOperands();
        bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
        bool SwapOps = false;
        if (Comm2) {
          auto pairX = [&](unsigned KL, unsigned KR) -> double {
            Value *OpL = U->getOperand(KL);
            Value *OpR = V->getOperand(KR);
            if (OpL == OpR)
              return 2.0;
            auto *OpIL = dyn_cast<Instruction>(OpL);
            auto *OpIR = dyn_cast<Instruction>(OpR);
            if (OpIL && OpIR && OpIL->getParent() == LeftBB &&
                OpIR->getParent() == RightBB) {
              double XV =
                  XMap.lookup({DDGL.InstToIdx[OpIL], DDGR.InstToIdx[OpIR]});
              double CompatTie =
                  (canMatchInstructions(OpIL, OpIR) &&
                   !isMismatchedExtSelect(OpIL, OpIR))
                      ? 1e-3
                      : 0.0;
              return XV + CompatTie;
            }
            return 0.0;
          };
          if (pairX(0, 1) + pairX(1, 0) > pairX(0, 0) + pairX(1, 1) + 1e-9)
            SwapOps = true;
        }
        DenseSet<PairKey> SeenOpPair;
        for (unsigned K = 0; K < NumOps; ++K) {
          Value *OpL = U->getOperand(K);
          Value *OpR = V->getOperand((SwapOps && Comm2) ? (1 - K) : K);
          if (OpL == OpR)
            continue;
          auto *OpIL = dyn_cast<Instruction>(OpL);
          auto *OpIR = dyn_cast<Instruction>(OpR);
          if (!OpIL || !OpIR || OpIL->getParent() != LeftBB ||
              OpIR->getParent() != RightBB)
            continue;
          unsigned DLIdx = DDGL.InstToIdx[OpIL];
          unsigned DRIdx = DDGR.InstToIdx[OpIR];
          if (!SeenOpPair.insert({DLIdx, DRIdx}).second)
            continue;
          int BIdx = LocL[DLIdx].first;
          if (BIdx < 0 || LocR[DRIdx].first != BIdx || Buckets[BIdx].Rows == 0)
            continue;
          auto &B = Buckets[BIdx];
          size_t Cell =
              static_cast<size_t>(LocL[DLIdx].second) * B.Cols + LocR[DRIdx].second;
          if (B.Compat[Cell])
            B.Grad[Cell] += opSelectCost(OpL) * XVal;
        }
      }

      // 3. Submodular select-caching amortization for shared external operands:
      //    a divergent select(cond, OpL, OpR) reused across L > 1 matched pairs
      //    costs Sel(OpL, OpR) ONCE total, refunding Sel * (1 - 1/L) per user.
      using ValPair = std::pair<const Value *, const Value *>;
      DenseMap<ValPair, double> ExtPairLoad;
      for (const auto &Entry : XMap) {
        double XVal = Entry.second;
        if (XVal <= 1e-9)
          continue;
        Instruction *U = DDGL.Insts[Entry.first.first];
        Instruction *V = DDGR.Insts[Entry.first.second];
        unsigned NumOps = U->getNumOperands();
        bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
        bool SwapOps = false;
        if (Comm2) {
          auto scoreExt = [&](unsigned KL, unsigned KR) -> double {
            Value *A = U->getOperand(KL), *B = V->getOperand(KR);
            if (A == B)
              return 2.0;
            if (isInBlockInst(A, LeftBB) && isInBlockInst(B, RightBB)) {
              auto *IA = cast<Instruction>(A), *IB = cast<Instruction>(B);
              double XV =
                  XMap.lookup({DDGL.InstToIdx[IA], DDGR.InstToIdx[IB]});
              return XV + (canMatchInstructions(IA, IB) ? 1e-3 : 0.0);
            }
            return 0.0;
          };
          if (scoreExt(0, 1) + scoreExt(1, 0) >
              scoreExt(0, 0) + scoreExt(1, 1) + 1e-9)
            SwapOps = true;
        }
        DenseSet<ValPair> LocalSeen;
        for (unsigned K = 0; K < NumOps; ++K) {
          Value *OpL = U->getOperand(K);
          Value *OpR = V->getOperand((SwapOps && Comm2) ? (1 - K) : K);
          if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
            continue;
          if (isInBlockInst(OpL, LeftBB) || isInBlockInst(OpR, RightBB))
            continue;
          if (LocalSeen.insert({OpL, OpR}).second)
            ExtPairLoad[{OpL, OpR}] += XVal;
        }
      }
      for (const auto &KV : ExtPairLoad) {
        double Load = KV.second;
        if (Load <= 1.0 + 1e-6)
          continue;
        const Value *OpL = KV.first.first;
        const Value *OpR = KV.first.second;
        auto ItL = ExtUsersL.find(OpL);
        auto ItR = ExtUsersR.find(OpR);
        if (ItL == ExtUsersL.end() || ItR == ExtUsersR.end())
          continue;
        double Refund = opSelectCost(OpL) * (1.0 - 1.0 / Load);
        DenseSet<PairKey> Refunded;
        for (const auto &UL : ItL->second) {
          int BIdxL = LocL[UL.first].first;
          if (BIdxL < 0 || Buckets[BIdxL].Rows == 0)
            continue;
          unsigned RowU = LocL[UL.first].second;
          Instruction *UsrL = DDGL.Insts[UL.first];
          bool Comm2 =
              (isCommutativeBinOp(UsrL) && UsrL->getNumOperands() == 2);
          for (const auto &UR : ItR->second) {
            if (LocR[UR.first].first != BIdxL)
              continue;
            if (!Comm2 && UL.second != UR.second)
              continue;
            if (!Refunded.insert({UL.first, UR.first}).second)
              continue;
            auto &B = Buckets[BIdxL];
            size_t Cell =
                static_cast<size_t>(RowU) * B.Cols + LocR[UR.first].second;
            if (B.Compat[Cell])
              B.Grad[Cell] += Refund;
          }
        }
      }
    };

    // Exact discrete QAP + Select-Caching objective evaluator F(M)
    auto evalDiscreteQAP = [&](const SmallVectorImpl<PairKey> &M) -> double {
      DenseSet<PairKey> MSet(M.begin(), M.end());
      DenseSet<std::pair<const Value *, const Value *>> ExtSelCache;
      double Total = 0.0;
      for (const auto &P : M) {
        unsigned IL = P.first, IR = P.second;
        Instruction *U = DDGL.Insts[IL];
        Instruction *V = DDGR.Insts[IR];
        double Base = getPairBenefit(U, V) + getCoalescingBonus(U, V);
        if (CanSpecL[IL])
          Base += CostSpecFactor * getInstructionBenefit(U);
        if (CanSpecR[IR])
          Base += CostSpecFactor * getInstructionBenefit(V);
        if (MergePhiSeedSet.count({IL, IR}))
          Base += opSelectCost(U);
        double PosDiff = std::abs(static_cast<double>(IL) / std::max(1u, NL) -
                                  static_cast<double>(IR) / std::max(1u, NR));
        Base -= 0.02 * PosDiff;

        unsigned NumOps = U->getNumOperands();
        bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
        auto evalSelCost = [&](bool Swap, bool Commit) -> double {
          double Cost = 0.0;
          DenseSet<std::pair<const Value *, const Value *>> LocalSeen;
          for (unsigned K = 0; K < NumOps; ++K) {
            Value *OpL = U->getOperand(K);
            Value *OpR = V->getOperand((Swap && Comm2) ? (1 - K) : K);
            if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
              continue;
            if (!LocalSeen.insert({OpL, OpR}).second)
              continue;
            auto *OpIL = dyn_cast<Instruction>(OpL);
            auto *OpIR = dyn_cast<Instruction>(OpR);
            if (OpIL && OpIR && OpIL->getParent() == LeftBB &&
                OpIR->getParent() == RightBB) {
              if (MSet.count({DDGL.InstToIdx[OpIL], DDGR.InstToIdx[OpIR]}))
                continue;
            }
            if (ExtSelCache.count({OpL, OpR}))
              continue;
            if (Commit)
              ExtSelCache.insert({OpL, OpR});
            Cost += opSelectCost(OpL);
          }
          return Cost;
        };
        bool BestSwap = false;
        double C0 = evalSelCost(false, false);
        if (Comm2 && evalSelCost(true, false) + 1e-9 < C0)
          BestSwap = true;
        Total += Base - evalSelCost(BestSwap, true);
      }
      return Total;
    };

    // 3. Frank-Wolfe iterations (starting from optimistic linear bound X^(0))
    SmallVector<PairKey, 64> P0 = solveLinearOracle(/*UseOptimistic=*/true);
    DenseMap<PairKey, double> XMap;
    for (const auto &P : P0)
      XMap[P] = 1.0;

    SmallVector<PairKey, 64> BestM = P0;
    double BestObj = evalDiscreteQAP(P0);
    SmallVector<PairKey, 64> PrevP = P0;

    const unsigned MaxFWIter = 8;
    for (unsigned Iter = 1; Iter <= MaxFWIter; ++Iter) {
      computeSparseGrad(XMap);
      SmallVector<PairKey, 64> Pt = solveLinearOracle(/*UseOptimistic=*/false);
      double ObjT = evalDiscreteQAP(Pt);
      if (ObjT > BestObj + 1e-6) {
        BestObj = ObjT;
        BestM = Pt;
      }
      if (Pt == PrevP)
        break;
      PrevP = Pt;

      double Alpha = 2.0 / static_cast<double>(Iter + 1);
      if (Alpha >= 1.0 - 1e-9) {
        XMap.clear();
        for (const auto &P : Pt)
          XMap[P] = 1.0;
      } else {
        for (auto &KV : XMap)
          KV.second *= (1.0 - Alpha);
        for (const auto &P : Pt)
          XMap[P] += Alpha;
      }
    }
    // Final rounded projection from the converged fractional matrix XMap
    computeSparseGrad(XMap);
    SmallVector<PairKey, 64> PFinal = solveLinearOracle(/*UseOptimistic=*/false);
    if (evalDiscreteQAP(PFinal) > BestObj + 1e-6)
      BestM = std::move(PFinal);

    // 4. Connected-component decomposition + exact 3-color DFS acyclic projection
    DenseMap<PairKey, unsigned> PairToIdx;
    unsigned NM = BestM.size();
    for (unsigned K = 0; K < NM; ++K)
      PairToIdx[BestM[K]] = K;

    SmallVector<SmallVector<unsigned, 4>, 64> CompAdj(NM);
    for (unsigned K = 0; K < NM; ++K) {
      unsigned IL = BestM[K].first, IR = BestM[K].second;
      Instruction *U = DDGL.Insts[IL];
      Instruction *V = DDGR.Insts[IR];
      unsigned NumOps = U->getNumOperands();
      bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
      auto connect = [&](bool Swap) {
        for (unsigned OpK = 0; OpK < NumOps; ++OpK) {
          auto *OpIL = dyn_cast<Instruction>(U->getOperand(OpK));
          auto *OpIR =
              dyn_cast<Instruction>(V->getOperand((Swap && Comm2) ? (1 - OpK)
                                                                  : OpK));
          if (OpIL && OpIR && OpIL->getParent() == LeftBB &&
              OpIR->getParent() == RightBB) {
            auto It =
                PairToIdx.find({DDGL.InstToIdx[OpIL], DDGR.InstToIdx[OpIR]});
            if (It != PairToIdx.end() && It->second != K) {
              CompAdj[K].push_back(It->second);
              CompAdj[It->second].push_back(K);
            }
          }
        }
      };
      connect(false);
      if (Comm2)
        connect(true);
    }

    struct FWComp {
      SmallVector<PairKey, 16> Pairs;
      double NetGain = 0.0;
    };
    SmallVector<FWComp, 32> Comps;
    SmallVector<bool, 64> Vis(NM, false);
    for (unsigned K = 0; K < NM; ++K) {
      if (Vis[K])
        continue;
      FWComp C;
      SmallVector<unsigned, 16> Q;
      Q.push_back(K);
      Vis[K] = true;
      while (!Q.empty()) {
        unsigned Cur = Q.pop_back_val();
        C.Pairs.push_back(BestM[Cur]);
        for (unsigned Nb : CompAdj[Cur]) {
          if (!Vis[Nb]) {
            Vis[Nb] = true;
            Q.push_back(Nb);
          }
        }
      }
      C.NetGain = evalDiscreteQAP(C.Pairs);
      if (C.NetGain > 0.0)
        Comps.push_back(std::move(C));
    }

    std::sort(Comps.begin(), Comps.end(),
              [](const FWComp &A, const FWComp &B) {
                return A.NetGain > B.NetGain;
              });

    for (const auto &C : Comps) {
      if (!chainCreatesCycle(C.Pairs)) {
        AuditChainsOk++;
        double Bonus = std::min(6.0, 2.5 + C.NetGain * 0.25);
        for (const auto &P : C.Pairs) {
          PreferredPairs.insert(P);
          PreferredPartnerL[P.first] = P.second;
          PreferredPartnerR[P.second] = P.first;
          AffinityBonus[P] = std::max(AffinityBonus.lookup(P), Bonus);
        }
      } else {
        // Component has a cycle (internal or against higher-gain component):
        // peel acyclic pairs in descending individual benefit order.
        SmallVector<std::pair<double, PairKey>, 16> Ranked;
        for (const auto &P : C.Pairs) {
          double B = getPairBenefit(DDGL.Insts[P.first], DDGR.Insts[P.second]) +
                     getCoalescingBonus(DDGL.Insts[P.first],
                                        DDGR.Insts[P.second]);
          Ranked.push_back({B, P});
        }
        std::sort(Ranked.begin(), Ranked.end(),
                  [](const std::pair<double, PairKey> &A,
                     const std::pair<double, PairKey> &B) {
                    return A.first > B.first;
                  });
        for (const auto &RP : Ranked) {
          SmallVector<PairKey, 1> Single{RP.second};
          if (!chainCreatesCycle(Single)) {
            AuditChainsOk++;
            PreferredPairs.insert(RP.second);
            PreferredPartnerL[RP.second.first] = RP.second.second;
            PreferredPartnerR[RP.second.second] = RP.second.first;
            AffinityBonus[RP.second] =
                std::max(AffinityBonus.lookup(RP.second), 2.5);
          }
        }
      }
    }

    //===------------------------------------------------------------------===//
    // Branch B: Exact Acyclic-QAP Branch-and-Bound Oracle (zero external deps)
    //
    // Warm-started with Frank-Wolfe's acyclic matching. On blocks with
    // max(NL, NR) <= ExactQAPMaxInsts, computes a provably valid bucketed
    // Hungarian upper bound at every search node and enforces exact contracted-
    // DAG acyclicity via incremental 3-color DFS.
    //===------------------------------------------------------------------===//
    if (EnableExactQAPOracle && NL > 0 && NR > 0 &&
        std::max(NL, NR) <= ExactQAPMaxInsts) {
      auto TStart = std::chrono::steady_clock::now();
      SmallVector<PairKey, 64> InitAcycM(PreferredPairs.begin(),
                                         PreferredPairs.end());
      double FWObj = evalDiscreteQAP(InitAcycM);
      double BestExactObj = std::max(0.0, FWObj);
      SmallVector<PairKey, 64> BestExactM =
          (FWObj > 0.0) ? InitAcycM : SmallVector<PairKey, 64>();

      // Precompute in-block use counts for sound unique-select deduction in UB
      SmallVector<unsigned, 64> InUseCntL(NL, 0), InUseCntR(NR, 0);
      for (unsigned IL = 0; IL < NL; ++IL)
        InUseCntL[IL] = InUsersL[IL].size();
      for (unsigned IR = 0; IR < NR; ++IR)
        InUseCntR[IR] = InUsersR[IR].size();

      // Save FW's preferred partner map for warm-start branch ordering
      SmallVector<int, 64> FWPartnerL(NL, -1);
      for (const auto &P : InitAcycM)
        FWPartnerL[P.first] = static_cast<int>(P.second);

      // Reset acyclicity tracker for B&B search (will be restored at end)
      std::fill(AcycPartnerL.begin(), AcycPartnerL.end(), -1);
      std::fill(AcycPartnerR.begin(), AcycPartnerR.end(), -1);

      SmallVector<uint8_t, 64> DecidedL(NL, 0);
      SmallVector<int, 64> CurMatchL(NL, -1);
      SmallVector<uint8_t, 64> UsedR(NR, 0);

      // Immediately lock left nodes with zero compatible partners as unmatched
      for (unsigned IL = 0; IL < NL; ++IL) {
        int BIdx = LocL[IL].first;
        bool HasCompat = false;
        if (BIdx >= 0 && Buckets[BIdx].Rows > 0 && Buckets[BIdx].Cols > 0) {
          const auto &B = Buckets[BIdx];
          unsigned Row = LocL[IL].second;
          for (unsigned J = 0; J < B.Cols; ++J) {
            if (B.Compat[static_cast<size_t>(Row) * B.Cols + J]) {
              HasCompat = true;
              break;
            }
          }
        }
        if (!HasCompat) {
          DecidedL[IL] = 1;
          CurMatchL[IL] = -1;
        }
      }

      using ValPair = std::pair<const Value *, const Value *>;
      auto isDefUnmatched = [&](const Value *OpL, const Value *OpR) -> bool {
        if (!isInBlockInst(OpL, LeftBB) || !isInBlockInst(OpR, RightBB))
          return true;
        unsigned DLIdx = DDGL.InstToIdx[cast<Instruction>(OpL)];
        unsigned DRIdx = DDGR.InstToIdx[cast<Instruction>(OpR)];
        if (DecidedL[DLIdx])
          return CurMatchL[DLIdx] != static_cast<int>(DRIdx);
        if (UsedR[DRIdx])
          return true;
        int BL = LocL[DLIdx].first;
        if (BL < 0 || LocR[DRIdx].first != BL || Buckets[BL].Rows == 0)
          return true;
        const auto &B = Buckets[BL];
        size_t Cell = static_cast<size_t>(LocL[DLIdx].second) * B.Cols +
                      LocR[DRIdx].second;
        return B.Compat[Cell] == 0;
      };

      auto isUniqueOpPair = [&](const Value *OpL, const Value *OpR) -> bool {
        unsigned CntL = isInBlockInst(OpL, LeftBB)
                            ? InUseCntL[DDGL.InstToIdx[cast<Instruction>(OpL)]]
                            : ExtCountL.lookup(OpL);
        if (CntL <= 1)
          return true;
        unsigned CntR = isInBlockInst(OpR, RightBB)
                            ? InUseCntR[DDGR.InstToIdx[cast<Instruction>(OpR)]]
                            : ExtCountR.lookup(OpR);
        return CntR <= 1;
      };

      // Provably valid upper bound: DecidedBound + Bucketed Hungarian(EdgeUB)
      // Also picks the best undecided left node to branch on.
      struct UBResult {
        double UB = 0.0;
        int BranchL = -1;
        SmallVector<std::pair<double, unsigned>, 16> BranchCands;
      };

      auto computeUBAndBranch = [&]() -> UBResult {
        UBResult Res;
        DenseSet<ValPair> PaidSel;
        double DecidedBound = 0.0;

        // 1. Non-commutative decided pairs first (exact definite select set)
        for (unsigned Pass = 0; Pass < 2; ++Pass) {
          for (unsigned IL = 0; IL < NL; ++IL) {
            if (!DecidedL[IL] || CurMatchL[IL] < 0)
              continue;
            unsigned IR = static_cast<unsigned>(CurMatchL[IL]);
            Instruction *U = DDGL.Insts[IL];
            Instruction *V = DDGR.Insts[IR];
            unsigned NumOps = U->getNumOperands();
            bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
            if ((Pass == 0 && Comm2) || (Pass == 1 && !Comm2))
              continue;

            int BIdx = LocL[IL].first;
            const auto &B = Buckets[BIdx];
            size_t Cell = static_cast<size_t>(LocL[IL].second) * B.Cols +
                          LocR[IR].second;
            DecidedBound += B.BaseGain[Cell];

            if (!Comm2) {
              DenseSet<ValPair> LocalSeen;
              for (unsigned K = 0; K < NumOps; ++K) {
                Value *OpL = U->getOperand(K);
                Value *OpR = V->getOperand(K);
                if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
                  continue;
                if (!LocalSeen.insert({OpL, OpR}).second)
                  continue;
                if (isDefUnmatched(OpL, OpR) &&
                    PaidSel.insert({OpL, OpR}).second)
                  DecidedBound -= opSelectCost(OpL);
              }
            } else {
              auto evalOrient = [&](bool Swap,
                                    SmallVectorImpl<ValPair> &DefOps) -> double {
                double C = 0.0;
                DenseSet<ValPair> LocalSeen;
                for (unsigned K = 0; K < NumOps; ++K) {
                  Value *OpL = U->getOperand(K);
                  Value *OpR = V->getOperand(Swap ? (1 - K) : K);
                  if (OpL == OpR || isa<UndefValue>(OpL) ||
                      isa<UndefValue>(OpR))
                    continue;
                  if (!LocalSeen.insert({OpL, OpR}).second)
                    continue;
                  if (isDefUnmatched(OpL, OpR)) {
                    DefOps.push_back({OpL, OpR});
                    if (!PaidSel.count({OpL, OpR}))
                      C += opSelectCost(OpL);
                  }
                }
                return C;
              };
              SmallVector<ValPair, 2> Ops0, Ops1;
              double C0 = evalOrient(false, Ops0);
              double C1 = evalOrient(true, Ops1);
              DecidedBound -= std::min(C0, C1);
              for (const auto &VP : Ops0)
                PaidSel.insert(VP);
              for (const auto &VP : Ops1)
                PaidSel.insert(VP);
            }
          }
        }

        // 2. Bucketed Hungarian UB over remaining undecided nodes
        double UndecidedBound = 0.0;
        double BestBranchScore = -1e18;
        unsigned BestBranchDeg = std::numeric_limits<unsigned>::max();

        for (const auto &B : Buckets) {
          if (B.Rows == 0 || B.Cols == 0)
            continue;
          SmallVector<unsigned, 32> URows, FCols;
          for (unsigned I = 0; I < B.Rows; ++I)
            if (!DecidedL[B.NodesL[I]])
              URows.push_back(I);
          if (URows.empty())
            continue;
          for (unsigned J = 0; J < B.Cols; ++J)
            if (!UsedR[B.NodesR[J]])
              FCols.push_back(J);
          if (FCols.empty())
            continue;

          unsigned R = URows.size(), C = FCols.size();
          std::vector<double> SubMat(static_cast<size_t>(R) * C, -1.0);
          for (unsigned II = 0; II < R; ++II) {
            unsigned Row = URows[II];
            unsigned IL = B.NodesL[Row];
            Instruction *U = DDGL.Insts[IL];
            unsigned NumOps = U->getNumOperands();
            bool Comm2 = (isCommutativeBinOp(U) && NumOps == 2);
            double RowMaxW = -1e18;
            SmallVector<std::pair<double, unsigned>, 16> RowCands;

            for (unsigned JJ = 0; JJ < C; ++JJ) {
              unsigned Col = FCols[JJ];
              size_t Cell = static_cast<size_t>(Row) * B.Cols + Col;
              if (!B.Compat[Cell])
                continue;
              unsigned IR = B.NodesR[Col];
              Instruction *V = DDGR.Insts[IR];
              auto guarUniqSel = [&](bool Swap) -> double {
                double S = 0.0;
                DenseSet<ValPair> LocalSeen;
                for (unsigned K = 0; K < NumOps; ++K) {
                  Value *OpL = U->getOperand(K);
                  Value *OpR = V->getOperand((Swap && Comm2) ? (1 - K) : K);
                  if (OpL == OpR || isa<UndefValue>(OpL) ||
                      isa<UndefValue>(OpR))
                    continue;
                  if (!LocalSeen.insert({OpL, OpR}).second)
                    continue;
                  if (!PaidSel.count({OpL, OpR}) &&
                      isDefUnmatched(OpL, OpR) && isUniqueOpPair(OpL, OpR))
                    S += opSelectCost(OpL);
                }
                return S;
              };
              double Ded = guarUniqSel(false);
              if (Comm2)
                Ded = std::min(Ded, guarUniqSel(true));
              double W = B.BaseGain[Cell] - Ded;
              SubMat[static_cast<size_t>(II) * C + JJ] = W;
              RowMaxW = std::max(RowMaxW, W);
              RowCands.push_back({W, IR});
            }

            if (!RowCands.empty()) {
              // Branch on highest-potential node first; MRV tie-breaker
              unsigned Deg = RowCands.size();
              if (RowMaxW > BestBranchScore + 1e-6 ||
                  (std::abs(RowMaxW - BestBranchScore) <= 1e-6 &&
                   Deg < BestBranchDeg)) {
                BestBranchScore = RowMaxW;
                BestBranchDeg = Deg;
                Res.BranchL = static_cast<int>(IL);
                Res.BranchCands = std::move(RowCands);
              }
            }
          }

          auto Matches = solveMaxWeightBipartiteMatching(R, C, SubMat);
          for (const auto &M : Matches) {
            double W = SubMat[static_cast<size_t>(M.first) * C + M.second];
            if (W > 0.0)
              UndecidedBound += W;
          }
        }

        Res.UB = DecidedBound + UndecidedBound;
        return Res;
      };

      unsigned NodesExplored = 0;
      bool HitBudget = false;
      double RootUB = 0.0;
      const double MaxTimeMs = 500.0;

      std::function<void(bool)> dfsBnB = [&](bool IsRoot) {
        if (HitBudget)
          return;
        ++NodesExplored;
        if (NodesExplored > ExactQAPNodeBudget) {
          HitBudget = true;
          return;
        }
        if ((NodesExplored & 255u) == 0) {
          double ElapsedMs =
              std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - TStart)
                  .count();
          if (ElapsedMs > MaxTimeMs) {
            HitBudget = true;
            return;
          }
        }

        UBResult UBR = computeUBAndBranch();
        if (IsRoot)
          RootUB = UBR.UB;
        if (UBR.UB <= BestExactObj + 1e-6)
          return;

        if (UBR.BranchL < 0) {
          // Leaf: all matchable left nodes decided; evaluate exact F(M)
          SmallVector<PairKey, 64> CurM;
          for (unsigned IL = 0; IL < NL; ++IL)
            if (CurMatchL[IL] >= 0)
              CurM.push_back({IL, static_cast<unsigned>(CurMatchL[IL])});
          double Obj = evalDiscreteQAP(CurM);
          if (Obj > BestExactObj + 1e-6) {
            BestExactObj = Obj;
            BestExactM = std::move(CurM);
          }
          return;
        }

        unsigned IL = static_cast<unsigned>(UBR.BranchL);
        int FWP = FWPartnerL[IL];
        std::sort(UBR.BranchCands.begin(), UBR.BranchCands.end(),
                  [&](const std::pair<double, unsigned> &A,
                      const std::pair<double, unsigned> &B) {
                    bool AFW = (static_cast<int>(A.second) == FWP);
                    bool BFW = (static_cast<int>(B.second) == FWP);
                    if (AFW != BFW)
                      return AFW;
                    return A.first > B.first;
                  });

        DecidedL[IL] = 1;
        // Try each compatible free acyclic right partner
        for (const auto &Cand : UBR.BranchCands) {
          if (HitBudget)
            break;
          unsigned IR = Cand.second;
          SmallVector<PairKey, 1> Single{{IL, IR}};
          if (chainCreatesCycle(Single))
            continue;
          CurMatchL[IL] = static_cast<int>(IR);
          UsedR[IR] = 1;
          dfsBnB(false);
          UsedR[IR] = 0;
          AcycPartnerL[IL] = -1;
          AcycPartnerR[IR] = -1;
          if (UBR.UB <= BestExactObj + 1e-6)
            break;
        }
        // Try leaving IL unmatched
        if (!HitBudget && UBR.UB > BestExactObj + 1e-6) {
          CurMatchL[IL] = -1;
          dfsBnB(false);
        }
        DecidedL[IL] = 0;
        CurMatchL[IL] = -1;
      };

      dfsBnB(/*IsRoot=*/true);

      double ElapsedMs = std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - TStart)
                             .count();
      if (AuditExactQAPOracle) {
        errs() << "ORACLE_EXACT fn=" << LeftBB->getParent()->getName()
               << " L=" << LeftBB->getName() << " R=" << RightBB->getName()
               << " NL=" << NL << " NR=" << NR
               << " fw_qap=" << format("%.2f", FWObj)
               << " exact_qap=" << format("%.2f", BestExactObj)
               << " root_ub=" << format("%.2f", RootUB)
               << " optimal=" << (HitBudget ? 0 : 1)
               << " nodes=" << NodesExplored
               << " ms=" << format("%.2f", ElapsedMs) << "\n";
      }

      // If Exact B&B found a strictly better acyclic matching than FW, install it
      if (BestExactObj > FWObj + 1e-6) {
        PreferredPairs.clear();
        PreferredPartnerL.clear();
        PreferredPartnerR.clear();
        AffinityBonus.clear();
        std::fill(AcycPartnerL.begin(), AcycPartnerL.end(), -1);
        std::fill(AcycPartnerR.begin(), AcycPartnerR.end(), -1);
        double Bonus = std::min(6.0, 2.5 + BestExactObj * 0.25);
        for (const auto &P : BestExactM) {
          PreferredPairs.insert(P);
          PreferredPartnerL[P.first] = P.second;
          PreferredPartnerR[P.second] = P.first;
          AffinityBonus[P] = Bonus;
          AcycPartnerL[P.first] = static_cast<int>(P.second);
          AcycPartnerR[P.second] = static_cast<int>(P.first);
        }
      } else {
        // Restore AcycPartnerL/R to FW's acyclic matching
        std::fill(AcycPartnerL.begin(), AcycPartnerL.end(), -1);
        std::fill(AcycPartnerR.begin(), AcycPartnerR.end(), -1);
        for (const auto &P : InitAcycM) {
          AcycPartnerL[P.first] = static_cast<int>(P.second);
          AcycPartnerR[P.second] = static_cast<int>(P.first);
        }
      }
    }
  } else {
  // Grow operand-consistent sub-DAGs backward from each unclaimed seed
  SmallVector<bool, 32> ClaimedL(NL, false), ClaimedR(NR, false);

  for (const auto &Seed : Seeds) {
    if (ClaimedL[Seed.IdxL] || ClaimedR[Seed.IdxR]) {
      AuditSeedContend++;
      continue;
    }

    SmallVector<PairKey, 16> ChainPairs;
    SmallVector<PairKey, 16> Worklist;
    Worklist.push_back({Seed.IdxL, Seed.IdxR});
    ClaimedL[Seed.IdxL] = true;
    ClaimedR[Seed.IdxR] = true;

    double ChainBenefit = 0.0;
    if (Seed.FromMergePhi) {
      // Merging a MergeBB PHI pair eliminates the exit select for that PHI!
      int Slots =
          std::max(1, getVGPRSlots(DDGL.Insts[Seed.IdxL]->getType(), DL));
      ChainBenefit += CostSelectUnit * Slots;
    }
    double ChainBoundarySelect = 0.0;

    while (!Worklist.empty()) {
      auto Cur = Worklist.pop_back_val();
      ChainPairs.push_back(Cur);
      Instruction *U = DDGL.Insts[Cur.first];
      Instruction *V = DDGR.Insts[Cur.second];
      ChainBenefit += getPairBenefit(U, V) + getCoalescingBonus(U, V);

      unsigned NumOps = U->getNumOperands();
      // For commutative binops, test both normal and swapped operand order
      bool SwapOps = false;
      if (isCommutativeBinOp(U) && NumOps == 2) {
        auto scoreOrder = [&](bool Swap) -> double {
          double S = 0.0;
          for (unsigned K = 0; K < 2; ++K) {
            Value *OpL = U->getOperand(K);
            Value *OpR = V->getOperand(Swap ? (1 - K) : K);
            if (OpL == OpR)
              S += 4.0;
            else if (auto *IL = dyn_cast<Instruction>(OpL)) {
              if (auto *IR = dyn_cast<Instruction>(OpR)) {
                if (IL->getParent() == LeftBB && IR->getParent() == RightBB &&
                    canMatchInstructions(IL, IR)) {
                  S += 2.0 + getCoalescingBonus(IL, IR);
                  // Prefer pairing instructions that already share operands
                  // (e.g., same base pointer in GEPs).
                  if (IL->getNumOperands() > 0 && IR->getNumOperands() > 0 &&
                      IL->getOperand(0) == IR->getOperand(0))
                    S += 1.5;
                }
              }
            }
          }
          return S;
        };
        if (scoreOrder(true) > scoreOrder(false) + 1e-6)
          SwapOps = true;
      }

      for (unsigned K = 0; K < NumOps; ++K) {
        Value *OpL = U->getOperand(K);
        Value *OpR = V->getOperand((SwapOps && NumOps == 2) ? (1 - K) : K);
        if (OpL == OpR)
          continue;

        auto *OpIL = dyn_cast<Instruction>(OpL);
        auto *OpIR = dyn_cast<Instruction>(OpR);
        if (OpIL && OpIR && OpIL->getParent() == LeftBB &&
            OpIR->getParent() == RightBB) {
          unsigned NextL = DDGL.InstToIdx[OpIL];
          unsigned NextR = DDGR.InstToIdx[OpIR];
          // If (NextL, NextR) is ALREADY paired in an earlier profitable chain,
          // it produces a single merged value at ZERO boundary select cost!
          if (PreferredPairs.count({NextL, NextR}))
            continue;
          // Do not grow a chain into two SelectInsts with mismatched external
          // conditions (or across chained SelectInst trees in giant unrolled
          // blocks): merging them costs up to 3 selects and locks up the
          // sliding ready window. Allow matching internal-condition selects on
          // normal-sized blocks (e.g., identical texture-coord clamps).
          bool MismatchedSelect = false;
          if (isa<SelectInst>(OpIL) && isa<SelectInst>(OpIR) &&
              OpIL->getOperand(0) != OpIR->getOperand(0)) {
            auto *CondL = dyn_cast<Instruction>(OpIL->getOperand(0));
            auto *CondR = dyn_cast<Instruction>(OpIR->getOperand(0));
            if (!CondL || !CondR || CondL->getParent() != LeftBB ||
                CondR->getParent() != RightBB ||
                !canMatchInstructions(CondL, CondR))
              MismatchedSelect = true;
          }
          // Anchor-Respecting Backward Grow: never hijack a node away from a
          // different globally optimal Hungarian MWBM anchor in another bucket
          // (e.g. an inverted SelectInst under a store must not cross-pair two
          // loads whose optimal alignment was already solved by the load MWBM).
          bool HijacksAnchor =
              (MWBMAnchorL.count(NextL) && MWBMAnchorL[NextL] != NextR) ||
              (MWBMAnchorR.count(NextR) && MWBMAnchorR[NextR] != NextL);
          if (!HijacksAnchor && !MismatchedSelect && !ClaimedL[NextL] &&
              !ClaimedR[NextR] && canMatchInstructions(OpIL, OpIR)) {
            ClaimedL[NextL] = true;
            ClaimedR[NextR] = true;
            Worklist.push_back({NextL, NextR});
            continue;
          } else if (!MismatchedSelect && (ClaimedL[NextL] || ClaimedR[NextR]) &&
                     canMatchInstructions(OpIL, OpIR)) {
            AuditGrowContend++;
          }
        }
        // Unmatched boundary operand would need a select
        int Slots = std::max(1, getVGPRSlots(OpL->getType(), DL));
        ChainBoundarySelect += CostSelectUnit * Slots;
      }
    }

    double ChainNet = ChainBenefit - ChainBoundarySelect;
    bool AcceptChain = (ChainNet > 0.0);
    if (AcceptChain && EnableAcyclicSeedGrow && chainCreatesCycle(ChainPairs))
      AcceptChain = false;
    if (AcceptChain) {
      AuditChainsOk++;
      // Distribute positive lookahead credit to every pair in the chain so
      // upstream cheap ops (like GEP/add) that feed a coalesced load/store
      // get co-scheduled together instead of broken apart.
      double Bonus = std::min(6.0, 1.5 + ChainNet * 0.25);
      for (const auto &P : ChainPairs) {
        PreferredPairs.insert(P);
        PreferredPartnerL[P.first] = P.second;
        PreferredPartnerR[P.second] = P.first;
        AffinityBonus[P] = std::max(AffinityBonus.lookup(P), Bonus);
      }
    } else {
      // Unclaim so nodes can still match in another chain if useful
      for (const auto &P : ChainPairs) {
        ClaimedL[P.first] = false;
        ClaimedR[P.second] = false;
      }
    }
  }
  } // end else (!EnableFrankWolfeQAP)

  // 3. Step 2B: Dual Ready-Queue Co-Scheduling
  SmallVector<unsigned, 32> RemInDegL = DDGL.InDegree;
  SmallVector<unsigned, 32> RemInDegR = DDGR.InDegree;
  SmallVector<bool, 32> EmittedL(NL, false), EmittedR(NR, false);
  SmallVector<bool, 32> InBranchL(NL, false), InBranchR(NR, false);
  SmallVector<unsigned, 16> ReadyL, ReadyR;

  // Live register tracking DURING Step 2B so the scheduler prefers consuming
  // and freeing live VGPRs over hoisting independent definitions across large
  // unrolled basic blocks.
  SmallVector<unsigned, 32> LiveRemUsesL = DDGL.TotalUseCount;
  SmallVector<unsigned, 32> LiveRemUsesR = DDGR.TotalUseCount;
  SmallVector<bool, 32> CountedL(NL, false), CountedR(NR, false);
  int SchedCurVGPR = 0;

  auto updateSchedLiveOnEmit = [&](unsigned Idx, bool IsLeft,
                                   bool CountProduced) {
    const BlockDDG &DDG = IsLeft ? DDGL : DDGR;
    auto &Rem = IsLeft ? LiveRemUsesL : LiveRemUsesR;
    auto &Counted = IsLeft ? CountedL : CountedR;
    Instruction *I = DDG.Insts[Idx];
    if (CountProduced && Rem[Idx] > 0) {
      SchedCurVGPR += getVGPRSlots(I->getType(), DL);
      Counted[Idx] = true;
    }
    for (Use &Op : I->operands()) {
      if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
        auto It = DDG.InstToIdx.find(OpI);
        if (It != DDG.InstToIdx.end()) {
          unsigned PIdx = It->second;
          if (Rem[PIdx] > 0 && --Rem[PIdx] == 0 && Counted[PIdx]) {
            Counted[PIdx] = false;
            SchedCurVGPR = std::max(
                0, SchedCurVGPR - getVGPRSlots(OpI->getType(), DL));
          }
        }
      }
    }
  };

  auto estimateNetVGPRDelta = [&](unsigned IL, unsigned IR) -> int {
    int Produced = 0;
    Instruction *U = DDGL.Insts[IL];
    Instruction *V = DDGR.Insts[IR];
    if (LiveRemUsesL[IL] > 0 || LiveRemUsesR[IR] > 0)
      Produced += getVGPRSlots(U->getType(), DL);
    int Killed = 0;
    for (Use &Op : U->operands()) {
      if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
        auto It = DDGL.InstToIdx.find(OpI);
        if (It != DDGL.InstToIdx.end() && LiveRemUsesL[It->second] == 1)
          Killed += getVGPRSlots(OpI->getType(), DL);
      }
    }
    for (Use &Op : V->operands()) {
      if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
        auto It = DDGR.InstToIdx.find(OpI);
        if (It != DDGR.InstToIdx.end() && LiveRemUsesR[It->second] == 1)
          Killed += getVGPRSlots(OpI->getType(), DL);
      }
    }
    return Produced - Killed;
  };

  for (unsigned I = 0; I < NL; ++I)
    if (RemInDegL[I] == 0)
      ReadyL.push_back(I);
  for (unsigned I = 0; I < NR; ++I)
    if (RemInDegR[I] == 0)
      ReadyR.push_back(I);

  // Partner-Hold check: if Idx belongs to a profitable preferred chain whose
  // partner on the opposite side has not been emitted yet, hold it so the
  // opposite side can catch up and merge them together!
  auto isHeldForPartner = [&](unsigned Idx, bool IsLeft) -> bool {
    if (IsLeft) {
      auto It = PreferredPartnerL.find(Idx);
      return It != PreferredPartnerL.end() && !EmittedR[It->second];
    }
    auto It = PreferredPartnerR.find(Idx);
    return It != PreferredPartnerR.end() && !EmittedL[It->second];
  };

  // Branch-continuity check: if a ready op consumes a value produced inside a
  // BRANCH segment on the same side, speculating it outside would force a
  // JoinBB PHI and split the branch block needlessly.
  auto dependsOnBranchVal = [&](unsigned Idx, bool IsLeft) -> bool {
    const BlockDDG &DDG = IsLeft ? DDGL : DDGR;
    const auto &InBr = IsLeft ? InBranchL : InBranchR;
    for (unsigned Pred : DDG.Preds[Idx]) {
      if (InBr[Pred])
        return true;
    }
    return false;
  };

  // Simulated value equivalence map for exact select cost evaluation:
  // Each emitted instruction gets a synthetic merged ID; if L and R map to the
  // same synthetic ID (or identical original Value*), zero select is needed.
  DenseMap<const Value *, int> SimValIdL;
  DenseMap<const Value *, int> SimValIdR;
  int NextSimId = 1;
  DenseSet<std::pair<const Value *, const Value *>> SimSelectCache;

  auto getCanonicalKey = [&](const Value *V,
                             const DenseMap<const Value *, int> &Map)
      -> intptr_t {
    auto It = Map.find(V);
    if (It != Map.end())
      return -static_cast<intptr_t>(It->second); // negative = synthetic merged id
    return reinterpret_cast<intptr_t>(V);
  };

  auto evalOperandSelectCost = [&](const Value *OpL, const Value *OpR,
                                   bool CommitCache) -> double {
    if (OpL == OpR)
      return 0.0;
    if (isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
      return 0.0;
    intptr_t KL = getCanonicalKey(OpL, SimValIdL);
    intptr_t KR = getCanonicalKey(OpR, SimValIdR);
    if (KL == KR)
      return 0.0;
    auto CacheKey = std::make_pair(reinterpret_cast<const Value *>(KL),
                                   reinterpret_cast<const Value *>(KR));
    if (SimSelectCache.count(CacheKey))
      return 0.0;
    if (CommitCache)
      SimSelectCache.insert(CacheKey);
    if (OpL->getType()->isIntegerTy(1))
      return CostSelectUnit * 0.5;
    int Slots = std::max(1, getVGPRSlots(OpL->getType(), DL));
    return CostSelectUnit * Slots;
  };

  struct PairEval {
    double ImmediateNet = -1e9;
    double EconomicScore = -1e9; // ImmediateNet + AffinityBonus (profitability)
    double SchedPriority = -1e9; // EconomicScore + RegBias + FrontierBias
    double SelectCost = 0.0;
    int NetRegDelta = 0;
    bool SwapOps = false;
    bool Eligible = false;
  };

  unsigned MinUnemittedL = 0;
  unsigned MinUnemittedR = 0;
  bool UseSlidingWindow = (std::max(NL, NR) > LargeBlockThreshold);
  // Local VGPR headroom above the original block's baseline peak: once live
  // VGPRs exceed this budget, the scheduler prefers register-freeing ops and
  // advancing the unemitted frontier over hoarding future VGPR-producing defs.
  int LocalRegHeadroom = std::min(static_cast<int>(SpecVGPRCap) - 4,
                                  std::max(Plan.Cost.PeakVGPROrig + 12, 16));

  auto evaluatePair = [&](unsigned IL, unsigned IR) -> PairEval {
    PairEval Res;
    Instruction *U = DDGL.Insts[IL];
    Instruction *V = DDGR.Insts[IR];
    if (!canMatchInstructions(U, V))
      return Res;

    double Ben = getPairBenefit(U, V) + getCoalescingBonus(U, V);
    unsigned NumOps = U->getNumOperands();

    auto calcSel = [&](bool Swap) -> double {
      // Avoid double-counting identical operand pairs within the same inst
      DenseSet<std::pair<intptr_t, intptr_t>> LocalSeen;
      double Total = 0.0;
      for (unsigned K = 0; K < NumOps; ++K) {
        Value *OpL = U->getOperand(K);
        Value *OpR = V->getOperand((Swap && NumOps == 2) ? (1 - K) : K);
        intptr_t KL = getCanonicalKey(OpL, SimValIdL);
        intptr_t KR = getCanonicalKey(OpR, SimValIdR);
        if (KL == KR)
          continue;
        if (!LocalSeen.insert({KL, KR}).second)
          continue;
        Total += evalOperandSelectCost(OpL, OpR, /*CommitCache=*/false);
      }
      return Total;
    };

    double SelNorm = calcSel(false);
    double SelBest = SelNorm;
    bool SwapBest = false;

    if (isCommutativeBinOp(U) && NumOps == 2) {
      double SelSwap = calcSel(true);
      if (SelSwap + 1e-6 < SelNorm) {
        SelBest = SelSwap;
        SwapBest = true;
      }
    }

    Res.SelectCost = SelBest;
    Res.SwapOps = SwapBest;
    Res.ImmediateNet = Ben - SelBest;

    // Avoid merging SelectInst with SelectInst ONLY when high VGPR pressure
    // makes extra v_cndmask instructions hurt occupancy; otherwise let normal
    // NetGain + chain affinity decide.
    if (isa<SelectInst>(U) && SelBest > CostSelectUnit + 1e-6 &&
        SchedCurVGPR >= SchedVGPRThrottle) {
      Res.ImmediateNet = -1e6;
      Res.EconomicScore = -1e6;
      Res.SchedPriority = -1e6;
      Res.Eligible = false;
      return Res;
    }

    // Separate economic eligibility from scheduling priority so an ineligible
    // pair (e.g. an i1-producing op with RegBias=0) can never shadow a
    // profitable VGPR-producing merge in Step A.
    Res.EconomicScore = Res.ImmediateNet + AffinityBonus.lookup({IL, IR});
    Res.Eligible =
        (Res.ImmediateNet > 0.0) ||
        (PreferredPairs.count({IL, IR}) && Res.EconomicScore > 0.0 &&
         Res.ImmediateNet > -1e5);

    Res.NetRegDelta = estimateNetVGPRDelta(IL, IR);
    Res.SchedPriority = Res.EconomicScore;

    // Smooth, translation-invariant frontier locality bias: favors lockstep
    // frontier pairs over distant independent ops without abrupt block-size
    // discontinuities.
    unsigned DistL = (IL >= MinUnemittedL) ? (IL - MinUnemittedL) : 0;
    unsigned DistR = (IR >= MinUnemittedR) ? (IR - MinUnemittedR) : 0;
    Res.SchedPriority -= 0.02 * static_cast<double>(DistL + DistR);

    // Register-pressure-aware priority: once live VGPRs approach local
    // headroom or AMDGPU occupancy throttle, favor consumers that kill live
    // values over new definitions.
    if (SchedCurVGPR >= LocalRegHeadroom || SchedCurVGPR >= SchedVGPRThrottle) {
      double RegBias = (Res.NetRegDelta > 0) ? (-3.5 * Res.NetRegDelta)
                                             : (-2.5 * Res.NetRegDelta);
      Res.SchedPriority += RegBias;
    }
    return Res;
  };

  auto popAndUnlock = [&](SmallVectorImpl<unsigned> &Ready, unsigned Pos,
                          const BlockDDG &DDG,
                          SmallVectorImpl<unsigned> &RemInDeg) -> unsigned {
    unsigned Idx = Ready[Pos];
    Ready.erase(Ready.begin() + Pos);
    for (unsigned Succ : DDG.Succs[Idx]) {
      if (--RemInDeg[Succ] == 0)
        Ready.push_back(Succ);
    }
    return Idx;
  };

  // Helper: check if unlocking a node immediately creates an eligible merge.
  auto unlocksHighValuePair = [&](unsigned Idx, bool IsLeft,
                                  bool RequireNonIncreasingReg)
      -> std::pair<bool, double> {
    const BlockDDG &MyDDG = IsLeft ? DDGL : DDGR;
    const auto &MyInDeg = IsLeft ? RemInDegL : RemInDegR;
    const auto &OtherReady = IsLeft ? ReadyR : ReadyL;
    bool Found = false;
    double BestPrio = -1e9;
    for (unsigned Succ : MyDDG.Succs[Idx]) {
      if (MyInDeg[Succ] != 1)
        continue; // won't become ready immediately
      for (unsigned OtherIdx : OtherReady) {
        unsigned IL = IsLeft ? Succ : OtherIdx;
        unsigned IR = IsLeft ? OtherIdx : Succ;
        PairEval Ev = evaluatePair(IL, IR);
        if (!Ev.Eligible)
          continue;
        if (RequireNonIncreasingReg && Ev.NetRegDelta > 0)
          continue;
        if (!Found || Ev.SchedPriority > BestPrio) {
          Found = true;
          BestPrio = Ev.SchedPriority;
        }
      }
    }
    return {Found, BestPrio};
  };

  while (!ReadyL.empty() || !ReadyR.empty()) {
    while (MinUnemittedL < NL && EmittedL[MinUnemittedL])
      ++MinUnemittedL;
    while (MinUnemittedR < NR && EmittedR[MinUnemittedR])
      ++MinUnemittedR;

    auto inWindowL = [&](unsigned IL) -> bool {
      return !UseSlidingWindow || (IL <= MinUnemittedL + ReadyWindowSize);
    };
    auto inWindowR = [&](unsigned IR) -> bool {
      return !UseSlidingWindow || (IR <= MinUnemittedR + ReadyWindowSize);
    };

    // Check whether the oldest unemitted frontier op on either side is ready,
    // unheld, and safely speculatable (zero branch split). When live VGPRs
    // exceed local headroom, we prefer advancing such a frontier op rather
    // than hoarding distant VGPR-increasing definitions from later iterations.
    bool FrontierSpecL = (MinUnemittedL < NL) && !EmittedL[MinUnemittedL] &&
                         RemInDegL[MinUnemittedL] == 0 &&
                         !isHeldForPartner(MinUnemittedL, true) &&
                         !dependsOnBranchVal(MinUnemittedL, true) &&
                         canSafelySpeculate(DDGL.Insts[MinUnemittedL]);
    bool FrontierSpecR = (MinUnemittedR < NR) && !EmittedR[MinUnemittedR] &&
                         RemInDegR[MinUnemittedR] == 0 &&
                         !isHeldForPartner(MinUnemittedR, false) &&
                         !dependsOnBranchVal(MinUnemittedR, false) &&
                         canSafelySpeculate(DDGR.Insts[MinUnemittedR]);
    bool DrainRegPressure =
        (SchedCurVGPR >= LocalRegHeadroom) && (FrontierSpecL || FrontierSpecR);

    // A. Find the highest-priority ELIGIBLE pair in ReadyL x ReadyR (within
    // the compile-time sliding ready window on very large blocks).
    int BestPosL = -1, BestPosR = -1;
    PairEval BestEval;
    for (unsigned PL = 0; PL < ReadyL.size(); ++PL) {
      unsigned IL = ReadyL[PL];
      if (!inWindowL(IL))
        continue;
      for (unsigned PR = 0; PR < ReadyR.size(); ++PR) {
        unsigned IR = ReadyR[PR];
        if (!inWindowR(IR))
          continue;
        PairEval Ev = evaluatePair(IL, IR);
        if (!Ev.Eligible)
          continue;
        if (DrainRegPressure && Ev.NetRegDelta > 0 && IL > MinUnemittedL &&
            IR > MinUnemittedR)
          continue;
        if (BestPosL < 0 || Ev.SchedPriority > BestEval.SchedPriority) {
          BestEval = Ev;
          BestPosL = static_cast<int>(PL);
          BestPosR = static_cast<int>(PR);
        }
      }
    }

    if (BestPosL >= 0) {
      unsigned IL = popAndUnlock(ReadyL, BestPosL, DDGL, RemInDegL);
      unsigned IR = popAndUnlock(ReadyR, BestPosR, DDGR, RemInDegR);
      EmittedL[IL] = true;
      EmittedR[IR] = true;
      updateSchedLiveOnEmit(IL, true, /*CountProduced=*/true);
      updateSchedLiveOnEmit(IR, false, /*CountProduced=*/false);
      Instruction *U = DDGL.Insts[IL];
      Instruction *V = DDGR.Insts[IR];

      // Commit select cache entries for this merged pair
      unsigned NumOps = U->getNumOperands();
      for (unsigned K = 0; K < NumOps; ++K) {
        Value *OpL = U->getOperand(K);
        Value *OpR =
            V->getOperand((BestEval.SwapOps && NumOps == 2) ? (1 - K) : K);
        evalOperandSelectCost(OpL, OpR, /*CommitCache=*/true);
      }

      int MergedId = NextSimId++;
      SimValIdL[U] = MergedId;
      SimValIdR[V] = MergedId;

      B2BStep St;
      St.StepKind = B2BStep::MERGE;
      St.LeftI = U;
      St.RightI = V;
      St.SwapRightOperands = BestEval.SwapOps;
      Plan.Steps.push_back(St);
      continue;
    }

    // B. No eligible merge ready right now.
    // Lookahead: can we emit ONE unheld safe-to-speculate pure op (within
    // window & VGPR cap) to immediately unlock an eligible merge?
    int BestSpecPos = -1;
    bool BestSpecIsLeft = true;
    double BestUnlockScore = -1e9;

    if (SchedCurVGPR < SpecVGPRCap) {
      for (unsigned PL = 0; PL < ReadyL.size(); ++PL) {
        unsigned IL = ReadyL[PL];
        if (!inWindowL(IL) || isHeldForPartner(IL, true) ||
            dependsOnBranchVal(IL, true))
          continue;
        if (!canSafelySpeculate(DDGL.Insts[IL]))
          continue;
        bool AtFrontier = (IL == MinUnemittedL);
        auto Unl = unlocksHighValuePair(
            IL, true, /*RequireNonIncreasingReg=*/DrainRegPressure && !AtFrontier);
        if (!Unl.first)
          continue;
        double Score =
            Unl.second -
            0.02 * static_cast<double>(IL >= MinUnemittedL ? IL - MinUnemittedL
                                                           : 0);
        if (BestSpecPos < 0 || Score > BestUnlockScore) {
          BestUnlockScore = Score;
          BestSpecPos = static_cast<int>(PL);
          BestSpecIsLeft = true;
        }
      }
      for (unsigned PR = 0; PR < ReadyR.size(); ++PR) {
        unsigned IR = ReadyR[PR];
        if (!inWindowR(IR) || isHeldForPartner(IR, false) ||
            dependsOnBranchVal(IR, false))
          continue;
        if (!canSafelySpeculate(DDGR.Insts[IR]))
          continue;
        bool AtFrontier = (IR == MinUnemittedR);
        auto Unl = unlocksHighValuePair(
            IR, false,
            /*RequireNonIncreasingReg=*/DrainRegPressure && !AtFrontier);
        if (!Unl.first)
          continue;
        double Score =
            Unl.second -
            0.02 * static_cast<double>(IR >= MinUnemittedR ? IR - MinUnemittedR
                                                           : 0);
        if (BestSpecPos < 0 || Score > BestUnlockScore) {
          BestUnlockScore = Score;
          BestSpecPos = static_cast<int>(PR);
          BestSpecIsLeft = false;
        }
      }
    }

    if (BestSpecPos >= 0) {
      if (BestSpecIsLeft) {
        unsigned IL = popAndUnlock(ReadyL, BestSpecPos, DDGL, RemInDegL);
        EmittedL[IL] = true;
        updateSchedLiveOnEmit(IL, true, /*CountProduced=*/true);
        Instruction *U = DDGL.Insts[IL];
        SimValIdL[U] = NextSimId++;
        Plan.Steps.push_back({B2BStep::SPECULATE_L, U, nullptr, false});
      } else {
        unsigned IR = popAndUnlock(ReadyR, BestSpecPos, DDGR, RemInDegR);
        EmittedR[IR] = true;
        updateSchedLiveOnEmit(IR, false, /*CountProduced=*/true);
        Instruction *V = DDGR.Insts[IR];
        SimValIdR[V] = NextSimId++;
        Plan.Steps.push_back({B2BStep::SPECULATE_R, nullptr, V, false});
      }
      continue;
    }

    // C. Emit an unheld safe-to-speculate pure op within window & VGPR cap.
    // Under register pressure or on large blocks, prefer earliest program order
    // (draining the frontier to free live registers); otherwise prefer ops with
    // the most successors to unlock partner chains faster.
    int AnySpecPos = -1;
    bool AnySpecIsLeft = true;
    bool PreferEarliest = UseSlidingWindow || DrainRegPressure;
    unsigned BestSpecMetric =
        PreferEarliest ? std::numeric_limits<unsigned>::max() : 0;
    if (SchedCurVGPR < SpecVGPRCap || DrainRegPressure) {
      for (unsigned PL = 0; PL < ReadyL.size(); ++PL) {
        unsigned IL = ReadyL[PL];
        if (!inWindowL(IL) || isHeldForPartner(IL, true) ||
            dependsOnBranchVal(IL, true))
          continue;
        if (SchedCurVGPR >= SpecVGPRCap && IL != MinUnemittedL)
          continue;
        if (!canSafelySpeculate(DDGL.Insts[IL]))
          continue;
        bool Better = PreferEarliest
                          ? (IL < BestSpecMetric)
                          : (AnySpecPos < 0 ||
                             DDGL.Succs[IL].size() > BestSpecMetric);
        if (Better) {
          AnySpecPos = static_cast<int>(PL);
          AnySpecIsLeft = true;
          BestSpecMetric = PreferEarliest ? IL : DDGL.Succs[IL].size();
        }
      }
      for (unsigned PR = 0; PR < ReadyR.size(); ++PR) {
        unsigned IR = ReadyR[PR];
        if (!inWindowR(IR) || isHeldForPartner(IR, false) ||
            dependsOnBranchVal(IR, false))
          continue;
        if (SchedCurVGPR >= SpecVGPRCap && IR != MinUnemittedR)
          continue;
        if (!canSafelySpeculate(DDGR.Insts[IR]))
          continue;
        bool Better = PreferEarliest
                          ? (IR < BestSpecMetric)
                          : (AnySpecPos < 0 ||
                             DDGR.Succs[IR].size() > BestSpecMetric);
        if (Better) {
          AnySpecPos = static_cast<int>(PR);
          AnySpecIsLeft = false;
          BestSpecMetric = PreferEarliest ? IR : DDGR.Succs[IR].size();
        }
      }
    }

    if (AnySpecPos >= 0) {
      if (AnySpecIsLeft) {
        unsigned IL = popAndUnlock(ReadyL, AnySpecPos, DDGL, RemInDegL);
        EmittedL[IL] = true;
        updateSchedLiveOnEmit(IL, true, /*CountProduced=*/true);
        Instruction *U = DDGL.Insts[IL];
        SimValIdL[U] = NextSimId++;
        Plan.Steps.push_back({B2BStep::SPECULATE_L, U, nullptr, false});
      } else {
        unsigned IR = popAndUnlock(ReadyR, AnySpecPos, DDGR, RemInDegR);
        EmittedR[IR] = true;
        updateSchedLiveOnEmit(IR, false, /*CountProduced=*/true);
        Instruction *V = DDGR.Insts[IR];
        SimValIdR[V] = NextSimId++;
        Plan.Steps.push_back({B2BStep::SPECULATE_R, nullptr, V, false});
      }
      continue;
    }

    // D. Emit unheld branch-bound ops (preferring earliest program order within
    // sliding window so large unrolled blocks finish iteration k before k+1).
    int BrPosL = -1, BrPosR = -1;
    unsigned BestBrOrderL = std::numeric_limits<unsigned>::max();
    unsigned BestBrOrderR = std::numeric_limits<unsigned>::max();
    for (unsigned PL = 0; PL < ReadyL.size(); ++PL) {
      unsigned IL = ReadyL[PL];
      if (!isHeldForPartner(IL, true) && inWindowL(IL) && IL < BestBrOrderL) {
        BrPosL = static_cast<int>(PL);
        BestBrOrderL = IL;
      }
    }
    for (unsigned PR = 0; PR < ReadyR.size(); ++PR) {
      unsigned IR = ReadyR[PR];
      if (!isHeldForPartner(IR, false) && inWindowR(IR) && IR < BestBrOrderR) {
        BrPosR = static_cast<int>(PR);
        BestBrOrderR = IR;
      }
    }

    // Deadlock breaker: if every ready instruction in window is held for a
    // partner (mutual cross-order or partner outside window), advance the
    // lagging side (by normalized progress) rather than unilaterally draining
    // Left, so the opposite frontier can re-synchronize immediately.
    if (BrPosL < 0 && BrPosR < 0) {
      AuditDeadlocks++;
      bool AdvanceLeft = !ReadyL.empty();
      if (EnableAcyclicSeedGrow && !ReadyL.empty() && !ReadyR.empty()) {
        unsigned EarliestL = *std::min_element(ReadyL.begin(), ReadyL.end());
        unsigned EarliestR = *std::min_element(ReadyR.begin(), ReadyR.end());
        uint64_t ProgL = static_cast<uint64_t>(EarliestL) *
                         static_cast<uint64_t>(std::max(1u, NR));
        uint64_t ProgR = static_cast<uint64_t>(EarliestR) *
                         static_cast<uint64_t>(std::max(1u, NL));
        AdvanceLeft = (ProgL <= ProgR);
      }
      if (AdvanceLeft) {
        unsigned BestP = 0;
        for (unsigned P = 1; P < ReadyL.size(); ++P)
          if (ReadyL[P] < ReadyL[BestP])
            BestP = P;
        unsigned IL = popAndUnlock(ReadyL, BestP, DDGL, RemInDegL);
        EmittedL[IL] = true;
        updateSchedLiveOnEmit(IL, true, /*CountProduced=*/true);
        Instruction *U = DDGL.Insts[IL];
        SimValIdL[U] = NextSimId++;
        if (SchedCurVGPR < SpecVGPRCap && canSafelySpeculate(U) &&
            !dependsOnBranchVal(IL, true))
          Plan.Steps.push_back({B2BStep::SPECULATE_L, U, nullptr, false});
        else {
          InBranchL[IL] = true;
          Plan.Steps.push_back({B2BStep::BRANCH_L, U, nullptr, false});
        }
      } else if (!ReadyR.empty()) {
        unsigned BestP = 0;
        for (unsigned P = 1; P < ReadyR.size(); ++P)
          if (ReadyR[P] < ReadyR[BestP])
            BestP = P;
        unsigned IR = popAndUnlock(ReadyR, BestP, DDGR, RemInDegR);
        EmittedR[IR] = true;
        updateSchedLiveOnEmit(IR, false, /*CountProduced=*/true);
        Instruction *V = DDGR.Insts[IR];
        SimValIdR[V] = NextSimId++;
        if (SchedCurVGPR < SpecVGPRCap && canSafelySpeculate(V) &&
            !dependsOnBranchVal(IR, false))
          Plan.Steps.push_back({B2BStep::SPECULATE_R, nullptr, V, false});
        else {
          InBranchR[IR] = true;
          Plan.Steps.push_back({B2BStep::BRANCH_R, nullptr, V, false});
        }
      }
      continue;
    }

    if (BrPosL >= 0) {
      unsigned IL = popAndUnlock(ReadyL, BrPosL, DDGL, RemInDegL);
      EmittedL[IL] = true;
      InBranchL[IL] = true;
      updateSchedLiveOnEmit(IL, true, /*CountProduced=*/true);
      Instruction *U = DDGL.Insts[IL];
      SimValIdL[U] = NextSimId++;
      Plan.Steps.push_back({B2BStep::BRANCH_L, U, nullptr, false});
    }
    if (BrPosR >= 0) {
      unsigned IR = popAndUnlock(ReadyR, BrPosR, DDGR, RemInDegR);
      EmittedR[IR] = true;
      InBranchR[IR] = true;
      updateSchedLiveOnEmit(IR, false, /*CountProduced=*/true);
      Instruction *V = DDGR.Insts[IR];
      SimValIdR[V] = NextSimId++;
      Plan.Steps.push_back({B2BStep::BRANCH_R, nullptr, V, false});
    }
  }

  // 4. Coalesce steps into 3-state emission segments (SHARED vs BRANCH)
  for (const auto &St : Plan.Steps) {
    bool IsBr = (St.StepKind == B2BStep::BRANCH_L ||
                 St.StepKind == B2BStep::BRANCH_R);
    if (Plan.Segments.empty() || Plan.Segments.back().IsBranch != IsBr) {
      B2BSegment Seg;
      Seg.IsBranch = IsBr;
      Plan.Segments.push_back(Seg);
    }
    auto &CurSeg = Plan.Segments.back();
    if (!IsBr) {
      CurSeg.SharedSteps.push_back(St);
    } else if (St.StepKind == B2BStep::BRANCH_L) {
      CurSeg.BranchLeftInsts.push_back(St.LeftI);
    } else {
      CurSeg.BranchRightInsts.push_back(St.RightI);
    }
  }

  // Helper: drop empty segments and fuse adjacent same-kind segments.
  auto normalizeSegments = [](SmallVectorImpl<B2BSegment> &Segs) {
    SmallVector<B2BSegment, 8> Out;
    for (auto &Seg : Segs) {
      if (!Seg.IsBranch) {
        if (Seg.SharedSteps.empty())
          continue;
        if (!Out.empty() && !Out.back().IsBranch) {
          Out.back().SharedSteps.append(Seg.SharedSteps.begin(),
                                        Seg.SharedSteps.end());
        } else {
          Out.push_back(std::move(Seg));
        }
      } else {
        if (Seg.BranchLeftInsts.empty() && Seg.BranchRightInsts.empty())
          continue;
        if (!Out.empty() && Out.back().IsBranch) {
          Out.back().BranchLeftInsts.append(Seg.BranchLeftInsts.begin(),
                                            Seg.BranchLeftInsts.end());
          Out.back().BranchRightInsts.append(Seg.BranchRightInsts.begin(),
                                             Seg.BranchRightInsts.end());
        } else {
          Out.push_back(std::move(Seg));
        }
      }
    }
    Segs.assign(Out.begin(), Out.end());
  };

  // Optimization: sink SPECULATE_L/R ops from a SHARED segment into an
  // immediately following BRANCH segment on the same side if ALL their users
  // and DDG successors live inside that branch segment (avoids pointless
  // speculation!). When SinkNonTrailing is true, scans past MERGE steps as
  // well since pure non-memory ops have no memory ordering edges.
  auto sinkExclusiveSpecs = [&](SmallVectorImpl<B2BSegment> &Segs,
                                bool SinkNonTrailing) {
    for (unsigned S = 0; S + 1 < Segs.size(); ++S) {
      if (Segs[S].IsBranch || !Segs[S + 1].IsBranch)
        continue;
      auto &Shared = Segs[S].SharedSteps;
      auto &NextBr = Segs[S + 1];

      SmallPtrSet<const Instruction *, 16> BrLSet(
          NextBr.BranchLeftInsts.begin(), NextBr.BranchLeftInsts.end());
      SmallPtrSet<const Instruction *, 16> BrRSet(
          NextBr.BranchRightInsts.begin(), NextBr.BranchRightInsts.end());

      SmallVector<Instruction *, 4> SunkL, SunkR;
      if (!SinkNonTrailing) {
        while (!Shared.empty()) {
          const auto &Back = Shared.back();
          if (Back.StepKind == B2BStep::SPECULATE_L &&
              !NextBr.BranchLeftInsts.empty()) {
            bool OnlyInBrL = true;
            for (User *Usr : Back.LeftI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrLSet.count(UI)) {
                OnlyInBrL = false;
                break;
              }
            }
            if (OnlyInBrL) {
              SunkL.push_back(Back.LeftI);
              BrLSet.insert(Back.LeftI);
              Shared.pop_back();
              continue;
            }
          } else if (Back.StepKind == B2BStep::SPECULATE_R &&
                     !NextBr.BranchRightInsts.empty()) {
            bool OnlyInBrR = true;
            for (User *Usr : Back.RightI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrRSet.count(UI)) {
                OnlyInBrR = false;
                break;
              }
            }
            if (OnlyInBrR) {
              SunkR.push_back(Back.RightI);
              BrRSet.insert(Back.RightI);
              Shared.pop_back();
              continue;
            }
          }
          break;
        }
      } else {
        SmallVector<bool, 32> Removed(Shared.size(), false);
        for (int K = static_cast<int>(Shared.size()) - 1; K >= 0; --K) {
          const auto &St = Shared[K];
          if (St.StepKind == B2BStep::SPECULATE_L &&
              !NextBr.BranchLeftInsts.empty()) {
            bool OnlyInBrL = true;
            for (User *Usr : St.LeftI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrLSet.count(UI)) {
                OnlyInBrL = false;
                break;
              }
            }
            if (OnlyInBrL) {
              unsigned IdxL = DDGL.InstToIdx[St.LeftI];
              for (unsigned Succ : DDGL.Succs[IdxL]) {
                if (!BrLSet.count(DDGL.Insts[Succ])) {
                  OnlyInBrL = false;
                  break;
                }
              }
            }
            if (OnlyInBrL) {
              SunkL.push_back(St.LeftI);
              BrLSet.insert(St.LeftI);
              Removed[K] = true;
            }
          } else if (St.StepKind == B2BStep::SPECULATE_R &&
                     !NextBr.BranchRightInsts.empty()) {
            bool OnlyInBrR = true;
            for (User *Usr : St.RightI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrRSet.count(UI)) {
                OnlyInBrR = false;
                break;
              }
            }
            if (OnlyInBrR) {
              unsigned IdxR = DDGR.InstToIdx[St.RightI];
              for (unsigned Succ : DDGR.Succs[IdxR]) {
                if (!BrRSet.count(DDGR.Insts[Succ])) {
                  OnlyInBrR = false;
                  break;
                }
              }
            }
            if (OnlyInBrR) {
              SunkR.push_back(St.RightI);
              BrRSet.insert(St.RightI);
              Removed[K] = true;
            }
          }
        }
        if (!SunkL.empty() || !SunkR.empty()) {
          SmallVector<B2BStep, 32> Kept;
          Kept.reserve(Shared.size());
          for (unsigned K = 0; K < Shared.size(); ++K)
            if (!Removed[K])
              Kept.push_back(Shared[K]);
          Shared = std::move(Kept);
        }
      }

      if (!SunkL.empty()) {
        std::reverse(SunkL.begin(), SunkL.end());
        NextBr.BranchLeftInsts.insert(NextBr.BranchLeftInsts.begin(),
                                      SunkL.begin(), SunkL.end());
      }
      if (!SunkR.empty()) {
        std::reverse(SunkR.begin(), SunkR.end());
        NextBr.BranchRightInsts.insert(NextBr.BranchRightInsts.begin(),
                                       SunkR.begin(), SunkR.end());
      }
    }
  };

  sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/false);
  normalizeSegments(Plan.Segments);

  SmallVector<B2BSegment, 8> OrigSegments;
  bool TriedBranchCoalescing = false;
  if (EnableBranchCoalescing) {
    OrigSegments = Plan.Segments;
    sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/true);
    normalizeSegments(Plan.Segments);

    // Exact DDG reachability branch coalescing:
    // For any triple (BRANCH_A, SHARED_M, BRANCH_B), let DepOnA be all steps
    // in SHARED_M transitively reachable from BRANCH_A (treating each MERGE
    // step as one contracted node), and AncOfB be all steps in SHARED_M that
    // can transitively reach BRANCH_B. BRANCH_A and BRANCH_B can be legally
    // coalesced into ONE branch segment iff DepOnA ∩ AncOfB == ∅. To keep
    // VGPR live ranges minimal, we partition SHARED_M using whichever side
    // moves fewer steps across the branch boundary (min(|AncOfB|, |DepOnA|)).
    bool Changed = true;
    while (Changed) {
      Changed = false;
      for (unsigned S = 0; S + 2 < Plan.Segments.size(); ++S) {
        if (!Plan.Segments[S].IsBranch || Plan.Segments[S + 1].IsBranch ||
            !Plan.Segments[S + 2].IsBranch)
          continue;

        const auto &SegA = Plan.Segments[S];
        const auto &SegM = Plan.Segments[S + 1];
        const auto &SegB = Plan.Segments[S + 2];

        DenseSet<unsigned> AL, AR, BL, BR;
        for (Instruction *U : SegA.BranchLeftInsts)
          AL.insert(DDGL.InstToIdx[U]);
        for (Instruction *V : SegA.BranchRightInsts)
          AR.insert(DDGR.InstToIdx[V]);
        for (Instruction *U : SegB.BranchLeftInsts)
          BL.insert(DDGL.InstToIdx[U]);
        for (Instruction *V : SegB.BranchRightInsts)
          BR.insert(DDGR.InstToIdx[V]);

        unsigned NM = SegM.SharedSteps.size();
        DenseMap<unsigned, unsigned> StepOfL, StepOfR;
        StepOfL.reserve(NM);
        StepOfR.reserve(NM);
        for (unsigned K = 0; K < NM; ++K) {
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI)
            StepOfL[DDGL.InstToIdx[St.LeftI]] = K;
          if (St.RightI)
            StepOfR[DDGR.InstToIdx[St.RightI]] = K;
        }

        // Forward reachability from SegA through SegM
        SmallVector<bool, 32> DepOnA(NM, false);
        SmallVector<unsigned, 32> Q;
        for (unsigned U : AL)
          for (unsigned Succ : DDGL.Succs[U]) {
            auto It = StepOfL.find(Succ);
            if (It != StepOfL.end() && !DepOnA[It->second]) {
              DepOnA[It->second] = true;
              Q.push_back(It->second);
            }
          }
        for (unsigned V : AR)
          for (unsigned Succ : DDGR.Succs[V]) {
            auto It = StepOfR.find(Succ);
            if (It != StepOfR.end() && !DepOnA[It->second]) {
              DepOnA[It->second] = true;
              Q.push_back(It->second);
            }
          }
        while (!Q.empty()) {
          unsigned K = Q.pop_back_val();
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI) {
            for (unsigned Succ : DDGL.Succs[DDGL.InstToIdx[St.LeftI]]) {
              auto It = StepOfL.find(Succ);
              if (It != StepOfL.end() && !DepOnA[It->second]) {
                DepOnA[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
          if (St.RightI) {
            for (unsigned Succ : DDGR.Succs[DDGR.InstToIdx[St.RightI]]) {
              auto It = StepOfR.find(Succ);
              if (It != StepOfR.end() && !DepOnA[It->second]) {
                DepOnA[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
        }

        bool Blocked = false;
        for (unsigned K = 0; K < NM && !Blocked; ++K) {
          if (!DepOnA[K])
            continue;
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI) {
            for (unsigned Succ : DDGL.Succs[DDGL.InstToIdx[St.LeftI]])
              if (BL.count(Succ))
                Blocked = true;
          }
          if (St.RightI) {
            for (unsigned Succ : DDGR.Succs[DDGR.InstToIdx[St.RightI]])
              if (BR.count(Succ))
                Blocked = true;
          }
        }
        if (Blocked)
          continue;

        // Backward reachability from SegB through SegM (disjoint from DepOnA)
        SmallVector<bool, 32> AncOfB(NM, false);
        for (unsigned U : BL)
          for (unsigned Pred : DDGL.Preds[U]) {
            auto It = StepOfL.find(Pred);
            if (It != StepOfL.end() && !AncOfB[It->second]) {
              AncOfB[It->second] = true;
              Q.push_back(It->second);
            }
          }
        for (unsigned V : BR)
          for (unsigned Pred : DDGR.Preds[V]) {
            auto It = StepOfR.find(Pred);
            if (It != StepOfR.end() && !AncOfB[It->second]) {
              AncOfB[It->second] = true;
              Q.push_back(It->second);
            }
          }
        while (!Q.empty()) {
          unsigned K = Q.pop_back_val();
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI) {
            for (unsigned Pred : DDGL.Preds[DDGL.InstToIdx[St.LeftI]]) {
              auto It = StepOfL.find(Pred);
              if (It != StepOfL.end() && !AncOfB[It->second]) {
                AncOfB[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
          if (St.RightI) {
            for (unsigned Pred : DDGR.Preds[DDGR.InstToIdx[St.RightI]]) {
              auto It = StepOfR.find(Pred);
              if (It != StepOfR.end() && !AncOfB[It->second]) {
                AncOfB[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
        }

        unsigned NumDepOnA = 0, NumAncOfB = 0;
        for (unsigned K = 0; K < NM; ++K) {
          if (DepOnA[K])
            NumDepOnA++;
          if (AncOfB[K])
            NumAncOfB++;
        }
        bool MoveBUp = (NumAncOfB <= NumDepOnA);

        B2BSegment BeforeShared, MergedBr, AfterShared;
        BeforeShared.IsBranch = false;
        MergedBr.IsBranch = true;
        AfterShared.IsBranch = false;

        for (unsigned K = 0; K < NM; ++K) {
          bool PutBefore = MoveBUp ? AncOfB[K] : !DepOnA[K];
          if (PutBefore)
            BeforeShared.SharedSteps.push_back(SegM.SharedSteps[K]);
          else
            AfterShared.SharedSteps.push_back(SegM.SharedSteps[K]);
        }

        MergedBr.BranchLeftInsts.append(SegA.BranchLeftInsts.begin(),
                                        SegA.BranchLeftInsts.end());
        MergedBr.BranchLeftInsts.append(SegB.BranchLeftInsts.begin(),
                                        SegB.BranchLeftInsts.end());
        MergedBr.BranchRightInsts.append(SegA.BranchRightInsts.begin(),
                                         SegA.BranchRightInsts.end());
        MergedBr.BranchRightInsts.append(SegB.BranchRightInsts.begin(),
                                         SegB.BranchRightInsts.end());

        SmallVector<B2BSegment, 8> NewSegs;
        for (unsigned I = 0; I < S; ++I)
          NewSegs.push_back(std::move(Plan.Segments[I]));
        if (!BeforeShared.SharedSteps.empty())
          NewSegs.push_back(std::move(BeforeShared));
        NewSegs.push_back(std::move(MergedBr));
        if (!AfterShared.SharedSteps.empty())
          NewSegs.push_back(std::move(AfterShared));
        for (unsigned I = S + 3; I < Plan.Segments.size(); ++I)
          NewSegs.push_back(std::move(Plan.Segments[I]));

        Plan.Segments = std::move(NewSegs);
        normalizeSegments(Plan.Segments);
        sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/true);
        normalizeSegments(Plan.Segments);
        TriedBranchCoalescing = true;
        Changed = true;
        break;
      }
    }
    if (!TriedBranchCoalescing && Plan.Segments.size() != OrigSegments.size())
      TriedBranchCoalescing = true;
  }

  // 5. Exact GPU NetGain accounting over finalized segments
  // Re-simulate exact SelectCache & peak VGPR pressure across finalized plan.
  bool IsNVPTXTarget =
      Triple(LeftBB->getModule()->getTargetTriple()).isNVPTX();
  int SavedPeakVGPROrig = Plan.Cost.PeakVGPROrig;

  auto evaluateSegmentsCost =
      [&](const SmallVectorImpl<B2BSegment> &Segs) -> B2BCostBreakdown {
    B2BCostBreakdown Cost;
    Cost.PeakVGPROrig = SavedPeakVGPROrig;
    DenseMap<const Value *, int> FinalIdL, FinalIdR;
    int FinalNextId = 1;
    DenseSet<std::pair<intptr_t, intptr_t>> FinalSelectCache;

    auto finalKey = [&](const Value *V,
                        const DenseMap<const Value *, int> &Map) -> intptr_t {
      auto It = Map.find(V);
      if (It != Map.end())
        return -static_cast<intptr_t>(It->second);
      return reinterpret_cast<intptr_t>(V);
    };

    auto isAMDGPUInlineConstant = [](const Value *V) -> bool {
      if (auto *CI = dyn_cast<ConstantInt>(V)) {
        if (CI->getBitWidth() <= 64) {
          int64_t SVal = CI->getSExtValue();
          return SVal >= -16 && SVal <= 64;
        }
        return false;
      }
      if (auto *CFP = dyn_cast<ConstantFP>(V)) {
        if (CFP->isZero())
          return true;
        const APFloat &APF = CFP->getValueAPF();
        if (APF.isNaN() || APF.isInfinity())
          return false;
        double D = 0.0;
        if (CFP->getType()->isFloatTy())
          D = static_cast<double>(APF.convertToFloat());
        else if (CFP->getType()->isDoubleTy())
          D = APF.convertToDouble();
        else
          return false;
        double A = std::abs(D);
        return A == 0.5 || A == 1.0 || A == 2.0 || A == 4.0;
      }
      return isa<ConstantPointerNull>(V);
    };

    auto chargeSelect = [&](const Value *OpL, const Value *OpR) {
      if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
        return;
      intptr_t KL = finalKey(OpL, FinalIdL);
      intptr_t KR = finalKey(OpR, FinalIdR);
      if (KL == KR)
        return;
      if (!FinalSelectCache.insert({KL, KR}).second)
        return;
      Cost.NumSelects++;
      if (OpL->getType()->isIntegerTy(1))
        Cost.SelectCost += CostSelectUnit * 0.5;
      else {
        int Slots = std::max(1, getVGPRSlots(OpL->getType(), DL));
        double UnitCost = CostSelectUnit;
        if (!IsNVPTXTarget && isa<Constant>(OpL) && isa<Constant>(OpR) &&
            !isAMDGPUInlineConstant(OpL) && !isAMDGPUInlineConstant(OpR))
          UnitCost += 0.75 * CostSelectUnit;
        Cost.SelectCost += UnitCost * Slots;
      }
    };

    // Track approximate live VGPR slots across the merged stream
    DenseMap<const Value *, unsigned> RemUses;
    DenseMap<const Value *, const Value *> MergedRep;
    DenseSet<const Value *> LiveVals;
    int CurVGPR = 0;
    int PeakVGPRNew = 0;

    auto isTrackedVGPR = [&](const Value *V) -> bool {
      if (!V || isa<Constant>(V) || isa<BasicBlock>(V) || isa<Function>(V))
        return false;
      if (getVGPRSlots(V->getType(), DL) <= 0)
        return false;
      if (GPUDA) {
        auto *VI = dyn_cast<Instruction>(V);
        if ((!VI || !FreshDivergentBBs.count(VI->getParent())) &&
            GPUDA->isUniform(*V))
          return false;
      }
      return true;
    };

    auto countBlockUses = [&](const BlockDDG &DDG) {
      for (unsigned Idx = 0; Idx < DDG.Insts.size(); ++Idx) {
        Instruction *I = DDG.Insts[Idx];
        for (Use &Op : I->operands()) {
          Value *V = Op.get();
          if (isTrackedVGPR(V)) {
            RemUses[V]++;
            auto *OpI = dyn_cast<Instruction>(V);
            if (!OpI || (OpI->getParent() != LeftBB &&
                         OpI->getParent() != RightBB)) {
              if (LiveVals.insert(V).second)
                CurVGPR += getVGPRSlots(V->getType(), DL);
            }
          }
        }
        if (DDG.ExternalUseCount[Idx] > 0 && isTrackedVGPR(I))
          RemUses[I] += DDG.ExternalUseCount[Idx];
      }
    };
    countBlockUses(DDGL);
    countBlockUses(DDGR);
    PeakVGPRNew = std::max(PeakVGPRNew, CurVGPR);

    auto consumeOperands = [&](const Instruction *I) {
      for (const Use &Op : I->operands()) {
        const Value *V = Op.get();
        auto RepIt = MergedRep.find(V);
        if (RepIt != MergedRep.end())
          V = RepIt->second;
        auto It = RemUses.find(V);
        if (It != RemUses.end() && It->second > 0) {
          if (--It->second == 0 && LiveVals.erase(V))
            CurVGPR -= getVGPRSlots(V->getType(), DL);
        }
      }
    };

    auto produceValue = [&](const Value *V) {
      if (isTrackedVGPR(V) && RemUses.lookup(V) > 0) {
        if (LiveVals.insert(V).second)
          CurVGPR += getVGPRSlots(V->getType(), DL);
      }
      PeakVGPRNew = std::max(PeakVGPRNew, CurVGPR);
    };

    for (const auto &Seg : Segs) {
      if (!Seg.IsBranch) {
        for (const auto &St : Seg.SharedSteps) {
          if (St.StepKind == B2BStep::MERGE) {
            Instruction *U = St.LeftI;
            Instruction *V = St.RightI;
            Cost.NumMerged++;
            if (St.SwapRightOperands)
              Cost.NumCommutativeSwaps++;
            Cost.DivBenefit +=
                getPairBenefit(U, V) + getCoalescingBonus(U, V);

            unsigned NumOps = U->getNumOperands();
            for (unsigned K = 0; K < NumOps; ++K) {
              Value *OpL = U->getOperand(K);
              Value *OpR =
                  V->getOperand((St.SwapRightOperands && NumOps == 2) ? (1 - K)
                                                                      : K);
              chargeSelect(OpL, OpR);
            }

            int Mid = FinalNextId++;
            FinalIdL[U] = Mid;
            FinalIdR[V] = Mid;

            if (isTrackedVGPR(V)) {
              unsigned VUses = RemUses.lookup(V);
              if (VUses > 0) {
                RemUses[U] += VUses;
                RemUses.erase(V);
              }
              MergedRep[V] = U;
            }
            produceValue(U);
            consumeOperands(U);
            consumeOperands(V);
          } else if (St.StepKind == B2BStep::SPECULATE_L) {
            Cost.NumSpecL++;
            Cost.SpecCost +=
                CostSpecFactor * getInstructionBenefit(St.LeftI);
            FinalIdL[St.LeftI] = FinalNextId++;
            produceValue(St.LeftI);
            consumeOperands(St.LeftI);
          } else {
            Cost.NumSpecR++;
            Cost.SpecCost +=
                CostSpecFactor * getInstructionBenefit(St.RightI);
            FinalIdR[St.RightI] = FinalNextId++;
            produceValue(St.RightI);
            consumeOperands(St.RightI);
          }
        }
      } else {
        bool HasL = !Seg.BranchLeftInsts.empty();
        bool HasR = !Seg.BranchRightInsts.empty();
        if (HasL && HasR)
          Cost.NumBranch2Way++;
        else if (HasL || HasR)
          Cost.NumBranch1Way++;

        for (Instruction *U : Seg.BranchLeftInsts) {
          FinalIdL[U] = FinalNextId++;
          produceValue(U);
          consumeOperands(U);
        }
        for (Instruction *V : Seg.BranchRightInsts) {
          FinalIdR[V] = FinalNextId++;
          produceValue(V);
          consumeOperands(V);
        }
      }
    }

    if (Plan.IsCanonicalDiamond && Plan.MergeBB) {
      for (PHINode &PN : Plan.MergeBB->phis()) {
        int IdxL = PN.getBasicBlockIndex(LeftBB);
        int IdxR = PN.getBasicBlockIndex(RightBB);
        if (IdxL >= 0 && IdxR >= 0) {
          chargeSelect(PN.getIncomingValue(IdxL), PN.getIncomingValue(IdxR));
        }
      }
    }

    double NewSplitCost = Cost.NumBranch1Way * CostSplit1Way +
                          Cost.NumBranch2Way * CostSplit2Way;
    if (Plan.IsCanonicalDiamond) {
      Cost.SplitCostDelta = NewSplitCost - CostSplit2Way;
    } else {
      Cost.SplitCostDelta = NewSplitCost;
    }

    Cost.PeakVGPRNew = PeakVGPRNew;
    int VGPRDelta = std::max(0, PeakVGPRNew - Cost.PeakVGPROrig);
    double TailSlope =
        (EnableOccupancyAwareCost && DT && DivergentBB) ? 2.0 : 3.0;
    if (VGPRDelta <= RegDeltaThreshold) {
      Cost.RegPressureCost = VGPRDelta * CostRegWeight;
    } else {
      Cost.RegPressureCost =
          RegDeltaThreshold * CostRegWeight +
          (VGPRDelta - RegDeltaThreshold) * (CostRegWeight * TailSlope);
    }

    if (EnableOccupancyAwareCost && DT && DivergentBB) {
      int LiveIn = 0;
      LiveAcrossKey LKey{DivergentBB, {LeftBB, RightBB}};
      auto ItLive = CachedLiveAcrossBB.find(LKey);
      if (ItLive != CachedLiveAcrossBB.end()) {
        LiveIn = ItLive->second;
      } else {
        LiveIn = estimateLiveAcrossVGPR(DivergentBB, LeftBB, RightBB, DT, GPUDA,
                                        LI);
        CachedLiveAcrossBB[LKey] = LiveIn;
      }
      Function *CurF = LeftBB->getParent();
      GPUOccupancyProfile OccProf = getOccupancyProfile(CurF);
      int TotalOrig = std::max(LiveIn, Cost.PeakVGPROrig);
      int TotalNew = TotalOrig + (VGPRDelta * 3 + 3) / 4;
      unsigned WavesOrig = estimateWavesPerSIMD(TotalOrig, CurF);
      unsigned WavesNew = estimateWavesPerSIMD(TotalNew, CurF);

      Cost.LiveAcrossVGPR = LiveIn;
      Cost.WavesOrig = WavesOrig;
      Cost.WavesNew = WavesNew;

      if (TotalNew > TotalOrig && WavesNew < WavesOrig) {
        double OccLoss = static_cast<double>(WavesOrig - WavesNew) /
                         static_cast<double>(WavesOrig);
        double OccMult = (WavesNew <= 1) ? 1.50
                         : (WavesNew == 2) ? 0.85
                         : (WavesNew <= 4) ? 0.50
                                           : 0.20;
        double OccPenalty = OccDropWeight * OccMult * OccLoss;
        Cost.RegPressureCost += OccPenalty;
      }
      if (TotalNew > TotalOrig &&
          TotalOrig >= static_cast<int>(OccProf.HighPressureFloor)) {
        Cost.RegPressureCost += VGPRDelta * (CostRegWeight * 4.0);
      }

      if (ProtectHotLoopColdPath &&
          isColdPathInHotLoopKernel(DivergentBB, LI) && TotalNew > TotalOrig) {
        Function *F = DivergentBB->getParent();
        int HotPeak = getCachedHotLoopPeakVGPR(*F);
        unsigned HotWaves = estimateWavesPerSIMD(HotPeak, F);
        bool CrossesHotTier = (HotPeak > 0 && WavesNew < HotWaves);
        bool CrossesOwnNearHot =
            (WavesNew < WavesOrig && (HotPeak <= 0 || TotalNew + 4 >= HotPeak));
        if (CrossesHotTier || CrossesOwnNearHot) {
          double Loss =
              (WavesOrig > WavesNew)
                  ? static_cast<double>(WavesOrig - WavesNew) /
                        static_cast<double>(WavesOrig)
                  : static_cast<double>(HotWaves - WavesNew) /
                        static_cast<double>(std::max(1u, HotWaves));
          Cost.RegPressureCost +=
              4.0 * OccDropWeight * std::max(0.20, Loss);
        }
      }
    } else {
      if (PeakVGPRNew > MaxBlockVGPRPeak &&
          Cost.PeakVGPROrig <= MaxBlockVGPRPeak) {
        Cost.RegPressureCost +=
            (PeakVGPRNew - MaxBlockVGPRPeak) * (CostRegWeight * 8.0);
      }
    }
    return Cost;
  };

  if (TriedBranchCoalescing) {
    B2BCostBreakdown OrigCost = evaluateSegmentsCost(OrigSegments);
    B2BCostBreakdown CoalCost = evaluateSegmentsCost(Plan.Segments);
    unsigned OrigSplits = OrigCost.NumBranch1Way + OrigCost.NumBranch2Way;
    unsigned CoalSplits = CoalCost.NumBranch1Way + CoalCost.NumBranch2Way;
    bool RescuesSplitLimit =
        (OrigSplits > MaxBranchSplitsPerBlock &&
         CoalSplits <= MaxBranchSplitsPerBlock &&
         CoalCost.getNetGain() >= MinNetGainThreshold);
    if (CoalCost.getNetGain() >= OrigCost.getNetGain() - 1e-6 ||
        RescuesSplitLimit) {
      Plan.Cost = CoalCost;
    } else {
      Plan.Segments = std::move(OrigSegments);
      Plan.Cost = OrigCost;
    }
  } else {
    Plan.Cost = evaluateSegmentsCost(Plan.Segments);
  }

  if (AuditDDGScheduler && AuditOut) {
    // 1. Direction-1 audit: broken preferred pairs & leftover matchable ops
    DenseSet<PairKey> ActualMerged;
    SmallVector<unsigned, 32> UnmergedL, UnmergedR;
    for (const auto &Seg : Plan.Segments) {
      if (!Seg.IsBranch) {
        for (const auto &St : Seg.SharedSteps) {
          if (St.StepKind == B2BStep::MERGE) {
            ActualMerged.insert(
                {DDGL.InstToIdx[St.LeftI], DDGR.InstToIdx[St.RightI]});
          } else if (St.StepKind == B2BStep::SPECULATE_L) {
            UnmergedL.push_back(DDGL.InstToIdx[St.LeftI]);
          } else if (St.StepKind == B2BStep::SPECULATE_R) {
            UnmergedR.push_back(DDGR.InstToIdx[St.RightI]);
          }
        }
      } else {
        for (Instruction *U : Seg.BranchLeftInsts)
          UnmergedL.push_back(DDGL.InstToIdx[U]);
        for (Instruction *V : Seg.BranchRightInsts)
          UnmergedR.push_back(DDGR.InstToIdx[V]);
      }
    }
    unsigned PrefBroken = 0;
    for (const auto &P : PreferredPairs)
      if (!ActualMerged.count(P))
        PrefBroken++;

    // Greedy max-benefit matching among leftover unmerged instructions
    struct LeftoverCand {
      unsigned IL, IR;
      double Ben;
    };
    SmallVector<LeftoverCand, 32> LeftCands;
    for (unsigned IL : UnmergedL) {
      for (unsigned IR : UnmergedR) {
        if (canMatchInstructions(DDGL.Insts[IL], DDGR.Insts[IR])) {
          double B = getPairBenefit(DDGL.Insts[IL], DDGR.Insts[IR]) +
                     getCoalescingBonus(DDGL.Insts[IL], DDGR.Insts[IR]);
          LeftCands.push_back({IL, IR, B});
        }
      }
    }
    std::sort(LeftCands.begin(), LeftCands.end(),
              [](const LeftoverCand &A, const LeftoverCand &B) {
                return A.Ben > B.Ben;
              });
    DenseSet<unsigned> UsedLeftL, UsedLeftR;
    unsigned LeftoverMatchCnt = 0;
    double LeftoverMatchBen = 0.0;
    for (const auto &C : LeftCands) {
      if (UsedLeftL.count(C.IL) || UsedLeftR.count(C.IR))
        continue;
      UsedLeftL.insert(C.IL);
      UsedLeftR.insert(C.IR);
      LeftoverMatchCnt++;
      LeftoverMatchBen += C.Ben;
    }

    // 2. Direction-2 audit: coalescible BRANCH segment pairs & unsunk specs
    unsigned CoalescibleBranchPairs = 0;
    unsigned UnsunkSpecBeforeBranch = 0;
    for (unsigned S = 0; S + 1 < Plan.Segments.size(); ++S) {
      if (!Plan.Segments[S].IsBranch && Plan.Segments[S + 1].IsBranch) {
        const auto &NextBr = Plan.Segments[S + 1];
        SmallPtrSet<const Instruction *, 16> BrL(NextBr.BranchLeftInsts.begin(),
                                                 NextBr.BranchLeftInsts.end());
        SmallPtrSet<const Instruction *, 16> BrR(
            NextBr.BranchRightInsts.begin(), NextBr.BranchRightInsts.end());
        for (const auto &St : Plan.Segments[S].SharedSteps) {
          if (St.StepKind == B2BStep::SPECULATE_L && !BrL.empty()) {
            bool Only = true;
            for (User *Usr : St.LeftI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrL.count(UI)) {
                Only = false;
                break;
              }
            }
            if (Only)
              UnsunkSpecBeforeBranch++;
          } else if (St.StepKind == B2BStep::SPECULATE_R && !BrR.empty()) {
            bool Only = true;
            for (User *Usr : St.RightI->users()) {
              auto *UI = dyn_cast<Instruction>(Usr);
              if (!UI || !BrR.count(UI)) {
                Only = false;
                break;
              }
            }
            if (Only)
              UnsunkSpecBeforeBranch++;
          }
        }
      }
      if (S + 2 < Plan.Segments.size() && Plan.Segments[S].IsBranch &&
          !Plan.Segments[S + 1].IsBranch && Plan.Segments[S + 2].IsBranch) {
        // Exact reachability test inside SegA -> SegM -> SegB
        const auto &SegA = Plan.Segments[S];
        const auto &SegM = Plan.Segments[S + 1];
        const auto &SegB = Plan.Segments[S + 2];
        DenseSet<unsigned> AL, AR, BL, BR;
        for (Instruction *U : SegA.BranchLeftInsts)
          AL.insert(DDGL.InstToIdx[U]);
        for (Instruction *V : SegA.BranchRightInsts)
          AR.insert(DDGR.InstToIdx[V]);
        for (Instruction *U : SegB.BranchLeftInsts)
          BL.insert(DDGL.InstToIdx[U]);
        for (Instruction *V : SegB.BranchRightInsts)
          BR.insert(DDGR.InstToIdx[V]);

        DenseMap<unsigned, unsigned> StepOfL, StepOfR;
        unsigned NM = SegM.SharedSteps.size();
        for (unsigned K = 0; K < NM; ++K) {
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI)
            StepOfL[DDGL.InstToIdx[St.LeftI]] = K;
          if (St.RightI)
            StepOfR[DDGR.InstToIdx[St.RightI]] = K;
        }
        SmallVector<bool, 32> DepOnA(NM, false);
        SmallVector<unsigned, 32> Q;
        for (unsigned U : AL)
          for (unsigned Succ : DDGL.Succs[U]) {
            auto It = StepOfL.find(Succ);
            if (It != StepOfL.end() && !DepOnA[It->second]) {
              DepOnA[It->second] = true;
              Q.push_back(It->second);
            }
          }
        for (unsigned V : AR)
          for (unsigned Succ : DDGR.Succs[V]) {
            auto It = StepOfR.find(Succ);
            if (It != StepOfR.end() && !DepOnA[It->second]) {
              DepOnA[It->second] = true;
              Q.push_back(It->second);
            }
          }
        while (!Q.empty()) {
          unsigned K = Q.pop_back_val();
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI) {
            for (unsigned Succ : DDGL.Succs[DDGL.InstToIdx[St.LeftI]]) {
              auto It = StepOfL.find(Succ);
              if (It != StepOfL.end() && !DepOnA[It->second]) {
                DepOnA[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
          if (St.RightI) {
            for (unsigned Succ : DDGR.Succs[DDGR.InstToIdx[St.RightI]]) {
              auto It = StepOfR.find(Succ);
              if (It != StepOfR.end() && !DepOnA[It->second]) {
                DepOnA[It->second] = true;
                Q.push_back(It->second);
              }
            }
          }
        }
        bool Blocked = false;
        for (unsigned K = 0; K < NM && !Blocked; ++K) {
          if (!DepOnA[K])
            continue;
          const auto &St = SegM.SharedSteps[K];
          if (St.LeftI) {
            for (unsigned Succ : DDGL.Succs[DDGL.InstToIdx[St.LeftI]])
              if (BL.count(Succ))
                Blocked = true;
          }
          if (St.RightI) {
            for (unsigned Succ : DDGR.Succs[DDGR.InstToIdx[St.RightI]])
              if (BR.count(Succ))
                Blocked = true;
          }
        }
        if (!Blocked)
          CoalescibleBranchPairs++;
      }
    }

    unsigned BrSegs = Plan.Cost.NumBranch1Way + Plan.Cost.NumBranch2Way;
    if (AuditOut) {
      raw_string_ostream OS(*AuditOut);
      OS << "AUDIT_DDG fn=" << LeftBB->getParent()->getName()
         << " algo=" << (UseMWBM ? "mwbm" : "sg")
         << " L=" << LeftBB->getName() << " R=" << RightBB->getName()
         << " NL=" << NL << " NR=" << NR
         << " merged=" << Plan.Cost.NumMerged
         << " spec=" << (Plan.Cost.NumSpecL + Plan.Cost.NumSpecR)
         << " net=" << format("%.2f", Plan.Cost.getNetGain())
         << " profit=" << (Plan.isProfitable() ? 1 : 0)
         << " vgpr=" << Plan.Cost.PeakVGPROrig << "->" << Plan.Cost.PeakVGPRNew
         << " seeds=" << Seeds.size()
         << " chains_ok=" << AuditChainsOk
         << " seed_contend=" << AuditSeedContend
         << " grow_contend=" << AuditGrowContend
         << " pref=" << PreferredPairs.size()
         << " pref_broken=" << PrefBroken
         << " deadlocks=" << AuditDeadlocks
         << " left_match=" << LeftoverMatchCnt
         << " left_ben=" << format("%.1f", LeftoverMatchBen)
         << " br_segs=" << BrSegs
         << " br1w=" << Plan.Cost.NumBranch1Way
         << " br2w=" << Plan.Cost.NumBranch2Way
         << " coal_br=" << CoalescibleBranchPairs
         << " unsunk_spec=" << UnsunkSpecBeforeBranch << "\n";
    }
  }

  return Plan;
  }; // end buildPlanForMode

  std::string FinalAudit;
  Plan = buildPlanForMode(EnableMWBMSeedMatch,
                          AuditDDGScheduler ? &FinalAudit : nullptr);

  if (DumpB2BPlan)
    Plan.print(errs());
  if (AuditDDGScheduler && !FinalAudit.empty())
    errs() << FinalAudit;

  return Plan;
}

//===----------------------------------------------------------------------===//
// Canonical Clean IR CodeGen Helpers (select / branch / not simplification)
//===----------------------------------------------------------------------===//

bool DDGB2BMelder::stripNotCondition(Value *&Cond) {
  bool Flipped = false;
  while (auto *BO = dyn_cast_or_null<BinaryOperator>(Cond)) {
    if (BO->getOpcode() != Instruction::Xor || !BO->getType()->isIntegerTy(1))
      break;
    Value *Op0 = BO->getOperand(0);
    Value *Op1 = BO->getOperand(1);
    if (auto *C1 = dyn_cast<ConstantInt>(Op1)) {
      if (C1->isOne()) {
        Cond = Op0;
        Flipped = !Flipped;
        continue;
      }
    }
    if (auto *C0 = dyn_cast<ConstantInt>(Op0)) {
      if (C0->isOne()) {
        Cond = Op1;
        Flipped = !Flipped;
        continue;
      }
    }
    break;
  }
  return Flipped;
}

Value *DDGB2BMelder::createCleanSelect(Value *Cond, Value *TrueV, Value *FalseV,
                                       IRBuilder<> &Builder, const Twine &Name,
                                       CleanSelectCache *SelectCache) {
  if (stripNotCondition(Cond))
    std::swap(TrueV, FalseV);

  if (auto *CI = dyn_cast<ConstantInt>(Cond))
    return CI->isOne() ? TrueV : FalseV;
  if (TrueV == FalseV)
    return TrueV;
  // Folding `select c, undef, x -> x` is sound when the surviving arm is
  // guaranteed not to be undef/poison. Avoid calling LLVM 12's
  // isGuaranteedNotToBeUndefOrPoison on Instructions while emitting blocks
  // whose terminators have not been created yet (programUndefinedIfPoison
  // dereferences getTerminator() via getSingleSuccessor()).
  auto isSafeNotUndefOrPoison = [](const Value *V) -> bool {
    if (!V || isa<UndefValue>(V))
      return false;
    if (isa<Constant>(V) || isa<Argument>(V))
      return isGuaranteedNotToBeUndefOrPoison(V);
    return false;
  };
  if (isa<UndefValue>(TrueV) && isSafeNotUndefOrPoison(FalseV))
    return FalseV;
  if (isa<UndefValue>(FalseV) && isSafeNotUndefOrPoison(TrueV))
    return TrueV;

  // Collapse redundant nested selects with the same condition:
  //   select c, (select c, a, b), d -> select c, a, d
  //   select c, a, (select c, b, d) -> select c, a, d
  if (auto *SI = dyn_cast<SelectInst>(TrueV)) {
    Value *InnerC = SI->getCondition();
    Value *InnerT = SI->getTrueValue();
    Value *InnerF = SI->getFalseValue();
    if (stripNotCondition(InnerC))
      std::swap(InnerT, InnerF);
    if (InnerC == Cond)
      TrueV = InnerT;
  }
  if (auto *SI = dyn_cast<SelectInst>(FalseV)) {
    Value *InnerC = SI->getCondition();
    Value *InnerT = SI->getTrueValue();
    Value *InnerF = SI->getFalseValue();
    if (stripNotCondition(InnerC))
      std::swap(InnerT, InnerF);
    if (InnerC == Cond)
      FalseV = InnerF;
  }
  if (TrueV == FalseV)
    return TrueV;

  // Canonical i1 select simplifications (cheaper SALU/VCC ops on AMDGPU).
  // Rewriting `select c, true/c, x -> or c, x` or `select c, x, false/c -> and
  // c, x` must only happen when the other arm cannot propagate poison.
  if (TrueV->getType()->isIntegerTy(1)) {
    auto *CT = dyn_cast<ConstantInt>(TrueV);
    auto *CF = dyn_cast<ConstantInt>(FalseV);
    if (CT && CF) {
      if (CT->isOne() && CF->isZero())
        return Cond;
      if (CT->isZero() && CF->isOne())
        return Builder.CreateNot(Cond, Name + ".not");
    }
    if (((CT && CT->isOne()) || TrueV == Cond) &&
        isSafeNotUndefOrPoison(FalseV))
      return Builder.CreateOr(Cond, FalseV, Name + ".or");
    if (((CF && CF->isZero()) || FalseV == Cond) &&
        isSafeNotUndefOrPoison(TrueV))
      return Builder.CreateAnd(Cond, TrueV, Name + ".and");
  }

  if (SelectCache) {
    auto It = SelectCache->find({Cond, {TrueV, FalseV}});
    if (It != SelectCache->end())
      return It->second;
  }

  Value *Sel = Builder.CreateSelect(Cond, TrueV, FalseV, Name);
  if (SelectCache)
    (*SelectCache)[{Cond, {TrueV, FalseV}}] = Sel;
  return Sel;
}

BranchInst *DDGB2BMelder::createCleanCondBranch(Value *Cond, BasicBlock *TrueBB,
                                                BasicBlock *FalseBB,
                                                BasicBlock *InsertAtEnd) {
  if (stripNotCondition(Cond))
    std::swap(TrueBB, FalseBB);
  if (TrueBB == FalseBB)
    return BranchInst::Create(TrueBB, InsertAtEnd);
  if (auto *CI = dyn_cast<ConstantInt>(Cond))
    return BranchInst::Create(CI->isOne() ? TrueBB : FalseBB, InsertAtEnd);
  return BranchInst::Create(TrueBB, FalseBB, Cond, InsertAtEnd);
}

//===----------------------------------------------------------------------===//
// Ultra-Clean 3-State IR CodeGen for Canonical Diamond B2B
//===----------------------------------------------------------------------===//

bool DDGB2BMelder::emitCanonicalDiamond(const B2BPlan &Plan) {
  if (!Plan.IsCanonicalDiamond || !Plan.MergeBB || !Plan.DivergentBB ||
      !Plan.LeftBB || !Plan.RightBB || !Plan.DivergentCond)
    return false;

  BasicBlock *DivergentBB = Plan.DivergentBB;
  BasicBlock *LeftBB = Plan.LeftBB;
  BasicBlock *RightBB = Plan.RightBB;
  BasicBlock *MergeBB = Plan.MergeBB;
  Value *Cond = Plan.DivergentCond;
  auto *CheckDivBr = dyn_cast<BranchInst>(DivergentBB->getTerminator());
  if (!CheckDivBr || !CheckDivBr->isConditional() ||
      CheckDivBr->getSuccessor(0) != LeftBB ||
      CheckDivBr->getSuccessor(1) != RightBB)
    return false;
  Function *F = DivergentBB->getParent();
  LLVMContext &Ctx = F->getContext();

  // Create initial shared block right before MergeBB
  BasicBlock *CurBB = BasicBlock::Create(Ctx, "b2b.shared", F, MergeBB);

  // Redirect DivergentBB unconditionally into CurBB (Cond remains valid in
  // DivergentBB and dominates all generated blocks!)
  Instruction *OldDivBr = DivergentBB->getTerminator();
  BranchInst::Create(CurBB, DivergentBB);
  OldDivBr->eraseFromParent();

  DenseMap<Value *, Value *> MapL;
  DenseMap<Value *, Value *> MapR;

  auto resolveVal = [](Value *V, const DenseMap<Value *, Value *> &Map) -> Value * {
    auto It = Map.find(V);
    return (It != Map.end()) ? It->second : V;
  };

  // Local Select CSE cache keyed on (Cond, (TrueV, FalseV)).
  CleanSelectCache SelectCache;

  auto getOrCreateSelect = [&](Value *VL, Value *VR,
                               IRBuilder<> &Builder) -> Value * {
    return createCleanSelect(Cond, VL, VR, Builder, "b2b.sel", &SelectCache);
  };

  // Precompute which instructions in LeftBB/RightBB are used OUTSIDE their
  // branch segment (by later segments or by MergeBB PHIs) so we only create
  // JoinBB PHIs when genuinely needed.
  auto isUsedOutsideSet =
      [&](Instruction *OrigI,
          const SmallPtrSetImpl<const Instruction *> &LocalSet) -> bool {
    for (User *Usr : OrigI->users()) {
      auto *UI = dyn_cast<Instruction>(Usr);
      if (!UI || !LocalSet.count(UI))
        return true;
    }
    return false;
  };

  // Emit each finalized segment
  for (const auto &Seg : Plan.Segments) {
    if (!Seg.IsBranch) {
      IRBuilder<> Builder(CurBB);
      for (const auto &St : Seg.SharedSteps) {
        if (St.StepKind == B2BStep::MERGE) {
          Instruction *U = St.LeftI;
          Instruction *V = St.RightI;
          Instruction *NewI = U->clone();
          finalizeMergedInst(NewI, U, V);
          NewI->setName(U->hasName() ? U->getName() + ".meld" : "");

          unsigned NumOps = U->getNumOperands();
          for (unsigned K = 0; K < NumOps; ++K) {
            Value *OpL = resolveVal(U->getOperand(K), MapL);
            Value *OpR = resolveVal(
                V->getOperand((St.SwapRightOperands && NumOps == 2) ? (1 - K)
                                                                    : K),
                MapR);
            NewI->setOperand(K, getOrCreateSelect(OpL, OpR, Builder));
          }

          Builder.Insert(NewI);
          MapL[U] = NewI;
          MapR[V] = NewI;
        } else if (St.StepKind == B2BStep::SPECULATE_L) {
          Instruction *U = St.LeftI;
          Instruction *NewI = U->clone();
          sanitizeSpeculatedInst(NewI);
          for (unsigned K = 0; K < U->getNumOperands(); ++K)
            NewI->setOperand(K, resolveVal(U->getOperand(K), MapL));
          Builder.Insert(NewI);
          MapL[U] = NewI;
        } else if (St.StepKind == B2BStep::SPECULATE_R) {
          Instruction *V = St.RightI;
          Instruction *NewI = V->clone();
          sanitizeSpeculatedInst(NewI);
          for (unsigned K = 0; K < V->getNumOperands(); ++K)
            NewI->setOperand(K, resolveVal(V->getOperand(K), MapR));
          Builder.Insert(NewI);
          MapR[V] = NewI;
        }
      }
    } else {
      bool HasL = !Seg.BranchLeftInsts.empty();
      bool HasR = !Seg.BranchRightInsts.empty();
      if (!HasL && !HasR)
        continue;

      // If Cond folds to a constant (possibly after stripping NOT), emit only
      // the taken arm inline in CurBB without creating dead blocks/PHIs.
      Value *BrCond = Cond;
      bool BrFlipped = stripNotCondition(BrCond);
      if (auto *ConstC = dyn_cast<ConstantInt>(BrCond)) {
        bool TakeL = BrFlipped ? ConstC->isZero() : ConstC->isOne();
        IRBuilder<> InlineB(CurBB);
        if (TakeL) {
          for (Instruction *U : Seg.BranchLeftInsts) {
            Instruction *NewU = U->clone();
            for (unsigned K = 0; K < U->getNumOperands(); ++K)
              NewU->setOperand(K, resolveVal(U->getOperand(K), MapL));
            InlineB.Insert(NewU);
            MapL[U] = NewU;
          }
        } else {
          for (Instruction *V : Seg.BranchRightInsts) {
            Instruction *NewV = V->clone();
            for (unsigned K = 0; K < V->getNumOperands(); ++K)
              NewV->setOperand(K, resolveVal(V->getOperand(K), MapR));
            InlineB.Insert(NewV);
            MapR[V] = NewV;
          }
        }
        continue;
      }

      BasicBlock *JoinBB = BasicBlock::Create(Ctx, "b2b.join", F, MergeBB);
      BasicBlock *ThenBB =
          HasL ? BasicBlock::Create(Ctx, "b2b.then", F, JoinBB) : JoinBB;
      BasicBlock *ElseBB =
          HasR ? BasicBlock::Create(Ctx, "b2b.else", F, JoinBB) : JoinBB;

      createCleanCondBranch(Cond, ThenBB, ElseBB, CurBB);

      if (HasL) {
        IRBuilder<> BL(ThenBB);
        SmallPtrSet<const Instruction *, 16> LocalSet(
            Seg.BranchLeftInsts.begin(), Seg.BranchLeftInsts.end());
        for (Instruction *U : Seg.BranchLeftInsts) {
          Instruction *NewU = U->clone();
          for (unsigned K = 0; K < U->getNumOperands(); ++K)
            NewU->setOperand(K, resolveVal(U->getOperand(K), MapL));
          BL.Insert(NewU);
          MapL[U] = NewU;
        }
        BL.CreateBr(JoinBB);

        // Materialize PHIs in JoinBB for any ThenBB values needed downstream
        IRBuilder<> BJ(JoinBB);
        BasicBlock *OtherPred = HasR ? ElseBB : CurBB;
        for (Instruction *U : Seg.BranchLeftInsts) {
          if (!U->getType()->isVoidTy() && isUsedOutsideSet(U, LocalSet)) {
            PHINode *PN = BJ.CreatePHI(U->getType(), 2, "b2b.join.l");
            PN->addIncoming(MapL[U], ThenBB);
            PN->addIncoming(UndefValue::get(U->getType()), OtherPred);
            MapL[U] = PN;
          }
        }
      }

      if (HasR) {
        IRBuilder<> BR(ElseBB);
        SmallPtrSet<const Instruction *, 16> LocalSet(
            Seg.BranchRightInsts.begin(), Seg.BranchRightInsts.end());
        for (Instruction *V : Seg.BranchRightInsts) {
          Instruction *NewV = V->clone();
          for (unsigned K = 0; K < V->getNumOperands(); ++K)
            NewV->setOperand(K, resolveVal(V->getOperand(K), MapR));
          BR.Insert(NewV);
          MapR[V] = NewV;
        }
        BR.CreateBr(JoinBB);

        // Materialize PHIs in JoinBB for any ElseBB values needed downstream
        IRBuilder<> BJ(JoinBB);
        BasicBlock *OtherPred = HasL ? ThenBB : CurBB;
        for (Instruction *V : Seg.BranchRightInsts) {
          if (!V->getType()->isVoidTy() && isUsedOutsideSet(V, LocalSet)) {
            PHINode *PN = BJ.CreatePHI(V->getType(), 2, "b2b.join.r");
            PN->addIncoming(MapR[V], ElseBB);
            PN->addIncoming(UndefValue::get(V->getType()), OtherPred);
            MapR[V] = PN;
          }
        }
      }

      CurBB = JoinBB;
    }
  }

  // Resolve MergeBB PHIs cleanly at the end of CurBB before jumping to MergeBB
  IRBuilder<> EndBuilder(CurBB);
  SmallVector<PHINode *, 8> SingleIncomingPhis;
  for (PHINode &PN : MergeBB->phis()) {
    int IdxL = PN.getBasicBlockIndex(LeftBB);
    int IdxR = PN.getBasicBlockIndex(RightBB);
    if (IdxL < 0 && IdxR < 0)
      continue;

    Value *ResL = (IdxL >= 0) ? resolveVal(PN.getIncomingValue(IdxL), MapL)
                              : UndefValue::get(PN.getType());
    Value *ResR = (IdxR >= 0) ? resolveVal(PN.getIncomingValue(IdxR), MapR)
                              : UndefValue::get(PN.getType());

    Value *MergedVal = getOrCreateSelect(ResL, ResR, EndBuilder);

    // Remove LeftBB and RightBB incoming entries (remove higher index first)
    if (IdxL >= 0 && IdxR >= 0) {
      if (IdxL > IdxR) {
        PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
        PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
      } else {
        PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
        PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
      }
    } else if (IdxL >= 0) {
      PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
    } else if (IdxR >= 0) {
      PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
    }

    PN.addIncoming(MergedVal, CurBB);
    if (PN.getNumIncomingValues() == 1)
      SingleIncomingPhis.push_back(&PN);
  }

  EndBuilder.CreateBr(MergeBB);

  // Fold trivial 1-incoming PHIs in MergeBB
  for (PHINode *PN : SingleIncomingPhis) {
    PN->replaceAllUsesWith(PN->getIncomingValue(0));
    PN->eraseFromParent();
  }

  // Erase old diamond branch blocks
  LeftBB->eraseFromParent();
  RightBB->eraseFromParent();
  invalidateCaches();

  // If Cond was an `xor i1 %c, true` that became dead after unwrapping in
  // createCleanSelect / createCleanCondBranch, erase it cleanly.
  if (auto *CondBO = dyn_cast_or_null<BinaryOperator>(Cond)) {
    Value *Tmp = CondBO;
    if (stripNotCondition(Tmp) && CondBO->use_empty())
      CondBO->eraseFromParent();
  }

  assert(!verifyFunction(*F, &errs()) &&
         "DDGB2BMelder generated invalid LLVM IR!");

  return true;
}

bool DDGB2BMelder::emitMergedBlockBody(const B2BPlan &Plan, Value *Cond,
                                       BasicBlock *TargetBB,
                                       BasicBlock *InsertBeforeBB,
                                       DenseMap<Value *, Value *> &MapL,
                                       DenseMap<Value *, Value *> &MapR,
                                       BasicBlock *&OutExitBB) {
  if (!TargetBB || !InsertBeforeBB || !Cond || !Plan.LeftBB || !Plan.RightBB)
    return false;

  Function *F = TargetBB->getParent();
  LLVMContext &Ctx = F->getContext();
  BasicBlock *CurBB = TargetBB;

  auto resolveVal = [](Value *V,
                       const DenseMap<Value *, Value *> &Map) -> Value * {
    auto It = Map.find(V);
    return (It != Map.end()) ? It->second : V;
  };

  CleanSelectCache SelectCache;
  auto getOrCreateSelect = [&](Value *VL, Value *VR,
                               IRBuilder<> &Builder) -> Value * {
    return createCleanSelect(Cond, VL, VR, Builder, "mw.sel", &SelectCache);
  };

  auto isUsedOutsideSet =
      [&](Instruction *OrigI,
          const SmallPtrSetImpl<const Instruction *> &LocalSet) -> bool {
    for (User *Usr : OrigI->users()) {
      auto *UI = dyn_cast<Instruction>(Usr);
      if (!UI || !LocalSet.count(UI))
        return true;
    }
    return false;
  };

  for (const auto &Seg : Plan.Segments) {
    if (!Seg.IsBranch) {
      IRBuilder<> Builder(CurBB);
      for (const auto &St : Seg.SharedSteps) {
        if (St.StepKind == B2BStep::MERGE) {
          Instruction *U = St.LeftI;
          Instruction *V = St.RightI;
          Instruction *NewI = U->clone();
          finalizeMergedInst(NewI, U, V);
          NewI->setName(U->hasName() ? U->getName() + ".mw" : "");

          unsigned NumOps = U->getNumOperands();
          for (unsigned K = 0; K < NumOps; ++K) {
            Value *OpL = resolveVal(U->getOperand(K), MapL);
            Value *OpR = resolveVal(
                V->getOperand((St.SwapRightOperands && NumOps == 2) ? (1 - K)
                                                                    : K),
                MapR);
            NewI->setOperand(K, getOrCreateSelect(OpL, OpR, Builder));
          }
          Builder.Insert(NewI);
          MapL[U] = NewI;
          MapR[V] = NewI;
        } else if (St.StepKind == B2BStep::SPECULATE_L) {
          Instruction *U = St.LeftI;
          Instruction *NewI = U->clone();
          sanitizeSpeculatedInst(NewI);
          for (unsigned K = 0; K < U->getNumOperands(); ++K)
            NewI->setOperand(K, resolveVal(U->getOperand(K), MapL));
          Builder.Insert(NewI);
          MapL[U] = NewI;
        } else if (St.StepKind == B2BStep::SPECULATE_R) {
          Instruction *V = St.RightI;
          Instruction *NewI = V->clone();
          sanitizeSpeculatedInst(NewI);
          for (unsigned K = 0; K < V->getNumOperands(); ++K)
            NewI->setOperand(K, resolveVal(V->getOperand(K), MapR));
          Builder.Insert(NewI);
          MapR[V] = NewI;
        }
      }
    } else {
      bool HasL = !Seg.BranchLeftInsts.empty();
      bool HasR = !Seg.BranchRightInsts.empty();
      if (!HasL && !HasR)
        continue;

      // If Cond folds to a constant (possibly after stripping NOT), emit only
      // the taken arm inline in CurBB without creating dead blocks/PHIs.
      Value *BrCond = Cond;
      bool BrFlipped = stripNotCondition(BrCond);
      if (auto *ConstC = dyn_cast<ConstantInt>(BrCond)) {
        bool TakeL = BrFlipped ? ConstC->isZero() : ConstC->isOne();
        IRBuilder<> InlineB(CurBB);
        if (TakeL) {
          for (Instruction *U : Seg.BranchLeftInsts) {
            Instruction *NewU = U->clone();
            for (unsigned K = 0; K < U->getNumOperands(); ++K)
              NewU->setOperand(K, resolveVal(U->getOperand(K), MapL));
            InlineB.Insert(NewU);
            MapL[U] = NewU;
          }
        } else {
          for (Instruction *V : Seg.BranchRightInsts) {
            Instruction *NewV = V->clone();
            for (unsigned K = 0; K < V->getNumOperands(); ++K)
              NewV->setOperand(K, resolveVal(V->getOperand(K), MapR));
            InlineB.Insert(NewV);
            MapR[V] = NewV;
          }
        }
        continue;
      }

      BasicBlock *SegJoin =
          BasicBlock::Create(Ctx, "mw.join", F, InsertBeforeBB);
      BasicBlock *ThenBB =
          HasL ? BasicBlock::Create(Ctx, "mw.then", F, SegJoin) : SegJoin;
      BasicBlock *ElseBB =
          HasR ? BasicBlock::Create(Ctx, "mw.else", F, SegJoin) : SegJoin;

      createCleanCondBranch(Cond, ThenBB, ElseBB, CurBB);

      if (HasL) {
        IRBuilder<> BL(ThenBB);
        SmallPtrSet<const Instruction *, 16> LocalSet(
            Seg.BranchLeftInsts.begin(), Seg.BranchLeftInsts.end());
        for (Instruction *U : Seg.BranchLeftInsts) {
          Instruction *NewU = U->clone();
          for (unsigned K = 0; K < U->getNumOperands(); ++K)
            NewU->setOperand(K, resolveVal(U->getOperand(K), MapL));
          BL.Insert(NewU);
          MapL[U] = NewU;
        }
        BL.CreateBr(SegJoin);

        IRBuilder<> BJ(SegJoin);
        BasicBlock *OtherPred = HasR ? ElseBB : CurBB;
        for (Instruction *U : Seg.BranchLeftInsts) {
          if (!U->getType()->isVoidTy() && isUsedOutsideSet(U, LocalSet)) {
            PHINode *PN = BJ.CreatePHI(U->getType(), 2, "mw.join.l");
            PN->addIncoming(MapL[U], ThenBB);
            PN->addIncoming(UndefValue::get(U->getType()), OtherPred);
            MapL[U] = PN;
          }
        }
      }

      if (HasR) {
        IRBuilder<> BR(ElseBB);
        SmallPtrSet<const Instruction *, 16> LocalSet(
            Seg.BranchRightInsts.begin(), Seg.BranchRightInsts.end());
        for (Instruction *V : Seg.BranchRightInsts) {
          Instruction *NewV = V->clone();
          for (unsigned K = 0; K < V->getNumOperands(); ++K)
            NewV->setOperand(K, resolveVal(V->getOperand(K), MapR));
          BR.Insert(NewV);
          MapR[V] = NewV;
        }
        BR.CreateBr(SegJoin);

        IRBuilder<> BJ(SegJoin);
        BasicBlock *OtherPred = HasL ? ThenBB : CurBB;
        for (Instruction *V : Seg.BranchRightInsts) {
          if (!V->getType()->isVoidTy() && isUsedOutsideSet(V, LocalSet)) {
            PHINode *PN = BJ.CreatePHI(V->getType(), 2, "mw.join.r");
            PN->addIncoming(MapR[V], ElseBB);
            PN->addIncoming(UndefValue::get(V->getType()), OtherPred);
            MapR[V] = PN;
          }
        }
      }

      CurBB = SegJoin;
    }
  }

  OutExitBB = CurBB;
  return true;
}

bool DDGB2BMelder::emitMergedClusterPair(const B2BPlan &Plan, Value *Cond,
                                         BasicBlock *JoinBB,
                                         BasicBlock *&OutEntryBB,
                                         BasicBlock *&OutExitBB) {
  if (!JoinBB || !Cond || !Plan.LeftBB || !Plan.RightBB)
    return false;

  BasicBlock *LeftBB = Plan.LeftBB;
  BasicBlock *RightBB = Plan.RightBB;
  Function *F = JoinBB->getParent();
  LLVMContext &Ctx = F->getContext();

  BasicBlock *EntryBB = BasicBlock::Create(Ctx, "mw.shared", F, JoinBB);
  OutEntryBB = EntryBB;

  DenseMap<Value *, Value *> MapL;
  DenseMap<Value *, Value *> MapR;
  BasicBlock *CurBB = nullptr;
  if (!emitMergedBlockBody(Plan, Cond, EntryBB, JoinBB, MapL, MapR, CurBB))
    return false;

  auto resolveVal = [](Value *V,
                       const DenseMap<Value *, Value *> &Map) -> Value * {
    auto It = Map.find(V);
    return (It != Map.end()) ? It->second : V;
  };

  IRBuilder<> EndBuilder(CurBB);
  CleanSelectCache EndSelectCache;
  for (PHINode &PN : JoinBB->phis()) {
    int IdxL = PN.getBasicBlockIndex(LeftBB);
    int IdxR = PN.getBasicBlockIndex(RightBB);
    if (IdxL < 0 && IdxR < 0)
      continue;

    Value *ResL = (IdxL >= 0) ? resolveVal(PN.getIncomingValue(IdxL), MapL)
                              : UndefValue::get(PN.getType());
    Value *ResR = (IdxR >= 0) ? resolveVal(PN.getIncomingValue(IdxR), MapR)
                              : UndefValue::get(PN.getType());

    Value *MergedVal = createCleanSelect(Cond, ResL, ResR, EndBuilder, "mw.sel",
                                         &EndSelectCache);

    if (IdxL >= 0 && IdxR >= 0) {
      if (IdxL > IdxR) {
        PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
        PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
      } else {
        PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
        PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
      }
    } else if (IdxL >= 0) {
      PN.removeIncomingValue(IdxL, /*DeletePHIIfEmpty=*/false);
    } else if (IdxR >= 0) {
      PN.removeIncomingValue(IdxR, /*DeletePHIIfEmpty=*/false);
    }
    PN.addIncoming(MergedVal, CurBB);
  }

  EndBuilder.CreateBr(JoinBB);
  OutExitBB = CurBB;
  invalidateCaches();
  return true;
}

//===----------------------------------------------------------------------===//
// Adapter for multi-block RegionMelder
//===----------------------------------------------------------------------===//

AlignedSeq<Value *> DDGB2BMelder::toAlignedSeq(const B2BPlan &Plan) const {
  AlignedSeq<Value *> Seq;
  // Leading BasicBlock header pair expected by RegionMelder::cloneInstructions
  Seq.push_back(AlignedPair<Value *>(Plan.LeftBB, Plan.RightBB));

  // Emit PHINodes so RegionMelder::fixOperends & runPostMergeCleanup properly
  // update and RAUW them before erasing the original basic blocks.
  for (PHINode &PN : Plan.LeftBB->phis())
    Seq.push_back(AlignedPair<Value *>(&PN, nullptr));
  for (PHINode &PN : Plan.RightBB->phis())
    Seq.push_back(AlignedPair<Value *>(nullptr, &PN));

  for (const auto &Seg : Plan.Segments) {
    if (!Seg.IsBranch) {
      for (const auto &St : Seg.SharedSteps) {
        if (St.StepKind == B2BStep::MERGE)
          Seq.push_back(AlignedPair<Value *>(St.LeftI, St.RightI));
        else if (St.StepKind == B2BStep::SPECULATE_L)
          Seq.push_back(AlignedPair<Value *>(St.LeftI, nullptr));
        else
          Seq.push_back(AlignedPair<Value *>(nullptr, St.RightI));
      }
    } else {
      for (Instruction *U : Seg.BranchLeftInsts)
        Seq.push_back(AlignedPair<Value *>(U, nullptr));
      for (Instruction *V : Seg.BranchRightInsts)
        Seq.push_back(AlignedPair<Value *>(nullptr, V));
    }
  }

  // Trailing terminator pair expected by RegionMelder
  Seq.push_back(AlignedPair<Value *>(Plan.LeftBB->getTerminator(),
                                     Plan.RightBB->getTerminator()));
  return Seq;
}

//===----------------------------------------------------------------------===//
// Bottom-Up Divergent Pure-Diamond / Ladder Branchless Flattener
//===----------------------------------------------------------------------===//

namespace {

struct PureCSEKey {
  unsigned Opcode = 0;
  Type *Ty = nullptr;
  unsigned SubclassExtra = 0;
  SmallVector<Value *, 6> Ops;

  bool operator<(const PureCSEKey &Other) const {
    if (Opcode != Other.Opcode)
      return Opcode < Other.Opcode;
    if (Ty != Other.Ty)
      return Ty < Other.Ty;
    if (SubclassExtra != Other.SubclassExtra)
      return SubclassExtra < Other.SubclassExtra;
    return Ops < Other.Ops;
  }
};

static bool buildPureCSEKey(Instruction *I, PureCSEKey &Key) {
  if (I->mayHaveSideEffects() || I->mayReadFromMemory() || I->isTerminator() ||
      isa<PHINode>(I) || isa<AllocaInst>(I) || isa<CallBase>(I))
    return false;

  if (!isa<BinaryOperator>(I) && !isa<GetElementPtrInst>(I) &&
      !isa<CastInst>(I) && !isa<CmpInst>(I) && !isa<SelectInst>(I))
    return false;

  Key.Opcode = I->getOpcode();
  Key.Ty = I->getType();
  Key.SubclassExtra = 0;
  Key.Ops.clear();

  if (auto *CI = dyn_cast<CmpInst>(I)) {
    Key.SubclassExtra = static_cast<unsigned>(CI->getPredicate());
  }

  for (Value *Op : I->operands())
    Key.Ops.push_back(Op);

  if (I->isCommutative() && Key.Ops.size() == 2 && Key.Ops[1] < Key.Ops[0])
    std::swap(Key.Ops[0], Key.Ops[1]);

  return true;
}

static void runLocalPureCSE(BasicBlock *BB) {
  std::map<PureCSEKey, Instruction *> Seen;
  SmallVector<Instruction *, 16> ToErase;

  for (Instruction &I : *BB) {
    if (auto *SI = dyn_cast<SelectInst>(&I)) {
      if (SI->getTrueValue() == SI->getFalseValue()) {
        SI->replaceAllUsesWith(SI->getTrueValue());
        ToErase.push_back(SI);
        continue;
      }
    }
    PureCSEKey Key;
    if (!buildPureCSEKey(&I, Key))
      continue;
    auto It = Seen.find(Key);
    if (It != Seen.end()) {
      Instruction *Existing = It->second;
      Existing->andIRFlags(&I);
      if (auto *GEP1 = dyn_cast<GetElementPtrInst>(Existing)) {
        if (auto *GEP2 = dyn_cast<GetElementPtrInst>(&I))
          GEP1->setIsInBounds(GEP1->isInBounds() && GEP2->isInBounds());
      }
      combineMetadataForCSE(Existing, &I, /*DoesKMove=*/false);
      if (Existing->getMetadata(LLVMContext::MD_invariant_group) !=
          I.getMetadata(LLVMContext::MD_invariant_group))
        Existing->setMetadata(LLVMContext::MD_invariant_group, nullptr);
      I.replaceAllUsesWith(Existing);
      ToErase.push_back(&I);
    } else {
      Seen.emplace(std::move(Key), &I);
    }
  }

  for (Instruction *Dead : ToErase)
    Dead->eraseFromParent();
}

static bool isPureFlattenableSideBB(BasicBlock *SideBB, BasicBlock *ExpectedPred,
                                    BasicBlock *JoinBB, unsigned &OutInsts,
                                    double &OutCost) {
  OutInsts = 0;
  OutCost = 0.0;

  if (!SideBB || SideBB->getSinglePredecessor() != ExpectedPred)
    return false;
  if (isa<PHINode>(SideBB->front()))
    return false;

  auto *Term = dyn_cast<BranchInst>(SideBB->getTerminator());
  if (!Term || !Term->isUnconditional() || Term->getSuccessor(0) != JoinBB)
    return false;

  for (Instruction &I : *SideBB) {
    if (I.isTerminator())
      break;
    if (I.mayHaveSideEffects() || I.mayReadFromMemory() || isa<CallBase>(&I) ||
        isa<AllocaInst>(&I))
      return false;
    // Never speculate expensive GPU div/rem instructions.
    switch (I.getOpcode()) {
    case Instruction::UDiv:
    case Instruction::SDiv:
    case Instruction::URem:
    case Instruction::SRem:
    case Instruction::FDiv:
    case Instruction::FRem:
      return false;
    default:
      break;
    }
    if (!isSafeToSpeculativelyExecute(&I))
      return false;

    // Ensure every external use is strictly a PHINode in JoinBB.
    for (User *U : I.users()) {
      auto *UI = dyn_cast<Instruction>(U);
      if (!UI)
        return false;
      if (UI->getParent() != SideBB) {
        if (UI->getParent() != JoinBB || !isa<PHINode>(UI))
          return false;
      }
    }

    ++OutInsts;
    if (isa<GetElementPtrInst>(&I) || isa<CastInst>(&I))
      OutCost += 0.25;
    else if (isa<SelectInst>(&I))
      OutCost += 0.5;
    else if (I.getType()->isFloatingPointTy())
      OutCost += 1.0;
    else
      OutCost += 0.5;
  }

  return true;
}

static void hoistPureSideBBInto(BasicBlock *SideBB, BasicBlock *HeaderBB,
                                Instruction *InsertBefore) {
  SmallVector<Instruction *, 16> Insts;
  for (Instruction &I : *SideBB) {
    if (!I.isTerminator())
      Insts.push_back(&I);
  }
  for (Instruction *I : Insts) {
    DDGB2BMelder::sanitizeSpeculatedInst(I);
    I->moveBefore(InsertBefore);
  }
}

} // namespace

bool DDGB2BMelder::flattenDivergentPureDiamonds(Function &F, DominatorTree &DT,
                                                PostDominatorTree &PDT,
                                                LoopInfo &LI,
                                                const TargetTransformInfo &TTI,
                                                bool ForceMerging) {
  if (!EnablePureDiamondFlatten)
    return false;

  const DataLayout &DL = F.getParent()->getDataLayout();
  bool AnyChanged = false;
  SmallPtrSet<BasicBlock *, 16> FlattenedLadderBBs;

  // Iterate bottom-up until fixed point so nested if/else-if/else boundary
  // ladders collapse cleanly into branchless selects.
  bool RoundChanged = false;
  do {
    RoundChanged = false;

    std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
    if (TTI.hasBranchDivergence())
      GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

    // Collect post-order snapshot of BBs so inner branches flatten before outer.
    SmallVector<BasicBlock *, 32> PostOrderBBs;
    for (BasicBlock *BB : post_order(&F))
      PostOrderBBs.push_back(BB);

    SmallPtrSet<BasicBlock *, 16> ErasedBBs;
    int RoundHotPeak = -1;

    for (BasicBlock *H : PostOrderBBs) {
      if (ErasedBBs.count(H))
        continue;

      auto *BI = dyn_cast<BranchInst>(H->getTerminator());
      if (!BI || !BI->isConditional())
        continue;

      if (!ForceMerging && SkipUniformBranchInDDG && GPUDA &&
          !GPUDA->isDivergent(*BI))
        continue;

      BasicBlock *TBB = BI->getSuccessor(0);
      BasicBlock *FBB = BI->getSuccessor(1);
      if (TBB == FBB || TBB == H || FBB == H)
        continue;

      enum class ShapeKind { None, Diamond, TriangleT, TriangleF };
      ShapeKind Shape = ShapeKind::None;
      BasicBlock *JoinBB = nullptr;
      unsigned InstsT = 0, InstsF = 0;
      double CostT = 0.0, CostF = 0.0;

      // Check Diamond: H -> {TBB, FBB} -> JoinBB
      auto *TTerm = dyn_cast<BranchInst>(TBB->getTerminator());
      auto *FTerm = dyn_cast<BranchInst>(FBB->getTerminator());
      if (TTerm && TTerm->isUnconditional() && FTerm &&
          FTerm->isUnconditional() &&
          TTerm->getSuccessor(0) == FTerm->getSuccessor(0)) {
        BasicBlock *CandJoin = TTerm->getSuccessor(0);
        if (CandJoin != H && CandJoin != TBB && CandJoin != FBB &&
            isPureFlattenableSideBB(TBB, H, CandJoin, InstsT, CostT) &&
            isPureFlattenableSideBB(FBB, H, CandJoin, InstsF, CostF)) {
          Shape = ShapeKind::Diamond;
          JoinBB = CandJoin;
        }
      }

      // Check Triangle-T: H -> TBB -> JoinBB (= FBB)
      if (Shape == ShapeKind::None && TTerm && TTerm->isUnconditional() &&
          TTerm->getSuccessor(0) == FBB &&
          isPureFlattenableSideBB(TBB, H, FBB, InstsT, CostT)) {
        Shape = ShapeKind::TriangleT;
        JoinBB = FBB;
      }

      // Check Triangle-F: H -> FBB -> JoinBB (= TBB)
      if (Shape == ShapeKind::None && FTerm && FTerm->isUnconditional() &&
          FTerm->getSuccessor(0) == TBB &&
          isPureFlattenableSideBB(FBB, H, TBB, InstsF, CostF)) {
        Shape = ShapeKind::TriangleF;
        JoinBB = TBB;
      }

      if (Shape == ShapeKind::None || !JoinBB)
        continue;

      // Avoid folding across loop headers where H is outside and JoinBB is header.
      if (LI.isLoopHeader(JoinBB) &&
          LI.getLoopFor(H) != LI.getLoopFor(JoinBB))
        continue;

      // Evaluate PHI select count and type legality in JoinBB.
      BasicBlock *TEdge = (Shape == ShapeKind::TriangleF) ? H : TBB;
      BasicBlock *FEdge = (Shape == ShapeKind::TriangleT) ? H : FBB;

      unsigned NumSelects = 0;
      double SelectCost = 0.0;
      bool IllegalPHI = false;
      for (PHINode &PN : JoinBB->phis()) {
        int IdxT = PN.getBasicBlockIndex(TEdge);
        int IdxF = PN.getBasicBlockIndex(FEdge);
        if (IdxT < 0 || IdxF < 0) {
          IllegalPHI = true;
          break;
        }
        Value *VT = PN.getIncomingValue(IdxT);
        Value *VF = PN.getIncomingValue(IdxF);
        if (VT != VF) {
          if (PN.getType()->isAggregateType()) {
            IllegalPHI = true;
            break;
          }
          int Slots = getVGPRSlots(PN.getType(), DL);
          if (Slots > 2) {
            IllegalPHI = true;
            break;
          }
          ++NumSelects;
          SelectCost += CostSelectUnit * std::max(1, Slots);
        }
      }
      if (IllegalPHI || NumSelects > PureFlatMaxSelects)
        continue;

      // Enforce total block size bound so VGPR pressure stays in high Occupancy.
      unsigned HNonTerm = H->size() > 0 ? (H->size() - 1) : 0;
      unsigned TotalAfter = HNonTerm + InstsT + InstsF + NumSelects;
      if (TotalAfter > PureFlatMaxBlockInsts)
        continue;

      // Compute AMDGPU branch-elimination NetGain:
      // In a divergent diamond, both arms already serialize on the wavefront,
      // so flattening adds at most the smaller arm (or 0 for an already-live
      // ladder spine) plus select cost, while saving EXEC mask save/xor/or.
      double SpecExtraCost = 0.0;
      if (Shape == ShapeKind::Diamond) {
        SpecExtraCost = std::min(CostT, CostF);
      } else if (Shape == ShapeKind::TriangleT) {
        bool IsLadderSpine = FlattenedLadderBBs.count(TBB) != 0;
        SpecExtraCost = IsLadderSpine ? 0.0 : CostT;
      } else {
        bool IsLadderSpine = FlattenedLadderBBs.count(FBB) != 0;
        SpecExtraCost = IsLadderSpine ? 0.0 : CostF;
      }

      double NetGain = PureFlatBranchBenefit - SelectCost - SpecExtraCost;
      if (NetGain <= 0.0)
        continue;

      // Protect hot-loop occupancy from cold prologue/epilogue VGPR inflation.
      int FlatExtraVGPR = static_cast<int>(NumSelects + std::min(InstsT, InstsF));
      if (shouldProtectColdPathOccupancy(H, FlatExtraVGPR, 0, &DT, &LI,
                                         GPUDA.get(), &RoundHotPeak)) {
        INFO << "DDG-B2B skipping cold-path pure-diamond flatten at BB ";
        H->printAsOperand(errs(), false);
        errs() << " to protect hot-loop occupancy\n";
        continue;
      }

      INFO << "DDG-B2B pure-diamond flatten at BB ";
      H->printAsOperand(errs(), false);
      errs() << " -> Join ";
      JoinBB->printAsOperand(errs(), false);
      errs() << " (selects=" << NumSelects
             << ", NetGain=" << format("%.2f", NetGain) << ")\n";

      Value *Cond = BI->getCondition();

      // 1. Hoist pure instructions from side block(s) into H before BI.
      if (Shape == ShapeKind::Diamond || Shape == ShapeKind::TriangleT)
        hoistPureSideBBInto(TBB, H, BI);
      if (Shape == ShapeKind::Diamond || Shape == ShapeKind::TriangleF)
        hoistPureSideBBInto(FBB, H, BI);

      // 2. Deduplicate identical GEPs/adds across the merged arms right away
      //    so PHIs whose arms become identical avoid emitting redundant selects.
      runLocalPureCSE(H);

      // 3. Rewrite JoinBB's PHINodes using canonical clean selects.
      IRBuilder<> FlatBuilder(BI);
      CleanSelectCache FlatSelectCache;
      for (PHINode &PN : JoinBB->phis()) {
        Value *VT = PN.getIncomingValueForBlock(TEdge);
        Value *VF = PN.getIncomingValueForBlock(FEdge);
        Value *MergedVal = createCleanSelect(Cond, VT, VF, FlatBuilder,
                                             "ddg.flat.sel", &FlatSelectCache);
        if (Shape == ShapeKind::Diamond) {
          PN.removeIncomingValue(TBB, /*DeletePHIIfEmpty=*/false);
          PN.removeIncomingValue(FBB, /*DeletePHIIfEmpty=*/false);
          PN.addIncoming(MergedVal, H);
        } else if (Shape == ShapeKind::TriangleT) {
          PN.removeIncomingValue(TBB, /*DeletePHIIfEmpty=*/false);
          PN.setIncomingValueForBlock(H, MergedVal);
        } else {
          PN.removeIncomingValue(FBB, /*DeletePHIIfEmpty=*/false);
          PN.setIncomingValueForBlock(H, MergedVal);
        }
      }

      // 4. Replace conditional branch with unconditional jump to JoinBB.
      BranchInst::Create(JoinBB, H);
      BI->eraseFromParent();

      if (Shape == ShapeKind::Diamond || Shape == ShapeKind::TriangleT) {
        TBB->eraseFromParent();
        ErasedBBs.insert(TBB);
      }
      if (Shape == ShapeKind::Diamond || ShapeKind::TriangleF == Shape) {
        FBB->eraseFromParent();
        ErasedBBs.insert(FBB);
      }

      if (auto *CondBO = dyn_cast_or_null<BinaryOperator>(Cond)) {
        Value *Tmp = CondBO;
        if (stripNotCondition(Tmp) && CondBO->use_empty())
          CondBO->eraseFromParent();
      }

      FlattenedLadderBBs.insert(H);
      RoundChanged = true;
      AnyChanged = true;
    }

    if (RoundChanged) {
      DT.recalculate(F);
      PDT.recalculate(F);
      LI.releaseMemory();
      LI.analyze(DT);
    }
  } while (RoundChanged);

  if (AnyChanged) {
    assert(!verifyFunction(F, &errs()) &&
           "flattenDivergentPureDiamonds generated invalid LLVM IR!");
  }
  return AnyChanged;
}
