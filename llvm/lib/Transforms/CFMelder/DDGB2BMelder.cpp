#include "DDGB2BMelder.h"
#include "DARMCostModel.h"
#include "FullILPSolver.h"
#include "LagrangianFlowMatcher.h"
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
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <unistd.h>
#include <vector>

using namespace llvm;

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

static cl::opt<bool> AuditDDGScheduler(
    "darm-audit-ddg", cl::init(false), cl::Hidden,
    cl::desc("Emit structured audit counters for DDG matching & branch coalescing"));

static cl::opt<bool> AuditLagrangianCert(
    "darm-lag-audit", cl::init(false), cl::Hidden,
    cl::desc("Emit LAG_CERT primal/dual optimality gap certificates per block"));

static cl::opt<std::string> ILPPlanDir(
    "darm-ilp-plan", cl::init(""), cl::Hidden,
    cl::desc("Directory of precomputed full ILP plan JSONs (<hash16>.json); "
             "emit directly by ILP (u,v,o,g,h) without Stage-2 heuristic scheduling"));

static cl::opt<bool> UseBuiltinILP(
    "darm-use-builtin-ilp", cl::init(true), cl::Hidden,
    cl::desc("Use built-in HiGHS C++ 2-way ILP solver on the main path "
             "(auto-falls back to LagFlow if HiGHS unavailable or limit hit)"));

static cl::opt<bool> AuditILPSolve(
    "darm-ilp-audit", cl::init(false), cl::Hidden,
    cl::desc("Emit per-block ILP_SOLVE certificate/gap/time/fallback logs"));

static cl::opt<int64_t> ILPMaxLpIters(
    "darm-ilp-max-lp-iters", cl::init(120000), cl::Hidden,
    cl::desc("Primary deterministic per-block base LP simplex-iteration budget "
             "(scaled inversely with NL+NR above 100; 0 = unlimited)"));

static cl::opt<int64_t> ILPFnMaxLpIters(
    "darm-ilp-fn-max-lp-iters", cl::init(400000), cl::Hidden,
    cl::desc("Deterministic per-function cumulative LP simplex-iteration "
             "budget across all ILP blocks (0 = unlimited; excess falls back "
             "to LagFlow)"));

static cl::opt<int64_t> ILPMaxNodes(
    "darm-ilp-max-nodes", cl::init(2000), cl::Hidden,
    cl::desc("Secondary deterministic MIP node limit for built-in HiGHS solver"));

static cl::opt<double> ILPTimeLimit(
    "darm-ilp-time-limit", cl::init(60.0), cl::Hidden,
    cl::desc("Per-block wall-clock safety-net time limit (seconds) for built-in "
             "HiGHS solver (logged whenever triggered)"));

static cl::opt<unsigned> ILPMaxCands(
    "darm-ilp-max-cands", cl::init(25000), cl::Hidden,
    cl::desc("Max compatible pair count |P| for ILP (larger blocks fall back to LagFlow)"));

static cl::opt<std::string> DumpStage1JSONDir(
    "darm-dump-stage1-json-dir", cl::init(""), cl::Hidden,
    cl::desc("Dump frozen Stage-1 JSON instances into this directory for offline cross-validation"));

} // namespace llvm

static std::map<std::string, int64_t> &getFnILPBudgetMap() {
  static std::map<std::string, int64_t> Map;
  return Map;
}

void DDGB2BMelder::resetFunctionILPBudget(StringRef FnName) {
  getFnILPBudgetMap()[FnName.str()] = 0;
}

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
     << " (threshold=" << format("%.2f", getDARMCostModel().MinNetGainThreshold) << ")\n";
}

bool B2BPlan::isProfitable() const {
  const DARMCostModel &CM = getDARMCostModel();
  unsigned TotalSplits = Cost.NumBranch1Way + Cost.NumBranch2Way;
  if (Cost.NumMerged == 0 && TotalSplits > 0)
    return false;
  if (TotalSplits > CM.MaxBranchSplitsPerBlock)
    return false;
  return CM.isProfitableGain(Cost.getNetGain());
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
    BasicBlock *, int, int, const DominatorTree *, const LoopInfo *,
    const GPUDivergenceAnalysis *, int *) {
  // Removed in U1b after 8-gate ablation (0/33 IR diffs on removal).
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
    return getDARMCostModel().CoalesceBonusWeight;

  return 0.0;
}

double DDGB2BMelder::getCostSelectUnit() { return getDARMCostModel().CostSelectUnit; }
double DDGB2BMelder::getCostSplit1Way() { return getDARMCostModel().CostSplit1Way; }
double DDGB2BMelder::getCostSplit2Way() { return getDARMCostModel().CostSplit2Way; }
double DDGB2BMelder::getCostSpecFactor() { return 0.0; }
double DDGB2BMelder::getMinNetGainThreshold() { return getDARMCostModel().MinNetGainThreshold; }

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
  // U1b ablation deleted MaxSpecPureCost (removing it saved -63 ISA and -1 VGPR
  // on hydro_cal with zero regressions across all 33 configs).
  return true;
}

bool DDGB2BMelder::shouldSpeculateUnmatched(Instruction *I) const {
  return canSafelySpeculate(I);
}

//===----------------------------------------------------------------------===//
// Plan Construction: DDG + Seed-and-Grow + Dual Ready-Queue Co-Scheduling
//===----------------------------------------------------------------------===//

double DDGB2BMelder::estimateBlockPairBenefitUpperBound(
    BasicBlock *LeftBB, BasicBlock *RightBB) const {
  if (!LeftBB || !RightBB)
    return 0.0;
  const DARMCostModel &CM = getDARMCostModel();
  DenseMap<unsigned, SmallVector<double, 8>> BuckL, BuckR;
  for (Instruction &I : *LeftBB) {
    if (isa<PHINode>(&I) || I.isTerminator() || isa<DbgInfoIntrinsic>(&I) ||
        I.isLifetimeStartOrEnd())
      continue;
    BuckL[I.getOpcode()].push_back(getInstructionBenefit(&I));
  }
  for (Instruction &I : *RightBB) {
    if (isa<PHINode>(&I) || I.isTerminator() || isa<DbgInfoIntrinsic>(&I) ||
        I.isLifetimeStartOrEnd())
      continue;
    BuckR[I.getOpcode()].push_back(getInstructionBenefit(&I));
  }
  double UB = 0.0;
  for (auto &KV : BuckL) {
    auto ItR = BuckR.find(KV.first);
    if (ItR == BuckR.end())
      continue;
    auto &VL = KV.second;
    auto &VR = ItR->second;
    std::sort(VL.begin(), VL.end(), std::greater<double>());
    std::sort(VR.begin(), VR.end(), std::greater<double>());
    size_t K = std::min(VL.size(), VR.size());
    for (size_t I = 0; I < K; ++I)
      UB += std::min(VL[I], VR[I]);
    if (KV.first == Instruction::Load || KV.first == Instruction::Store)
      UB += static_cast<double>(K) * CM.CoalesceBonusWeight;
  }
  return UB;
}

double DDGB2BMelder::estimateBlockPairNetGainUpperBound(
    BasicBlock *LeftBB, BasicBlock *RightBB, const DARMPairCounts &PairC,
    bool IsCanonicalDiamond, BasicBlock *MergeBB, double OuterBrCredit) const {
  if (!LeftBB || !RightBB)
    return 0.0;
  if (PairC.HasProfile && PairC.NMerged <= 1e-12)
    return 0.0;

  const DARMCostModel &CM = getDARMCostModel();
  // Exact O(|L|+|R|) compatibility bucket key: every pair passing
  // canMatchInstructions(L, R) is guaranteed to share (Op, Ty, SubKey).
  struct CompatBucketKey {
    unsigned Op;
    const Type *Ty;
    uintptr_t SubKey;
    bool operator<(const CompatBucketKey &O) const {
      if (Op != O.Op)
        return Op < O.Op;
      if (Ty != O.Ty)
        return Ty < O.Ty;
      return SubKey < O.SubKey;
    }
  };
  auto getCompatKey = [](const Instruction &I) -> CompatBucketKey {
    unsigned Op = I.getOpcode();
    const Type *Ty = I.getType();
    uintptr_t Sub = 0;
    if (auto *LI = dyn_cast<LoadInst>(&I)) {
      Sub = LI->getPointerAddressSpace();
    } else if (auto *SI = dyn_cast<StoreInst>(&I)) {
      Ty = SI->getValueOperand()->getType();
      Sub = SI->getPointerAddressSpace();
    } else if (auto *CI = dyn_cast<CmpInst>(&I)) {
      Sub = static_cast<uintptr_t>(CI->getPredicate());
    } else if (auto *CB = dyn_cast<CallBase>(&I)) {
      Sub = reinterpret_cast<uintptr_t>(CB->getCalledOperand());
    } else if (auto *Cast = dyn_cast<CastInst>(&I)) {
      Sub = reinterpret_cast<uintptr_t>(Cast->getSrcTy());
    }
    return {Op, Ty, Sub};
  };

  std::map<CompatBucketKey, SmallVector<double, 8>> AllL, AllR, SpecL, SpecR;
  std::map<CompatBucketKey, SmallVector<double, 8>> NonSinkSpecL, NonSinkSpecR;
  std::map<CompatBucketKey, unsigned> NonSpecCntL, NonSpecCntR;
  // Exact underlying-object buckets for Load/Store coalescing bonus UB.
  using CoalKey = std::tuple<unsigned, unsigned, const Value *>;
  std::map<CoalKey, unsigned> CoalL, CoalR;

  // Compute GuardableSet in O(|BB|) via forward + backward scan:
  // An unmatched speculable op can ONLY avoid SpecCost if it is either:
  //   (a) a forward DDG descendant of a !canSafelySpeculate op (can sit inside
  //       that op's BRANCH segment), OR
  //   (b) exclusively used inside BB by GuardableSet ops (can be sunk into a
  //       BRANCH segment by sinkExclusiveSpecs).
  // Any speculable op outside GuardableSet (e.g., independent of all NonSpec
  // ops and feeding external uses/terminators) must stay in SHARED if unmatched.
  auto computeSinkable = [&](BasicBlock *BB) {
    SmallPtrSet<const Instruction *, 32> Guardable;
    // Forward pass: NonSpec ops and all their SSA descendants in BB.
    for (const Instruction &I : *BB) {
      if (isa<PHINode>(&I) || I.isTerminator() || isa<DbgInfoIntrinsic>(&I) ||
          I.isLifetimeStartOrEnd())
        continue;
      if (!canSafelySpeculate(&I)) {
        Guardable.insert(&I);
        continue;
      }
      for (const Use &U : I.operands()) {
        if (const auto *OpI = dyn_cast<Instruction>(U.get())) {
          if (OpI->getParent() == BB && Guardable.count(OpI)) {
            Guardable.insert(&I);
            break;
          }
        }
      }
    }
    // Backward pass: speculable ops whose EVERY user stays inside BB and is in
    // Guardable (sinkable into BRANCH via sinkExclusiveSpecs).
    for (auto It = BB->rbegin(), End = BB->rend(); It != End; ++It) {
      const Instruction &I = *It;
      if (isa<PHINode>(&I) || I.isTerminator() || isa<DbgInfoIntrinsic>(&I) ||
          I.isLifetimeStartOrEnd() || Guardable.count(&I))
        continue;
      if (I.use_empty())
        continue;
      bool AllUsersGuardable = true;
      for (const User *Usr : I.users()) {
        const auto *UI = dyn_cast<Instruction>(Usr);
        if (!UI || UI->getParent() != BB || !Guardable.count(UI)) {
          AllUsersGuardable = false;
          break;
        }
      }
      if (AllUsersGuardable)
        Guardable.insert(&I);
    }
    return Guardable;
  };
  SmallPtrSet<const Instruction *, 32> SinkableL = computeSinkable(LeftBB);
  SmallPtrSet<const Instruction *, 32> SinkableR = computeSinkable(RightBB);

  auto recordInst =
      [&](Instruction &I,
          const SmallPtrSetImpl<const Instruction *> &Sinkable,
          std::map<CompatBucketKey, SmallVector<double, 8>> &All,
          std::map<CompatBucketKey, SmallVector<double, 8>> &Spec,
          std::map<CompatBucketKey, SmallVector<double, 8>> &NonSinkSpec,
          std::map<CompatBucketKey, unsigned> &NonSpecCnt,
          std::map<CoalKey, unsigned> &Coal) {
        if (isa<PHINode>(&I) || I.isTerminator() ||
            isa<DbgInfoIntrinsic>(&I) || I.isLifetimeStartOrEnd())
          return;
        CompatBucketKey K = getCompatKey(I);
        double W = getInstructionBenefit(&I);
        All[K].push_back(W);
        if (canSafelySpeculate(&I)) {
          Spec[K].push_back(W);
          if (!Sinkable.count(&I))
            NonSinkSpec[K].push_back(W);
        } else {
          NonSpecCnt[K]++;
        }
        if (auto *LI = dyn_cast<LoadInst>(&I)) {
          unsigned AS = LI->getPointerAddressSpace();
          if (AS == 0 || AS == 1 || AS == 3) {
            if (const Value *Obj =
                    getUnderlyingObject(LI->getPointerOperand()))
              Coal[{Instruction::Load, AS, Obj}]++;
          }
        } else if (auto *SI = dyn_cast<StoreInst>(&I)) {
          unsigned AS = SI->getPointerAddressSpace();
          if (AS == 0 || AS == 1 || AS == 3) {
            if (const Value *Obj =
                    getUnderlyingObject(SI->getPointerOperand()))
              Coal[{Instruction::Store, AS, Obj}]++;
          }
        }
      };

  for (Instruction &I : *LeftBB)
    recordInst(I, SinkableL, AllL, SpecL, NonSinkSpecL, NonSpecCntL, CoalL);
  for (Instruction &I : *RightBB)
    recordInst(I, SinkableR, AllR, SpecR, NonSinkSpecR, NonSpecCntR, CoalR);

  // 1) Admissible upper bound on DivBenefit / NBoth: compatibility-bucketed
  //    greedy sum of min(w_u, w_v) plus exact underlying-object coalescing UB.
  double MaxDivBen = 0.0;
  for (auto &KV : AllL) {
    auto ItR = AllR.find(KV.first);
    if (ItR == AllR.end())
      continue;
    auto VL = KV.second;
    auto VR = ItR->second;
    std::sort(VL.begin(), VL.end(), std::greater<double>());
    std::sort(VR.begin(), VR.end(), std::greater<double>());
    size_t K = std::min(VL.size(), VR.size());
    for (size_t I = 0; I < K; ++I)
      MaxDivBen += std::min(VL[I], VR[I]);
  }
  for (const auto &KV : CoalL) {
    auto ItR = CoalR.find(KV.first);
    if (ItR != CoalR.end())
      MaxDivBen += static_cast<double>(std::min(KV.second, ItR->second)) *
                   CM.CoalesceBonusWeight;
  }

  // 2) Provable lower bound on GuardSegmentCost + SpecCost over all feasible
  //    guard configurations {none, L-only, R-only, both L&R}:
  //    - NonSinkSpec ops exceeding |AllOther[key]| MUST stay speculated even
  //      if that side has a BRANCH segment (MandatorySpecWL/WR).
  //    - Sinkable Spec ops exceeding |AllOther[key]| MUST stay speculated if
  //      that side has NO BRANCH segment (ExcessSpecWL/WR >= MandatorySpecWL/WR).
  bool MustGuardL = false, MustGuardR = false;
  double ExcessSpecWL = 0.0, ExcessSpecWR = 0.0;
  double MandatorySpecWL = 0.0, MandatorySpecWR = 0.0;
  for (const auto &KV : AllL) {
    const CompatBucketKey &Key = KV.first;
    auto ItR = AllR.find(Key);
    size_t TotalR = (ItR != AllR.end()) ? ItR->second.size() : 0;
    auto ItNS = NonSpecCntL.find(Key);
    if (ItNS != NonSpecCntL.end() && ItNS->second > TotalR)
      MustGuardL = true;
    auto ItSL = SpecL.find(Key);
    if (ItSL != SpecL.end() && ItSL->second.size() > TotalR) {
      auto SV = ItSL->second;
      std::sort(SV.begin(), SV.end());
      size_t Unm = SV.size() - TotalR;
      for (size_t I = 0; I < Unm; ++I)
        ExcessSpecWL += SV[I];
    }
    auto ItNSL = NonSinkSpecL.find(Key);
    if (ItNSL != NonSinkSpecL.end() && ItNSL->second.size() > TotalR) {
      auto SV = ItNSL->second;
      std::sort(SV.begin(), SV.end());
      size_t Unm = SV.size() - TotalR;
      for (size_t I = 0; I < Unm; ++I)
        MandatorySpecWL += SV[I];
    }
  }
  for (const auto &KV : AllR) {
    const CompatBucketKey &Key = KV.first;
    auto ItL = AllL.find(Key);
    size_t TotalL = (ItL != AllL.end()) ? ItL->second.size() : 0;
    auto ItNS = NonSpecCntR.find(Key);
    if (ItNS != NonSpecCntR.end() && ItNS->second > TotalL)
      MustGuardR = true;
    auto ItSR = SpecR.find(Key);
    if (ItSR != SpecR.end() && ItSR->second.size() > TotalL) {
      auto SV = ItSR->second;
      std::sort(SV.begin(), SV.end());
      size_t Unm = SV.size() - TotalL;
      for (size_t I = 0; I < Unm; ++I)
        ExcessSpecWR += SV[I];
    }
    auto ItNSR = NonSinkSpecR.find(Key);
    if (ItNSR != NonSinkSpecR.end() && ItNSR->second.size() > TotalL) {
      auto SV = ItNSR->second;
      std::sort(SV.begin(), SV.end());
      size_t Unm = SV.size() - TotalL;
      for (size_t I = 0; I < Unm; ++I)
        MandatorySpecWR += SV[I];
    }
  }

  const double NM = PairC.NMerged;
  const double SL = std::max(0.0, NM - PairC.NL);
  const double SR = std::max(0.0, NM - PairC.NR);
  const double K1 = NM * CM.CostSplit1Way;
  const double K2 = NM * std::min(CM.CostSplit2Way, 2.0 * CM.CostSplit1Way);
  // Case LR (both sides guarded) still pays MandatorySpecWL/WR!
  double MinGuardSpec = K2 + SL * MandatorySpecWL + SR * MandatorySpecWR;
  if (!MustGuardL && !MustGuardR)
    MinGuardSpec = std::min(MinGuardSpec, SL * ExcessSpecWL + SR * ExcessSpecWR);
  if (!MustGuardR)
    MinGuardSpec =
        std::min(MinGuardSpec, K1 + SL * MandatorySpecWL + SR * ExcessSpecWR);
  if (!MustGuardL)
    MinGuardSpec =
        std::min(MinGuardSpec, K1 + SL * ExcessSpecWL + SR * MandatorySpecWR);

  // 3) Provable lower bound on mandatory external Exit-PHI selects (identical
  //    to UnmodeledExitSel for canonical diamonds).
  double MinExitSel = 0.0;
  if (IsCanonicalDiamond && MergeBB) {
    const DataLayout &DL = LeftBB->getModule()->getDataLayout();
    const bool IsNVPTX =
        Triple(LeftBB->getModule()->getTargetTriple()).isNVPTX();
    DenseSet<std::pair<const Value *, const Value *>> SeenUnm;
    for (PHINode &PN : MergeBB->phis()) {
      int IdxL = PN.getBasicBlockIndex(LeftBB);
      int IdxR = PN.getBasicBlockIndex(RightBB);
      if (IdxL < 0 || IdxR < 0)
        continue;
      const Value *VL = PN.getIncomingValue(IdxL);
      const Value *VR = PN.getIncomingValue(IdxR);
      if (VL == VR || isa<UndefValue>(VL) || isa<UndefValue>(VR))
        continue;
      auto *IL = dyn_cast<Instruction>(VL);
      auto *IR = dyn_cast<Instruction>(VR);
      bool InL = (IL && IL->getParent() == LeftBB);
      bool InR = (IR && IR->getParent() == RightBB);
      if (!InL && !InR && SeenUnm.insert({VL, VR}).second)
        MinExitSel += NM * CM.getSelectCost(VL, VR, DL, IsNVPTX);
    }
  }

  return PairC.NBoth * MaxDivBen + (IsCanonicalDiamond ? OuterBrCredit : 0.0) -
         MinGuardSpec - MinExitSel;
}

B2BPlan DDGB2BMelder::planBlockPair(BasicBlock *LeftBB, BasicBlock *RightBB,
                                    BasicBlock *DivergentBB,
                                    Value *DivergentCond,
                                    BasicBlock *ExplicitMergeBB,
                                    unsigned NestedDepthL,
                                    unsigned NestedDepthR,
                                    bool AllowUnprofitablePlan) {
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

  const DARMCostModel &CM = getDARMCostModel();
  const DARMPairCounts PairC =
      Profile
          ? Profile->getPairCounts(DivergentBB, LeftBB, RightBB,
                                   Plan.IsCanonicalDiamond && !ExplicitMergeBB,
                                   NestedDepthL, NestedDepthR)
          : DARMPairCounts::fromDefaultProb(
                getDARMDefaultDivProb(),
                std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                         static_cast<double>(NestedDepthL)),
                std::pow(0.5 * (1.0 + getDARMDefaultDivProb()),
                         static_cast<double>(NestedDepthR)));
  const double NMerged = PairC.NMerged;
  const double SafeScale = (NMerged > 1e-12) ? NMerged : 1.0;
  const double MergeMult = (NMerged > 1e-12) ? (PairC.NBoth / SafeScale) : 0.0;
  const double SpecLCount = std::max(0.0, NMerged - PairC.NL);
  const double SpecRCount = std::max(0.0, NMerged - PairC.NR);
  const double SpecLMult = (NMerged > 1e-12) ? (SpecLCount / SafeScale) : 0.0;
  const double SpecRMult = (NMerged > 1e-12) ? (SpecRCount / SafeScale) : 0.0;
  const double OuterBrCredit =
      (Plan.IsCanonicalDiamond && NMerged > 1e-12)
          ? (ExplicitMergeBB
                 ? (PairC.NBoth * CM.CostSplit2Way +
                    std::max(0.0, NMerged - PairC.NBoth) * CM.CostSplit1Way)
                 : PairC.outerBranchCost(CM.CostSplit1Way, CM.CostSplit2Way))
          : 0.0;
  const double OuterBrNorm =
      (Plan.IsCanonicalDiamond && NMerged > 1e-12) ? (OuterBrCredit / SafeScale)
                                                   : 0.0;

  // U2c fast early exits BEFORE building DDGs / Stage1Instance / calling ILP:
  // 1) Zero-execution-count block pairs (n_merged == 0 under profile):
  //    Every cost term is 0, so ILP has nothing to optimize.
  if (PairC.HasProfile && NMerged <= 1e-12) {
    Plan.Cost.IsCanonicalDiamond = false;
    Plan.Cost.NMergedCount = 0.0;
    Plan.Cost.OuterBranchCredit = 0.0;
    if (!Plan.IsCanonicalDiamond || AllowUnprofitablePlan) {
      // Non-canonical caller (e.g. R2R/MultiWay region) may still emit this
      // dead block pair if other blocks in the region are hot; build a valid
      // O(|L|+|R|) 0-merge guarded segment plan with zero ILP calls.
      B2BSegment Seg;
      Seg.IsBranch = true;
      for (Instruction &I : *LeftBB) {
        if (isa<PHINode>(&I) || I.isTerminator() ||
            isa<DbgInfoIntrinsic>(&I) || I.isLifetimeStartOrEnd())
          continue;
        Seg.BranchLeftInsts.push_back(&I);
        Plan.Steps.push_back({B2BStep::BRANCH_L, &I, nullptr, false});
      }
      for (Instruction &I : *RightBB) {
        if (isa<PHINode>(&I) || I.isTerminator() ||
            isa<DbgInfoIntrinsic>(&I) || I.isLifetimeStartOrEnd())
          continue;
        Seg.BranchRightInsts.push_back(&I);
        Plan.Steps.push_back({B2BStep::BRANCH_R, nullptr, &I, false});
      }
      if (!Seg.BranchLeftInsts.empty() && !Seg.BranchRightInsts.empty()) {
        Plan.Cost.NumBranch2Way = 1;
        Plan.Segments.push_back(std::move(Seg));
      } else if (!Seg.BranchLeftInsts.empty() ||
                 !Seg.BranchRightInsts.empty()) {
        Plan.Cost.NumBranch1Way = 1;
        Plan.Segments.push_back(std::move(Seg));
      }
    }
    return Plan;
  }

  // 2) Admissible O(|L|+|R|) upper-bound prune for canonical diamonds:
  //    If the provable upper bound on NetGain cannot be profitable, skip
  //    DDG construction, Stage-1 instance building, and HiGHS/LagFlow ILP.
  if (Plan.IsCanonicalDiamond && !AllowUnprofitablePlan) {
    double PairUB = estimateBlockPairNetGainUpperBound(
        LeftBB, RightBB, PairC, /*IsCanonicalDiamond=*/true, Plan.MergeBB,
        OuterBrCredit);
    if (!CM.isProfitableGain(PairUB + 1e-7)) {
      Plan.Cost.IsCanonicalDiamond = false;
      Plan.Cost.NMergedCount = NMerged;
      Plan.Cost.OuterBranchCredit = 0.0;
      return Plan;
    }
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
    Plan.Cost.IsCanonicalDiamond = Plan.IsCanonicalDiamond;
    Plan.Cost.NMergedCount = NMerged;
    Plan.Cost.OuterBranchCredit = OuterBrCredit;
    const bool IsNVPTX0 =
        Triple(LeftBB->getModule()->getTargetTriple()).isNVPTX();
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
            Plan.Cost.SelectCost += NMerged * CM.getSelectCost(VL, VR, DL, IsNVPTX0);
          }
        }
      }
      Plan.Cost.SplitCostDelta = -OuterBrCredit;
    }
    return Plan;
  }

  // 2. Collect MergeBB PHI incoming pairs (exact MergeBB select savings)
  using PairKey = std::pair<unsigned, unsigned>;

  // Symmetric pair benefit: merging a uniform op with a divergent op cannot
  // save more SIMT divergence than the cheaper (uniform) side's cost, and
  // keeps planBlockPair(L, R) symmetric with planBlockPair(R, L).
  auto getPairBenefit = [&](const Instruction *L, const Instruction *R) -> double {
    return std::min(getInstructionBenefit(L), getInstructionBenefit(R));
  };

  DenseSet<PairKey> MergePhiSeedSet;
  DenseSet<darm_qap::ValPair> FreeExtSelects;
  if (Plan.IsCanonicalDiamond && Plan.MergeBB) {
    for (PHINode &PN : Plan.MergeBB->phis()) {
      int IdxInL = PN.getBasicBlockIndex(LeftBB);
      int IdxInR = PN.getBasicBlockIndex(RightBB);
      if (IdxInL < 0 || IdxInR < 0)
        continue;
      Value *ValL = PN.getIncomingValue(IdxInL);
      Value *ValR = PN.getIncomingValue(IdxInR);
      auto *InstL = dyn_cast<Instruction>(ValL);
      auto *InstR = dyn_cast<Instruction>(ValR);
      bool InL = (InstL && InstL->getParent() == LeftBB);
      bool InR = (InstR && InstR->getParent() == RightBB);
      if (InL && InR && canMatchInstructions(InstL, InstR)) {
        MergePhiSeedSet.insert({DDGL.InstToIdx[InstL], DDGR.InstToIdx[InstR]});
      } else if (!InL && !InR && ValL != ValR && !isa<UndefValue>(ValL) &&
                 !isa<UndefValue>(ValR)) {
        // MergeBB unconditionally emits select(cond, ValL, ValR) for this PHI,
        // so reusing (ValL, ValR) inside the block incurs 0 additional select.
        FreeExtSelects.insert({ValL, ValR});
      }
    }
  }

  // Stage 1: Global B2B Matching — External Exact MILP (offline oracle),
  //          Dual-Flow (Alignment + Directed Dinic s-t Min-Cut), or
  //          Acyclic-QAP (Frank-Wolfe / Exact B&B Oracle).
  struct DirectILPPlan {
    bool Valid = false;
    std::string HashHex;
    std::string Status;
    double ObjFull = 0.0;
    double ExitConst = 0.0;
    double UnmodeledExitSel = 0.0;
    unsigned PlanH = 0;
    SmallVector<std::string, 8> PlanSegKinds;
    DenseMap<PairKey, bool> PairSwap;
    SmallVector<uint8_t, 64> GL, GR;
    SmallVector<unsigned, 64> HL, HR;
  };
  DirectILPPlan DirectPlan;

  const bool IsNVPTXTarget =
      Triple(LeftBB->getModule()->getTargetTriple()).isNVPTX();
  auto getSigma = [&](const Value *A, const Value *B) -> double {
    return CM.getSelectCost(A, B, DL, IsNVPTXTarget);
  };
  darm_qap::Stage1MatchResult QAPRes;
  bool UsedExternalILP = false;

  if (NL > 0 && NR > 0) {
    // Build the single canonical Stage1Instance shared across ILP plan loading,
    // JSON cross-validation dump, and LagFlow.
    unsigned CompatPairCount = 0;
    darm_stage1::Stage1Instance S1Inst = darm_qap::buildStage1Instance(
        LeftBB, RightBB, DDGL, DDGR, MergePhiSeedSet, FreeExtSelects,
        MergeMult, SpecLMult, SpecRMult,
        [&](Instruction *U, Instruction *V) {
          return canMatchInstructions(U, V);
        },
        [&](const Instruction *I) { return isCommutativeBinOp(I); },
        [&](const Instruction *I) { return getInstructionBenefit(I); },
        [&](const Instruction *U, const Instruction *V) {
          return getCoalescingBonus(U, V);
        },
        [&](const Instruction *I) { return canSafelySpeculate(I); }, getSigma,
        &CompatPairCount);
    S1Inst.NMergedScale = NMerged;

    // Account for canonical-diamond exit-PHI external selects (UnmodeledExitSel)
    // directly inside Stage1Instance so Stage-1 ObjFull matches Stage-2 NetGain
    // via DARMCostModel::evaluate() with zero offset (resolves KNOWN_ISSUES #4).
    if (Plan.IsCanonicalDiamond && Plan.MergeBB) {
      DenseSet<std::pair<const Value *, const Value *>> SeenUnm;
      for (PHINode &PN : Plan.MergeBB->phis()) {
        int IdxL = PN.getBasicBlockIndex(LeftBB);
        int IdxR = PN.getBasicBlockIndex(RightBB);
        if (IdxL < 0 || IdxR < 0)
          continue;
        Value *VL = PN.getIncomingValue(IdxL);
        Value *VR = PN.getIncomingValue(IdxR);
        if (VL == VR || isa<UndefValue>(VL) || isa<UndefValue>(VR))
          continue;
        auto *IL = dyn_cast<Instruction>(VL);
        auto *IR = dyn_cast<Instruction>(VR);
        bool InSeed =
            (IL && IR && IL->getParent() == LeftBB &&
             IR->getParent() == RightBB &&
             MergePhiSeedSet.count({DDGL.InstToIdx[IL], DDGR.InstToIdx[IR]}));
        if (!InSeed && SeenUnm.insert({VL, VR}).second)
          S1Inst.UnmodeledExitSel += getSigma(VL, VR);
      }
    }

    if (!S1Inst.Cands.empty() && CompatPairCount <= ILPMaxCands) {
      // Optional offline ILP plan directory (<hash16>.json) for exact replay
      // and cross-validation against the Python oracle.
      if (!ILPPlanDir.empty()) {
        std::string HashHex = darm_stage1::computeStage1StructuralHash(
            S1Inst, Plan.IsCanonicalDiamond, HashFnNameOverride);
        std::string PlanPath = ILPPlanDir.getValue() + "/" + HashHex + ".json";
        if (auto BufOrErr = MemoryBuffer::getFile(PlanPath)) {
          if (auto ValOrErr = json::parse(BufOrErr.get()->getBuffer())) {
            if (auto *Obj = ValOrErr->getAsObject()) {
              auto *PairsArr = Obj->getArray("pairs");
              auto *GLArr = Obj->getArray("g_L");
              auto *GRArr = Obj->getArray("g_R");
              auto *HLArr = Obj->getArray("h_L");
              auto *HRArr = Obj->getArray("h_R");
              if (PairsArr && GLArr && GRArr && HLArr && HRArr &&
                  GLArr->size() == NL && GRArr->size() == NR &&
                  HLArr->size() == NL && HRArr->size() == NR) {
                DirectPlan.Valid = true;
                DirectPlan.HashHex = HashHex;
                if (auto S = Obj->getString("status"))
                  DirectPlan.Status = S->str();
                if (auto V = Obj->getNumber("obj_full"))
                  DirectPlan.ObjFull = *V;
                if (auto HV = Obj->getInteger("H"))
                  DirectPlan.PlanH = static_cast<unsigned>(*HV);
                if (auto *SKArr = Obj->getArray("seg_kinds")) {
                  for (const auto &SK : *SKArr)
                    if (auto S = SK.getAsString())
                      DirectPlan.PlanSegKinds.push_back(S->str());
                }
                for (const auto &PE : *PairsArr) {
                  if (auto *PO = PE.getAsObject()) {
                    auto U = PO->getInteger("u");
                    auto V = PO->getInteger("v");
                    auto O = PO->getInteger("o");
                    if (U && V) {
                      unsigned UU = static_cast<unsigned>(*U);
                      unsigned VV = static_cast<unsigned>(*V);
                      QAPRes.Matching.push_back({UU, VV});
                      DirectPlan.PairSwap[{UU, VV}] = (O && *O == 1);
                    }
                  }
                }
                DirectPlan.GL.reserve(NL);
                for (const auto &E : *GLArr)
                  DirectPlan.GL.push_back(
                      static_cast<uint8_t>(E.getAsInteger().getValueOr(0)));
                DirectPlan.GR.reserve(NR);
                for (const auto &E : *GRArr)
                  DirectPlan.GR.push_back(
                      static_cast<uint8_t>(E.getAsInteger().getValueOr(0)));
                DirectPlan.HL.reserve(NL);
                for (const auto &E : *HLArr)
                  DirectPlan.HL.push_back(
                      static_cast<unsigned>(E.getAsInteger().getValueOr(0)));
                DirectPlan.HR.reserve(NR);
                for (const auto &E : *HRArr)
                  DirectPlan.HR.push_back(
                      static_cast<unsigned>(E.getAsInteger().getValueOr(0)));

                // Compute exact Stage-1 ExitConst & UnmodeledExitSel constants
                // for B3 NetGain reconciliation
                for (const auto &S : S1Inst.Selects)
                  if (S.IsExit)
                    DirectPlan.ExitConst += S.Sigma;
                if (Plan.IsCanonicalDiamond && Plan.MergeBB) {
                  DenseSet<std::pair<const Value *, const Value *>> SeenUnm;
                  for (PHINode &PN : Plan.MergeBB->phis()) {
                    int IdxL = PN.getBasicBlockIndex(LeftBB);
                    int IdxR = PN.getBasicBlockIndex(RightBB);
                    if (IdxL < 0 || IdxR < 0)
                      continue;
                    Value *VL = PN.getIncomingValue(IdxL);
                    Value *VR = PN.getIncomingValue(IdxR);
                    if (VL == VR || isa<UndefValue>(VL) || isa<UndefValue>(VR))
                      continue;
                    auto *IL = dyn_cast<Instruction>(VL);
                    auto *IR = dyn_cast<Instruction>(VR);
                    bool InSeed =
                        (IL && IR && IL->getParent() == LeftBB &&
                         IR->getParent() == RightBB &&
                         MergePhiSeedSet.count(
                             {DDGL.InstToIdx[IL], DDGR.InstToIdx[IR]}));
                    if (!InSeed && SeenUnm.insert({VL, VR}).second)
                      DirectPlan.UnmodeledExitSel += getSigma(VL, VR);
                  }
                }

                QAPRes.QAPObjective = DirectPlan.ObjFull;
                QAPRes.AcyclicComponents = QAPRes.Matching.size();
                UsedExternalILP = true;
              }
            }
          }
        }
      }

      // Optional frozen Stage-1 JSON dump (full IEEE-754 precision via
      // setprecision(17) so offline tools match opt bit-for-bit).
      if (!DirectPlan.Valid && !SilentDryRun && !DumpStage1JSONDir.empty()) {
        static unsigned ILPCallSeq = 0;
        unsigned Seq = ++ILPCallSeq;
        std::string InPath = DumpStage1JSONDir.getValue() + "/blk_" +
                             std::to_string(getpid()) + "_" +
                             std::to_string(Seq) + ".json";
        std::ofstream JF(InPath);
        JF << std::setprecision(17);
        JF << "{\"fn\":\"" << S1Inst.Fn << "\",\"L\":\"" << S1Inst.L
           << "\",\"R\":\"" << S1Inst.R << "\",\"NL\":" << S1Inst.NL
           << ",\"NR\":" << S1Inst.NR << ",\"isCanonicalDiamond\":"
           << (Plan.IsCanonicalDiamond ? "true" : "false")
           << ",\"costSplit1Way\":" << CM.CostSplit1Way
           << ",\"costSplit2Way\":" << CM.CostSplit2Way
           << ",\"maxBranchSplits\":" << CM.MaxBranchSplitsPerBlock
           << ",\"nonSpecL\":[";
        for (unsigned U = 0; U < S1Inst.NL; ++U) {
          if (U > 0)
            JF << ",";
          JF << static_cast<unsigned>(S1Inst.NonSpecL[U]);
        }
        JF << "],\"nonSpecR\":[";
        for (unsigned V = 0; V < S1Inst.NR; ++V) {
          if (V > 0)
            JF << ",";
          JF << static_cast<unsigned>(S1Inst.NonSpecR[V]);
        }
        JF << "],\"edgesL\":[";
        for (size_t I = 0; I < S1Inst.EdgesL.size(); ++I) {
          if (I > 0)
            JF << ",";
          JF << "[" << S1Inst.EdgesL[I].first << "," << S1Inst.EdgesL[I].second
             << "]";
        }
        JF << "],\"edgesR\":[";
        for (size_t I = 0; I < S1Inst.EdgesR.size(); ++I) {
          if (I > 0)
            JF << ",";
          JF << "[" << S1Inst.EdgesR[I].first << "," << S1Inst.EdgesR[I].second
             << "]";
        }
        JF << "],\"cands\":[";
        for (size_t I = 0; I < S1Inst.Cands.size(); ++I) {
          if (I > 0)
            JF << ",";
          JF << "{\"u\":" << S1Inst.Cands[I].U
             << ",\"v\":" << S1Inst.Cands[I].V
             << ",\"o\":" << S1Inst.Cands[I].O
             << ",\"b\":" << S1Inst.Cands[I].B << ",\"reqs\":[";
          for (size_t R = 0; R < S1Inst.Cands[I].Reqs.size(); ++R) {
            if (R > 0)
              JF << ",";
            JF << S1Inst.Cands[I].Reqs[R];
          }
          JF << "]}";
        }
        JF << "],\"selects\":[";
        for (size_t I = 0; I < S1Inst.Selects.size(); ++I) {
          if (I > 0)
            JF << ",";
          JF << "{\"sigma\":" << S1Inst.Selects[I].Sigma << ",\"prod\":";
          if (S1Inst.Selects[I].ProdU >= 0)
            JF << "[" << S1Inst.Selects[I].ProdU << ","
               << S1Inst.Selects[I].ProdV << "]";
          else
            JF << "null";
          JF << ",\"is_exit\":"
             << (S1Inst.Selects[I].IsExit ? "true" : "false") << "}";
        }
        JF << "]}\n";
      }
    }

    if (!UsedExternalILP && !S1Inst.Cands.empty() && UseBuiltinILP &&
        darm_stage1::isBuiltinHiGHSAvailable()) {
      std::string HashHex = darm_stage1::computeStage1StructuralHash(
          S1Inst, Plan.IsCanonicalDiamond, HashFnNameOverride);
      std::string FnKey =
          HashFnNameOverride.empty() ? S1Inst.Fn : HashFnNameOverride;
      std::string CacheKey =
          HashHex + "|" + (Plan.IsCanonicalDiamond ? "1" : "0") + "|" +
          std::to_string(
              static_cast<int64_t>(std::llround(S1Inst.UnmodeledExitSel * 1000.0))) +
          "|" + std::to_string(static_cast<int64_t>(std::llround(OuterBrNorm * 10000.0))) +
          "|" + std::to_string(static_cast<int64_t>(std::llround(NMerged * 100.0))) +
          "|" + std::to_string(ILPMaxLpIters.getValue()) + "|" +
          std::to_string(ILPMaxNodes.getValue()) + "|" +
          std::to_string(
              static_cast<int>(std::llround(ILPTimeLimit.getValue() * 10.0)));
      static std::map<std::string, darm_stage1::FullILPResult> ILPCache;
      bool WasCached = false;
      auto ItC = ILPCache.find(CacheKey);
      darm_stage1::FullILPResult ILPRes;
      if (ItC != ILPCache.end()) {
        ILPRes = ItC->second;
        WasCached = true;
      } else {
        int64_t &FnUsed = getFnILPBudgetMap()[FnKey];
        const int64_t FnCap = ILPFnMaxLpIters.getValue();
        if (FnCap > 0 && FnUsed >= FnCap) {
          ILPRes.Valid = false;
          ILPRes.Certified = false;
          ILPRes.FallbackLag = true;
          ILPRes.Status = "FallbackLag(fn_budget)";
          ILPRes.LimitHit = "fn_budget";
        } else {
          darm_stage1::FullILPConfig ICfg;
          ICfg.IsCanonicalDiamond = Plan.IsCanonicalDiamond;
          ICfg.CostSplit1Way = CM.CostSplit1Way;
          ICfg.CostSplit2Way = CM.CostSplit2Way;
          ICfg.OuterBranchCredit = OuterBrNorm;
          ICfg.MaxBranchSplits = CM.MaxBranchSplitsPerBlock;
          ICfg.LagMaxIters = CM.LagrangianMaxIters;
          int64_t BlkCap = ILPMaxLpIters.getValue();
          if (FnCap > 0) {
            int64_t FnRem = std::max<int64_t>(1, FnCap - FnUsed);
            ICfg.MaxLpIters = (BlkCap > 0) ? std::min(BlkCap, FnRem) : FnRem;
          } else {
            ICfg.MaxLpIters = BlkCap;
          }
          ICfg.MaxMipNodes = ILPMaxNodes.getValue();
          ICfg.TimeLimitSec = ILPTimeLimit.getValue();
          ICfg.MaxCompatPairs = ILPMaxCands.getValue();
          ICfg.AuditLagCert = AuditLagrangianCert;
          ILPRes = darm_stage1::solveFullILP2Way(S1Inst, CompatPairCount, ICfg);
          FnUsed += ILPRes.LpIters;
          if (FnCap > 0 && ILPRes.LimitHit == "lp_iters" && FnUsed >= FnCap &&
              (BlkCap <= 0 || ILPRes.LpIters < BlkCap)) {
            ILPRes.LimitHit = "fn_budget";
            if (ILPRes.FallbackLag)
              ILPRes.Status = "FallbackLag(fn_budget)";
          }
          ILPCache.emplace(CacheKey, ILPRes);
        }
      }

      if (!SilentDryRun &&
          (AuditILPSolve || AuditDDGScheduler ||
           ILPRes.LimitHit == "time_limit")) {
        bool SkippedHiGHS = (ILPRes.LimitHit == "max_cands" ||
                             ILPRes.LimitHit == "fn_budget" ||
                             ILPRes.LimitHit == "no_highs");
        double TLRatio =
            (!SkippedHiGHS && ILPTimeLimit.getValue() > 0.0)
                ? (ILPRes.SolveMs / (ILPTimeLimit.getValue() * 1000.0))
                : 0.0;
        errs() << "ILP_SOLVE hash=" << HashHex << " fn=" << S1Inst.Fn
               << " L=" << S1Inst.L << " R=" << S1Inst.R << " NL=" << NL
               << " NR=" << NR << " status=" << ILPRes.Status
               << " certified=" << (ILPRes.Certified ? 1 : 0)
               << " obj=" << format("%.6f", ILPRes.ObjFull)
               << " dual=" << format("%.6f", ILPRes.DualBound)
               << " gap_pct=" << format("%.4f", ILPRes.GapPct)
               << " nodes=" << ILPRes.MipNodes
               << " lp_iters=" << ILPRes.LpIters
               << " ms=" << format("%.2f", ILPRes.SolveMs)
               << " tl_ratio=" << format("%.4f", TLRatio)
               << " limit=" << ILPRes.LimitHit
               << " fallback_lag=" << (ILPRes.FallbackLag ? 1 : 0)
               << " cached=" << (WasCached ? 1 : 0) << "\n";
      }

      if (ILPRes.Valid && !ILPRes.FallbackLag) {
        DirectPlan.Valid = true;
        DirectPlan.HashHex = HashHex;
        DirectPlan.Status = ILPRes.Status;
        DirectPlan.ObjFull = ILPRes.ObjFull;
        DirectPlan.PlanH = ILPRes.PlanH;
        for (const auto &SK : ILPRes.SegKinds)
          DirectPlan.PlanSegKinds.push_back(SK);
        for (size_t I = 0; I < ILPRes.Pairs.size(); ++I) {
          unsigned UU = ILPRes.Pairs[I].first;
          unsigned VV = ILPRes.Pairs[I].second;
          QAPRes.Matching.push_back({UU, VV});
          DirectPlan.PairSwap[{UU, VV}] = (ILPRes.PairSwap[I] != 0);
        }
        DirectPlan.GL.assign(ILPRes.GL.begin(), ILPRes.GL.end());
        DirectPlan.GR.assign(ILPRes.GR.begin(), ILPRes.GR.end());
        DirectPlan.HL.assign(ILPRes.HL.begin(), ILPRes.HL.end());
        DirectPlan.HR.assign(ILPRes.HR.begin(), ILPRes.HR.end());

        // Built-in ILP now reports canonical DARMCostModel::evaluate() directly
        // (including external exit-PHI selects UnmodeledExitSel, without ExitConst),
        // so ExitConst and UnmodeledExitSel offsets are identically 0.0.
        DirectPlan.ExitConst = 0.0;
        DirectPlan.UnmodeledExitSel = 0.0;
        QAPRes.QAPObjective = DirectPlan.ObjFull;
        QAPRes.AcyclicComponents = QAPRes.Matching.size();
        UsedExternalILP = true;
      } else if (ILPRes.Valid && ILPRes.FallbackLag) {
        for (const auto &P : ILPRes.Pairs)
          QAPRes.Matching.push_back({P.first, P.second});
        QAPRes.QAPObjective = ILPRes.ObjFull;
        QAPRes.AcyclicComponents = QAPRes.Matching.size();
      }
    } else if (!UsedExternalILP && !S1Inst.Cands.empty()) {
      darm_qap::LagrangianFlowConfig LagCfg;
      LagCfg.CostSelectUnit = CM.CostSelectUnit;
      LagCfg.SpecAlpha = 0.0;
      LagCfg.MaxIters = CM.LagrangianMaxIters;
      LagCfg.AuditCert = AuditLagrangianCert;
      QAPRes = darm_qap::solveLagrangianFlowOnInstance(S1Inst, LagCfg);
    }
  }

  const B2BPlan PlanTemplate = Plan;
  auto buildStage2Plan = [&](const darm_qap::Stage1MatchResult &Stage1M,
                             std::string &OutAuditStr,
                             const DirectILPPlan *DirectPlanPtr =
                                 nullptr) -> B2BPlan {
    B2BPlan Plan = PlanTemplate;
    DenseSet<PairKey> PreferredPairs(Stage1M.Matching.begin(),
                                     Stage1M.Matching.end());
    unsigned AuditChainsOk = Stage1M.AcyclicComponents;
    unsigned AuditDeadlocks = 0;
    std::string *AuditOut = AuditDDGScheduler ? &OutAuditStr : nullptr;

    // Stage 2: Direct Contracted-DAG Topological Scheduling on G / M*
    // Because M* is provably acyclic by 3-color DFS, G / M* is guaranteed to be
    // a DAG: Kahn's topological sort yields 0 deadlocks and 0 broken matches by
    // construction, while minimizing live VGPRs and grouping BRANCH segments.
    struct ContractNode {
      enum KindT { CK_MERGE, CK_LEFT, CK_RIGHT } Kind;
      unsigned IL = 0;
      unsigned IR = 0;
    };
    SmallVector<ContractNode, 64> CNodes;
    SmallVector<int, 64> NodeOfL(NL, -1), NodeOfR(NR, -1);
    CNodes.reserve(NL + NR - Stage1M.Matching.size());

    for (const auto &P : Stage1M.Matching) {
    int Id = static_cast<int>(CNodes.size());
    CNodes.push_back({ContractNode::CK_MERGE, P.first, P.second});
    NodeOfL[P.first] = Id;
    NodeOfR[P.second] = Id;
  }
  for (unsigned IL = 0; IL < NL; ++IL) {
    if (NodeOfL[IL] < 0) {
      NodeOfL[IL] = static_cast<int>(CNodes.size());
      CNodes.push_back({ContractNode::CK_LEFT, IL, 0});
    }
  }
  for (unsigned IR = 0; IR < NR; ++IR) {
    if (NodeOfR[IR] < 0) {
      NodeOfR[IR] = static_cast<int>(CNodes.size());
      CNodes.push_back({ContractNode::CK_RIGHT, 0, IR});
    }
  }

  unsigned NumCN = CNodes.size();
  SmallVector<SmallVector<unsigned, 4>, 64> CAdj(NumCN);
  SmallVector<unsigned, 64> CInDeg(NumCN, 0);
  DenseSet<std::pair<unsigned, unsigned>> CEdges;
  auto addCEdge = [&](int From, int To) {
    if (From >= 0 && To >= 0 && From != To &&
        CEdges.insert({static_cast<unsigned>(From), static_cast<unsigned>(To)})
            .second) {
      CAdj[From].push_back(static_cast<unsigned>(To));
      CInDeg[To]++;
    }
  };
  for (unsigned IL = 0; IL < NL; ++IL)
    for (unsigned Succ : DDGL.Succs[IL])
      addCEdge(NodeOfL[IL], NodeOfL[Succ]);
  for (unsigned IR = 0; IR < NR; ++IR)
    for (unsigned Succ : DDGR.Succs[IR])
      addCEdge(NodeOfR[IR], NodeOfR[Succ]);

  SmallVector<B2BSegment, 8> OrigSegments;
  bool TriedBranchCoalescing = false;

  // Shared live-VGPR tracker & normalized-position helpers used by BOTH
  // direct ILP-plan intra-layer scheduling and Stage-2 scheduling.
  SmallVector<unsigned, 32> LiveRemUsesL = DDGL.TotalUseCount;
  SmallVector<unsigned, 32> LiveRemUsesR = DDGR.TotalUseCount;
  SmallVector<bool, 32> CountedL(NL, false), CountedR(NR, false);
  SmallVector<bool, 32> InBranchL(NL, false), InBranchR(NR, false);
  int SchedCurVGPR = 0;
  // U1b ablation deleted SpecVGPRCap (0/33 IR diffs on removal);
  // LocalRegHeadroom itself will be ablated against naive topo order in U1c.
  int LocalRegHeadroom = std::max(Plan.Cost.PeakVGPROrig + 12, 16);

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
            SchedCurVGPR =
                std::max(0, SchedCurVGPR - getVGPRSlots(OpI->getType(), DL));
          }
        }
      }
    }
  };

  auto estimateNodeVGPRDelta = [&](const ContractNode &CN) -> int {
    int Produced = 0, Killed = 0;
    auto scanSide = [&](const BlockDDG &DDG,
                        const SmallVectorImpl<unsigned> &Rem,
                        const SmallVectorImpl<bool> &Counted, unsigned Idx) {
      for (Use &Op : DDG.Insts[Idx]->operands()) {
        if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
          auto It = DDG.InstToIdx.find(OpI);
          if (It != DDG.InstToIdx.end() && Rem[It->second] == 1 &&
              Counted[It->second])
            Killed += getVGPRSlots(OpI->getType(), DL);
        }
      }
    };
    if (CN.Kind == ContractNode::CK_MERGE) {
      if (LiveRemUsesL[CN.IL] > 0 || LiveRemUsesR[CN.IR] > 0)
        Produced += getVGPRSlots(DDGL.Insts[CN.IL]->getType(), DL);
      scanSide(DDGL, LiveRemUsesL, CountedL, CN.IL);
      scanSide(DDGR, LiveRemUsesR, CountedR, CN.IR);
    } else if (CN.Kind == ContractNode::CK_LEFT) {
      if (LiveRemUsesL[CN.IL] > 0)
        Produced += getVGPRSlots(DDGL.Insts[CN.IL]->getType(), DL);
      scanSide(DDGL, LiveRemUsesL, CountedL, CN.IL);
    } else {
      if (LiveRemUsesR[CN.IR] > 0)
        Produced += getVGPRSlots(DDGR.Insts[CN.IR]->getType(), DL);
      scanSide(DDGR, LiveRemUsesR, CountedR, CN.IR);
    }
    return Produced - Killed;
  };

  auto nodeNormPos = [&](const ContractNode &CN) -> double {
    double InvL = 1.0 / static_cast<double>(std::max(1u, NL));
    double InvR = 1.0 / static_cast<double>(std::max(1u, NR));
    if (CN.Kind == ContractNode::CK_MERGE)
      return std::min(CN.IL * InvL, CN.IR * InvR);
    return (CN.Kind == ContractNode::CK_LEFT) ? (CN.IL * InvL) : (CN.IR * InvR);
  };

  // Optimization: sink SPECULATE_L/R ops from a SHARED segment into an
  // immediately following BRANCH segment on the same side if ALL their users
  // and DDG successors live inside that branch segment (avoids pointless
  // speculation and reduces live VGPR pressure across the branch entry).
  // Never opens an empty branch arm (preserves 1-way vs 2-way segment kinds).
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

  if (DirectPlanPtr && DirectPlanPtr->Valid) {
    // B2 + Step-1 Exact Intra-Layer Reg-Pressure Scheduling:
    // Strictly preserves ILP's (u, v, o, g, h) and exact branch segment count
    // & kinds (emitted_H == plan_H, emitted_segs == plan_segs). Inside each
    // layer-k SHARED slot (g=0, h=k), orders ready nodes using Stage-2's
    // low-register-pressure priority, then applies segment-preserving
    // exclusive-speculation sinking into already-open same-side branch arms.
    unsigned MaxLevel = 0;
    for (unsigned U = 0; U < NL; ++U)
      MaxLevel = std::max(MaxLevel, DirectPlanPtr->HL[U]);
    for (unsigned V = 0; V < NR; ++V)
      MaxLevel = std::max(MaxLevel, DirectPlanPtr->HR[V]);

    SmallVector<uint8_t, 64> NodeG(NumCN, 0);
    SmallVector<unsigned, 64> NodeH(NumCN, 0);
    for (unsigned Id = 0; Id < NumCN; ++Id) {
      const ContractNode &CN = CNodes[Id];
      if (CN.Kind == ContractNode::CK_MERGE) {
        NodeG[Id] = 0;
        NodeH[Id] = DirectPlanPtr->HL[CN.IL];
        assert(DirectPlanPtr->HL[CN.IL] == DirectPlanPtr->HR[CN.IR] &&
               "ILP L2 violation: merged pair has mismatched layer h");
      } else if (CN.Kind == ContractNode::CK_LEFT) {
        NodeG[Id] = DirectPlanPtr->GL[CN.IL];
        NodeH[Id] = DirectPlanPtr->HL[CN.IL];
      } else {
        NodeG[Id] = DirectPlanPtr->GR[CN.IR];
        NodeH[Id] = DirectPlanPtr->HR[CN.IR];
      }
    }

    // Verify lexicographic slot legality on every contracted edge (a -> b)
    for (unsigned A = 0; A < NumCN; ++A) {
      for (unsigned B : CAdj[A]) {
        assert((NodeH[A] < NodeH[B] ||
                (NodeH[A] == NodeH[B] && NodeG[A] <= NodeG[B])) &&
               "ILP plan violates (h,g) lexicographic topological order!");
      }
    }

    for (unsigned K = 0; K <= MaxLevel; ++K) {
      // (1) Layer-K SHARED slot (g == 0, h == K)
      SmallVector<unsigned, 32> SlotNodes;
      DenseMap<unsigned, unsigned> LocalInDeg;
      for (unsigned Id = 0; Id < NumCN; ++Id) {
        if (NodeG[Id] == 0 && NodeH[Id] == K) {
          SlotNodes.push_back(Id);
          LocalInDeg[Id] = 0;
        }
      }
      if (!SlotNodes.empty()) {
        for (unsigned A : SlotNodes)
          for (unsigned B : CAdj[A]) {
            auto It = LocalInDeg.find(B);
            if (It != LocalInDeg.end())
              It->second++;
          }
        SmallVector<unsigned, 32> SlotReady;
        for (unsigned Id : SlotNodes)
          if (LocalInDeg[Id] == 0)
            SlotReady.push_back(Id);

        auto slotKey = [&](unsigned Id) -> std::tuple<unsigned, unsigned, unsigned> {
          const ContractNode &CN = CNodes[Id];
          if (CN.Kind == ContractNode::CK_MERGE)
            return {std::min(CN.IL, CN.IR), 0u, CN.IL};
          if (CN.Kind == ContractNode::CK_LEFT)
            return {CN.IL, 1u, CN.IL};
          return {CN.IR, 2u, CN.IR};
        };

        B2BSegment SharedSeg;
        SharedSeg.IsBranch = false;
        unsigned EmittedInSlot = 0;
        while (!SlotReady.empty()) {
          // Retained after U1c ablation: naive topological intra-layer order
          // pushed lud_bs16 from 247 VGPR (0 spill) to 256 VGPR + 100B scratch
          // spill on gfx906.
          bool HighReg = (SchedCurVGPR >= LocalRegHeadroom);
          int BestPos = -1;
          double BestPosNorm = 1e9;
          int BestReg = std::numeric_limits<int>::max();
          bool BestMerge = false;
          for (unsigned Pos = 0; Pos < SlotReady.size(); ++Pos) {
            unsigned Id = SlotReady[Pos];
            const ContractNode &CN = CNodes[Id];
            double NP = nodeNormPos(CN);
            int RegD = estimateNodeVGPRDelta(CN);
            bool IsM = (CN.Kind == ContractNode::CK_MERGE);
            bool Better = (BestPos < 0);
            if (!Better) {
              if (HighReg) {
                int Tier = (RegD < 0) ? 0 : ((RegD == 0) ? 1 : 2);
                int BestTier =
                    (BestReg < 0) ? 0 : ((BestReg == 0) ? 1 : 2);
                if (Tier != BestTier)
                  Better = (Tier < BestTier);
                else if (Tier == 0 && RegD != BestReg)
                  Better = (RegD < BestReg);
                else if (std::abs(NP - BestPosNorm) > 1e-9)
                  Better = (NP < BestPosNorm);
                else if (RegD != BestReg)
                  Better = (RegD < BestReg);
                else if (IsM != BestMerge)
                  Better = IsM;
                else
                  Better = (slotKey(Id) < slotKey(SlotReady[BestPos]));
              } else {
                if (std::abs(NP - BestPosNorm) > 1e-9)
                  Better = (NP < BestPosNorm);
                else if (IsM != BestMerge)
                  Better = IsM;
                else if (RegD != BestReg)
                  Better = (RegD < BestReg);
                else
                  Better = (slotKey(Id) < slotKey(SlotReady[BestPos]));
              }
            }
            if (Better) {
              BestPos = static_cast<int>(Pos);
              BestPosNorm = NP;
              BestReg = RegD;
              BestMerge = IsM;
            }
          }
          unsigned CId = SlotReady[BestPos];
          SlotReady.erase(SlotReady.begin() + BestPos);
          EmittedInSlot++;

          const ContractNode &CN = CNodes[CId];
          if (CN.Kind == ContractNode::CK_MERGE) {
            updateSchedLiveOnEmit(CN.IL, true, /*CountProduced=*/true);
            updateSchedLiveOnEmit(CN.IR, false, /*CountProduced=*/false);
            bool SwapOps = DirectPlanPtr->PairSwap.lookup({CN.IL, CN.IR});
            B2BStep St{B2BStep::MERGE, DDGL.Insts[CN.IL], DDGR.Insts[CN.IR],
                       SwapOps};
            Plan.Steps.push_back(St);
            SharedSeg.SharedSteps.push_back(St);
          } else if (CN.Kind == ContractNode::CK_LEFT) {
            updateSchedLiveOnEmit(CN.IL, true, /*CountProduced=*/true);
            B2BStep St{B2BStep::SPECULATE_L, DDGL.Insts[CN.IL], nullptr, false};
            Plan.Steps.push_back(St);
            SharedSeg.SharedSteps.push_back(St);
          } else {
            updateSchedLiveOnEmit(CN.IR, false, /*CountProduced=*/true);
            B2BStep St{B2BStep::SPECULATE_R, nullptr, DDGR.Insts[CN.IR], false};
            Plan.Steps.push_back(St);
            SharedSeg.SharedSteps.push_back(St);
          }

          for (unsigned Succ : CAdj[CId]) {
            auto It = LocalInDeg.find(Succ);
            if (It != LocalInDeg.end() && --It->second == 0)
              SlotReady.push_back(Succ);
          }
        }
        assert(EmittedInSlot == SlotNodes.size() &&
               "Cycle detected inside ILP SHARED layer slot!");
        Plan.Segments.push_back(std::move(SharedSeg));
      }

      // (2) Layer-K BRANCH slot (g == 1, h == K)
      B2BSegment BrSeg;
      BrSeg.IsBranch = true;
      for (unsigned U = 0; U < NL; ++U) {
        if (DirectPlanPtr->GL[U] == 1 && DirectPlanPtr->HL[U] == K) {
          updateSchedLiveOnEmit(U, true, /*CountProduced=*/true);
          BrSeg.BranchLeftInsts.push_back(DDGL.Insts[U]);
          Plan.Steps.push_back(
              {B2BStep::BRANCH_L, DDGL.Insts[U], nullptr, false});
        }
      }
      for (unsigned V = 0; V < NR; ++V) {
        if (DirectPlanPtr->GR[V] == 1 && DirectPlanPtr->HR[V] == K) {
          updateSchedLiveOnEmit(V, false, /*CountProduced=*/true);
          BrSeg.BranchRightInsts.push_back(DDGR.Insts[V]);
          Plan.Steps.push_back(
              {B2BStep::BRANCH_R, nullptr, DDGR.Insts[V], false});
        }
      }
      if (!BrSeg.BranchLeftInsts.empty() || !BrSeg.BranchRightInsts.empty())
        Plan.Segments.push_back(std::move(BrSeg));
    }

    // Segment-preserving exclusive-speculation sinking: sink pure SPECULATE_L/R
    // ops into an immediately following already-open same-side branch arm
    // without fusing or altering branch segments.
    sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/false);
    sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/true);
    // Drop leading/trailing empty SHARED segments only (never fuse two BRANCHes)
    SmallVector<B2BSegment, 8> CleanSegs;
    for (unsigned S = 0; S < Plan.Segments.size(); ++S) {
      auto &Seg = Plan.Segments[S];
      if (!Seg.IsBranch && Seg.SharedSteps.empty()) {
        bool BetweenBranches =
            (!CleanSegs.empty() && CleanSegs.back().IsBranch &&
             S + 1 < Plan.Segments.size() && Plan.Segments[S + 1].IsBranch);
        if (!BetweenBranches)
          continue;
      }
      CleanSegs.push_back(std::move(Seg));
    }
    Plan.Segments = std::move(CleanSegs);
  } else {
  // Stage-2 default scheduling (unchanged Release baseline path)

  auto dependsOnBranchVal = [&](unsigned Idx, bool IsLeft) -> bool {
    const BlockDDG &DDG = IsLeft ? DDGL : DDGR;
    const auto &InBr = IsLeft ? InBranchL : InBranchR;
    for (unsigned Pred : DDG.Preds[Idx])
      if (InBr[Pred])
        return true;
    return false;
  };

  auto isBranchNode = [&](const ContractNode &CN) -> bool {
    if (CN.Kind == ContractNode::CK_MERGE)
      return false;
    if (CN.Kind == ContractNode::CK_LEFT)
      return !canSafelySpeculate(DDGL.Insts[CN.IL]) ||
             dependsOnBranchVal(CN.IL, true);
    return !canSafelySpeculate(DDGR.Insts[CN.IR]) ||
           dependsOnBranchVal(CN.IR, false);
  };

  DenseMap<const Value *, int> SimValIdL, SimValIdR;
  int NextSimId = 1;
  DenseSet<std::pair<const Value *, const Value *>> SimSelectCache;
  auto canonicalKey = [&](const Value *V,
                          const DenseMap<const Value *, int> &Map) -> intptr_t {
    auto It = Map.find(V);
    return (It != Map.end()) ? -static_cast<intptr_t>(It->second)
                             : reinterpret_cast<intptr_t>(V);
  };
  auto evalSel = [&](const Value *OpL, const Value *OpR,
                     bool Commit) -> double {
    if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR))
      return 0.0;
    intptr_t KL = canonicalKey(OpL, SimValIdL);
    intptr_t KR = canonicalKey(OpR, SimValIdR);
    if (KL == KR)
      return 0.0;
    auto Key = std::make_pair(reinterpret_cast<const Value *>(KL),
                              reinterpret_cast<const Value *>(KR));
    if (SimSelectCache.count(Key))
      return 0.0;
    if (Commit)
      SimSelectCache.insert(Key);
    return getSigma(OpL, OpR);
  };

  SmallVector<unsigned, 32> Ready;
  for (unsigned N = 0; N < NumCN; ++N)
    if (CInDeg[N] == 0)
      Ready.push_back(N);

  bool InBranchSeg = false;
  while (!Ready.empty()) {
    int BestShared = -1, BestBranch = -1;
    double BestSharedPos = 1e9, BestBranchPos = 1e9;
    int BestSharedReg = std::numeric_limits<int>::max();
    bool BestSharedMerge = false;
    bool HighReg = (SchedCurVGPR >= LocalRegHeadroom);

    for (unsigned Pos = 0; Pos < Ready.size(); ++Pos) {
      const ContractNode &CN = CNodes[Ready[Pos]];
      double NP = nodeNormPos(CN);
      if (isBranchNode(CN)) {
        if (BestBranch < 0 || NP < BestBranchPos) {
          BestBranch = static_cast<int>(Pos);
          BestBranchPos = NP;
        }
      } else {
        int RegD = estimateNodeVGPRDelta(CN);
        bool IsM = (CN.Kind == ContractNode::CK_MERGE);
        bool Better = (BestShared < 0);
        if (!Better) {
          if (HighReg) {
            int Tier = (RegD < 0) ? 0 : ((RegD == 0) ? 1 : 2);
            int BestTier =
                (BestSharedReg < 0) ? 0 : ((BestSharedReg == 0) ? 1 : 2);
            if (Tier != BestTier)
              Better = (Tier < BestTier);
            else if (Tier == 0 && RegD != BestSharedReg)
              Better = (RegD < BestSharedReg);
            else if (std::abs(NP - BestSharedPos) > 1e-9)
              Better = (NP < BestSharedPos);
            else if (RegD != BestSharedReg)
              Better = (RegD < BestSharedReg);
            else
              Better = (IsM && !BestSharedMerge);
          } else {
            if (std::abs(NP - BestSharedPos) > 1e-9)
              Better = (NP < BestSharedPos);
            else if (IsM != BestSharedMerge)
              Better = IsM;
            else
              Better = (RegD < BestSharedReg);
          }
        }
        if (Better) {
          BestShared = static_cast<int>(Pos);
          BestSharedPos = NP;
          BestSharedReg = RegD;
          BestSharedMerge = IsM;
        }
      }
    }

    int PickPos = -1;
    if (InBranchSeg && BestBranch >= 0) {
      PickPos = BestBranch;
    } else if (BestShared >= 0 &&
               !(HighReg && BestSharedReg > 0 && BestBranch >= 0 &&
                 BestBranchPos < BestSharedPos)) {
      InBranchSeg = false;
      PickPos = BestShared;
    } else {
      InBranchSeg = true;
      PickPos = BestBranch;
    }

    unsigned CId = Ready[PickPos];
    Ready.erase(Ready.begin() + PickPos);
    const ContractNode &CN = CNodes[CId];

    if (CN.Kind == ContractNode::CK_MERGE) {
      Instruction *U = DDGL.Insts[CN.IL];
      Instruction *V = DDGR.Insts[CN.IR];
      unsigned NumOps = U->getNumOperands();
      auto calcSel = [&](bool Swap) -> double {
        DenseSet<std::pair<intptr_t, intptr_t>> Seen;
        double Tot = 0.0;
        for (unsigned K = 0; K < NumOps; ++K) {
          Value *OpL = U->getOperand(K);
          Value *OpR = V->getOperand((Swap && NumOps == 2) ? (1 - K) : K);
          intptr_t KL = canonicalKey(OpL, SimValIdL);
          intptr_t KR = canonicalKey(OpR, SimValIdR);
          if (KL != KR && Seen.insert({KL, KR}).second)
            Tot += evalSel(OpL, OpR, /*Commit=*/false);
        }
        return Tot;
      };
      bool SwapOps = isCommutativeBinOp(U) && NumOps == 2 &&
                     (calcSel(true) + 1e-6 < calcSel(false));
      for (unsigned K = 0; K < NumOps; ++K)
        evalSel(U->getOperand(K),
                V->getOperand((SwapOps && NumOps == 2) ? (1 - K) : K),
                /*Commit=*/true);

      updateSchedLiveOnEmit(CN.IL, true, /*CountProduced=*/true);
      updateSchedLiveOnEmit(CN.IR, false, /*CountProduced=*/false);
      int Mid = NextSimId++;
      SimValIdL[U] = Mid;
      SimValIdR[V] = Mid;
      Plan.Steps.push_back({B2BStep::MERGE, U, V, SwapOps});
    } else if (CN.Kind == ContractNode::CK_LEFT) {
      Instruction *U = DDGL.Insts[CN.IL];
      updateSchedLiveOnEmit(CN.IL, true, /*CountProduced=*/true);
      SimValIdL[U] = NextSimId++;
      if (InBranchSeg) {
        InBranchL[CN.IL] = true;
        Plan.Steps.push_back({B2BStep::BRANCH_L, U, nullptr, false});
      } else {
        Plan.Steps.push_back({B2BStep::SPECULATE_L, U, nullptr, false});
      }
    } else {
      Instruction *V = DDGR.Insts[CN.IR];
      updateSchedLiveOnEmit(CN.IR, false, /*CountProduced=*/true);
      SimValIdR[V] = NextSimId++;
      if (InBranchSeg) {
        InBranchR[CN.IR] = true;
        Plan.Steps.push_back({B2BStep::BRANCH_R, nullptr, V, false});
      } else {
        Plan.Steps.push_back({B2BStep::SPECULATE_R, nullptr, V, false});
      }
    }

    for (unsigned Succ : CAdj[CId])
      if (--CInDeg[Succ] == 0)
        Ready.push_back(Succ);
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

  sinkExclusiveSpecs(Plan.Segments, /*SinkNonTrailing=*/false);
  normalizeSegments(Plan.Segments);

  if (CM.EnableBranchCoalescing) {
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
  } // end else (Stage-2 heuristic scheduling & branch coalescing)

  // 5. Exact GPU NetGain accounting over finalized segments
  // Re-simulate exact SelectCache & peak VGPR pressure across finalized plan.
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
      Cost.SelectCost += NMerged * getSigma(OpL, OpR);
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
                PairC.NBoth * (getPairBenefit(U, V) + getCoalescingBonus(U, V));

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
            Cost.SpecCost += SpecLCount * getInstructionBenefit(St.LeftI);
            FinalIdL[St.LeftI] = FinalNextId++;
            produceValue(St.LeftI);
            consumeOperands(St.LeftI);
          } else {
            Cost.NumSpecR++;
            Cost.SpecCost += SpecRCount * getInstructionBenefit(St.RightI);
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
          if (canSafelySpeculate(U))
            Cost.GuardedSpecSaving += SpecLCount * getInstructionBenefit(U);
          FinalIdL[U] = FinalNextId++;
          produceValue(U);
          consumeOperands(U);
        }
        for (Instruction *V : Seg.BranchRightInsts) {
          if (canSafelySpeculate(V))
            Cost.GuardedSpecSaving += SpecRCount * getInstructionBenefit(V);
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

    Cost.IsCanonicalDiamond = Plan.IsCanonicalDiamond;
    Cost.NMergedCount = NMerged;
    Cost.OuterBranchCredit = OuterBrCredit;
    double NewSplitCost =
        NMerged * (Cost.NumBranch1Way * CM.CostSplit1Way +
                   Cost.NumBranch2Way * CM.CostSplit2Way);
    if (Plan.IsCanonicalDiamond) {
      Cost.SplitCostDelta = NewSplitCost - OuterBrCredit;
    } else {
      Cost.SplitCostDelta = NewSplitCost;
    }

    // U1b: All continuous register-pressure terms and occupancy-drop penalties
    // removed (within-block Spearman rho(dReg, dVGPR) = +0.0253, p = 0.665
    // across 294 U0 variants; 0/65 blocks with overlapping reg & real VGPR
    // variation; all 8 register/speculation gates deleted after 33-config
    // ablation).
    Cost.PeakVGPRNew = PeakVGPRNew;
    Cost.RegPressureCost = 0.0;
    return Cost;
  };

  if (TriedBranchCoalescing) {
    B2BCostBreakdown OrigCost = evaluateSegmentsCost(OrigSegments);
    B2BCostBreakdown CoalCost = evaluateSegmentsCost(Plan.Segments);
    unsigned OrigSplits = OrigCost.NumBranch1Way + OrigCost.NumBranch2Way;
    unsigned CoalSplits = CoalCost.NumBranch1Way + CoalCost.NumBranch2Way;
    bool RescuesSplitLimit =
        (OrigSplits > CM.MaxBranchSplitsPerBlock &&
         CoalSplits <= CM.MaxBranchSplitsPerBlock &&
         CM.isProfitableGain(CoalCost.getNetGain()));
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
         << " algo=" << (UsedExternalILP ? "ilp-exact" : "lag-flow")
         << " L=" << LeftBB->getName() << " R=" << RightBB->getName()
         << " NL=" << NL << " NR=" << NR
         << " merged=" << Plan.Cost.NumMerged
         << " spec=" << (Plan.Cost.NumSpecL + Plan.Cost.NumSpecR)
         << " net=" << format("%.2f", Plan.Cost.getNetGain())
         << " profit=" << (Plan.isProfitable() ? 1 : 0)
         << " vgpr=" << Plan.Cost.PeakVGPROrig << "->" << Plan.Cost.PeakVGPRNew
         << " seeds=0"
         << " chains_ok=" << AuditChainsOk
         << " seed_contend=0 grow_contend=0"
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
      if (DirectPlanPtr && DirectPlanPtr->Valid) {
        std::string EmittedSegsStr, PlanSegsStr;
        unsigned EmittedBr = 0;
        for (const auto &Seg : Plan.Segments) {
          if (!Seg.IsBranch)
            continue;
          bool HL = !Seg.BranchLeftInsts.empty();
          bool HR = !Seg.BranchRightInsts.empty();
          if (!HL && !HR)
            continue;
          if (!EmittedSegsStr.empty())
            EmittedSegsStr += ",";
          if (HL && HR)
            EmittedSegsStr += "2way";
          else if (HL)
            EmittedSegsStr += "1way-L";
          else
            EmittedSegsStr += "1way-R";
          EmittedBr++;
        }
        for (const auto &SK : DirectPlanPtr->PlanSegKinds) {
          if (!PlanSegsStr.empty())
            PlanSegsStr += ",";
          PlanSegsStr += SK;
        }
        std::string RejectReason = "accepted";
        if (!Plan.isProfitable()) {
          if (Plan.Cost.NumMerged == 0 && BrSegs > 0)
            RejectReason = "no_merge_with_splits";
          else if (BrSegs > CM.MaxBranchSplitsPerBlock)
            RejectReason = "splits_gt_max";
          else
            RejectReason = "net_lt_min";
        }
        double NetNoSpec = Plan.Cost.getNetGain() + Plan.Cost.SpecCost;
        OS << "AUDIT_ILP_PLAN hash=" << DirectPlanPtr->HashHex
           << " fn=" << LeftBB->getParent()->getName()
           << " L=" << LeftBB->getName() << " R=" << RightBB->getName()
           << " NL=" << NL << " NR=" << NR
           << " status=" << DirectPlanPtr->Status
           << " obj_full=" << format("%.4f", DirectPlanPtr->ObjFull)
           << " plan_H=" << DirectPlanPtr->PlanH
           << " emitted_H=" << EmittedBr
           << " plan_segs=[" << PlanSegsStr << "]"
           << " emitted_segs=[" << EmittedSegsStr << "]"
           << " br1w=" << Plan.Cost.NumBranch1Way
           << " br2w=" << Plan.Cost.NumBranch2Way
           << " div=" << format("%.4f", Plan.Cost.DivBenefit)
           << " sel=" << format("%.4f", Plan.Cost.SelectCost)
           << " split_delta=" << format("%.4f", Plan.Cost.SplitCostDelta)
           << " spec=" << format("%.4f", Plan.Cost.SpecCost)
           << " guarded_spec_save=" << format("%.4f", Plan.Cost.GuardedSpecSaving)
           << " n_merged=" << format("%.2f", Plan.Cost.NMergedCount)
           << " reg=" << format("%.4f", Plan.Cost.RegPressureCost)
           << " exit_const=" << format("%.4f", DirectPlanPtr->ExitConst)
           << " unm_exit_sel=" << format("%.4f", DirectPlanPtr->UnmodeledExitSel)
           << " net=" << format("%.4f", Plan.Cost.getNetGain())
           << " net_nospec=" << format("%.4f", NetNoSpec)
           << " profit=" << (Plan.isProfitable() ? 1 : 0)
           << " reject=" << RejectReason << "\n";
      }
    }
    }
    return Plan;
  };

  std::string FinalAudit;
  Plan = buildStage2Plan(QAPRes, FinalAudit,
                         DirectPlan.Valid ? &DirectPlan : nullptr);

  if (!SilentDryRun) {
    if (DumpB2BPlan)
      Plan.print(errs());
    if (AuditDDGScheduler && !FinalAudit.empty())
      errs() << FinalAudit;
  }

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
  if (Profile && Profile->hasProfile())
    Profile->recordMergedBlock(CurBB, LeftBB, RightBB, Plan.Cost.NMergedCount);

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
      if (Profile && Profile->hasProfile()) {
        Profile->recordMergedBlock(JoinBB, LeftBB, RightBB,
                                   Plan.Cost.NMergedCount);
        if (HasL)
          Profile->copyBBProfile(ThenBB, LeftBB);
        if (HasR)
          Profile->copyBBProfile(ElseBB, RightBB);
      }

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
      SmallVector<Instruction *, 16> EmittedSpecs;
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
          EmittedSpecs.push_back(NewI);
        } else if (St.StepKind == B2BStep::SPECULATE_R) {
          Instruction *V = St.RightI;
          Instruction *NewI = V->clone();
          sanitizeSpeculatedInst(NewI);
          for (unsigned K = 0; K < V->getNumOperands(); ++K)
            NewI->setOperand(K, resolveVal(V->getOperand(K), MapR));
          Builder.Insert(NewI);
          MapR[V] = NewI;
          EmittedSpecs.push_back(NewI);
        }
      }
      // U1c: Place pure SPECULATE_L/R instructions immediately before their
      // first user in CurBB (consistent with select placement), processing in
      // reverse emission order so chains of speculative ops sink cleanly.
      if (!EmittedSpecs.empty()) {
        for (auto It = EmittedSpecs.rbegin(), E = EmittedSpecs.rend();
             It != E; ++It) {
          Instruction *SpecI = *It;
          Instruction *FirstUser = nullptr;
          for (Instruction *Cur = SpecI->getNextNode(); Cur;
               Cur = Cur->getNextNode()) {
            bool UsesSpec = false;
            for (const Use &U : Cur->operands()) {
              if (U.get() == SpecI) {
                UsesSpec = true;
                break;
              }
            }
            if (UsesSpec) {
              FirstUser = Cur;
              break;
            }
          }
          if (FirstUser) {
            if (SpecI->getNextNode() != FirstUser)
              SpecI->moveBefore(FirstUser);
          } else if (CurBB->size() > 1 && &CurBB->back() != SpecI) {
            // Used only in a later block/branch/exit PHI: sink to end of CurBB.
            SpecI->moveAfter(&CurBB->back());
          }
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
      if (Profile && Profile->hasProfile()) {
        Profile->recordMergedBlock(SegJoin, Plan.LeftBB, Plan.RightBB,
                                   Plan.Cost.NMergedCount);
        if (HasL)
          Profile->copyBBProfile(ThenBB, Plan.LeftBB);
        if (HasR)
          Profile->copyBBProfile(ElseBB, Plan.RightBB);
        double NL = Profile->getBBCount(Plan.LeftBB, 0.0);
        double NR = Profile->getBBCount(Plan.RightBB, 0.0);
        double NM = Plan.Cost.NMergedCount;
        double Both = std::max(0.0, NL + NR - NM);
        double OnlyL = std::max(0.0, NL - Both);
        double OnlyR = std::max(0.0, NR - Both);
        if (HasL && HasR)
          Profile->setBranchProf(CurBB, OnlyL, OnlyR, Both);
        else if (HasL)
          Profile->setBranchProf(CurBB, OnlyL, std::max(0.0, NM - NL),
                                 std::min(NL, std::max(0.0, NM - NL)));
        else if (HasR)
          Profile->setBranchProf(CurBB, std::max(0.0, NM - NR), OnlyR,
                                 std::min(NR, std::max(0.0, NM - NR)));
      }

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
                                                bool ForceMerging,
                                                DARMProfileInfo *Profile) {
  const DARMCostModel &CM = getDARMCostModel();
  if (!CM.EnablePureDiamondFlatten)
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
          SelectCost += CM.CostSelectUnit * std::max(1, Slots);
        }
      }
      if (IllegalPHI || NumSelects > CM.PureFlatMaxSelects)
        continue;

      // Enforce total block size bound so VGPR pressure stays in high Occupancy.
      unsigned HNonTerm = H->size() > 0 ? (H->size() - 1) : 0;
      unsigned TotalAfter = HNonTerm + InstsT + InstsF + NumSelects;
      if (TotalAfter > CM.PureFlatMaxBlockInsts)
        continue;

      // U2b: Evaluate pure diamond/triangle flattening via unified dynamic
      // wavefront execution counts in DARMCostModel::evaluate().
      DARMPairCounts FlatC =
          Profile ? Profile->getPairCounts(H, TBB, FBB, /*IsB2B=*/true)
                  : DARMPairCounts::fromDefaultProb(getDARMDefaultDivProb());
      DARMCostTerms FlatTerms;
      if (Shape == ShapeKind::Diamond) {
        FlatTerms.EliminatedBranchCredit =
            FlatC.outerBranchCost(CM.CostSplit1Way, CM.CostSplit2Way);
        FlatTerms.SpecCost = std::max(0.0, FlatC.NMerged - FlatC.NL) * CostT +
                             std::max(0.0, FlatC.NMerged - FlatC.NR) * CostF;
      } else if (Shape == ShapeKind::TriangleT) {
        FlatTerms.EliminatedBranchCredit = FlatC.NBr * CM.CostSplit1Way;
        bool IsLadderSpine = FlattenedLadderBBs.count(TBB) != 0;
        if (!IsLadderSpine)
          FlatTerms.SpecCost = std::max(0.0, FlatC.NMerged - FlatC.NL) * CostT;
      } else {
        FlatTerms.EliminatedBranchCredit = FlatC.NBr * CM.CostSplit1Way;
        bool IsLadderSpine = FlattenedLadderBBs.count(FBB) != 0;
        if (!IsLadderSpine)
          FlatTerms.SpecCost = std::max(0.0, FlatC.NMerged - FlatC.NR) * CostF;
      }
      FlatTerms.SelectCost = FlatC.NMerged * SelectCost;

      double NetGain = CM.evaluate(FlatTerms);
      if (!CM.isProfitableGain(NetGain))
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
