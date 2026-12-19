#include <thread>
#include <chrono>
#include "DDGB2BMelder.h"
#include "DARMCostModel.h"
#include "FullILPSolver.h"
#include "LagrangianFlowMatcher.h"
#include "CFMelderUtils.h"
#include "InstructionMatch.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/StringSwitch.h"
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
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <vector>

using namespace llvm;

#define DEBUG_TYPE "cfmelder"

namespace llvm {

cl::opt<bool> SkipUniformBranchInDDG(
    "darm-skip-uniform-branch", cl::init(true), cl::Hidden,
    cl::desc("Skip branches proven uniform by GPUDivergenceAnalysis in DDG mode"));

static cl::opt<bool> UseBuiltinILP(
    "darm-use-builtin-ilp", cl::init(true), cl::Hidden,
    cl::desc("Use built-in HiGHS C++ 2-way ILP solver on the main path "
             "(auto-falls back to LagFlow if HiGHS unavailable or limit hit)"));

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
    "darm-ilp-time-limit", cl::init(600.0), cl::Hidden,
    cl::desc("Hard wall-clock safety cap (seconds, min 600s) for built-in "
             "HiGHS solver; aborts via report_fatal_error if exceeded"));

static cl::opt<unsigned> ILPMaxCands(
    "darm-ilp-max-cands", cl::init(25000), cl::Hidden,
    cl::desc("Max compatible pair count |P| for ILP (larger blocks fall back to LagFlow)"));

static cl::opt<bool> ILPSkipStep0(
    "darm-ilp-skip-step0", cl::init(false), cl::Hidden,
    cl::desc("Ablation: skip Step-0 LR-MinCut fast certification and warm start, run MILP directly"));

static cl::opt<unsigned> ParallelJobs(
    "darm-parallel-jobs", cl::init(1), cl::Hidden,
    cl::desc("Max worker threads for deterministic parallel Stage-1 candidate prefetch (1 = sequential; each HiGHS instance stays threads=1)"));

static cl::opt<bool> ILPAuditStats(
    "darm-ilp-audit-stats", cl::init(false), cl::Hidden,
    cl::desc("Emit per-block ILP solver stage and timing telemetry lines"));

static cl::opt<std::string> B2BEngineMode(
    "darm-b2b-engine", cl::init("ddg"), cl::Hidden,
    cl::desc("Ablation: B2B matching engine: ddg (default, Ours) or sw "
             "(DARM order-preserving Smith-Waterman sequence alignment)"));

} // namespace llvm

namespace {
// Exact O(NL * NR) implementation of DARM's Smith-Waterman sequence alignment
// with constant gap penalty (gap = 2) and InstructionMatch::getInstructionCost
// scoring — mathematically identical to SmithWaterman.h +
// InstrMeldingProfitabilityModel, avoiding O(N^3) blowup on 2500+ inst blocks.
static void computeDarmSWMatching(ArrayRef<Instruction *> LInsts,
                                  ArrayRef<Instruction *> RInsts,
                                  SmallVectorImpl<darm_qap::PairKey> &Out) {
  const unsigned NL = LInsts.size();
  const unsigned NR = RInsts.size();
  if (NL == 0 || NR == 0)
    return;

  constexpr int kGap = 2;
  // Direction: 0 = DIAG, 1 = LEFT, 2 = TOP
  std::vector<int> CostMat(static_cast<size_t>(NL) * NR, 0);
  std::vector<uint8_t> DirMat(static_cast<size_t>(NL) * NR, 0);
  std::vector<int> ColMax(NR, 0);

  auto scorePair = [&](unsigned I, unsigned J) -> int {
    Instruction *I1 = LInsts[I];
    Instruction *I2 = RInsts[J];
    if (!InstructionMatch::match(I1, I2) ||
        !DDGB2BMelder::canMatchInstructions(I1, I2))
      return 0;
    return InstructionMatch::getInstructionCost(I1);
  };

  for (unsigned I = 0; I < NL; ++I) {
    int RowMax = 0;
    const size_t RowOff = static_cast<size_t>(I) * NR;
    const size_t PrevRowOff = (I > 0) ? static_cast<size_t>(I - 1) * NR : 0;
    for (unsigned J = 0; J < NR; ++J) {
      int PrevDiag = (I > 0 && J > 0) ? CostMat[PrevRowOff + (J - 1)] : 0;
      int DiagCost = PrevDiag + scorePair(I, J);
      int LeftCost = RowMax - kGap;
      int TopCost = ColMax[J] - kGap;

      int Best = DiagCost;
      uint8_t Dir = 0; // DIAG
      if (Best < LeftCost) {
        Best = LeftCost;
        Dir = 1; // LEFT
      }
      if (Best < TopCost) {
        Best = TopCost;
        Dir = 2; // TOP
      }
      if (Best < 0)
        Best = 0;

      CostMat[RowOff + J] = Best;
      DirMat[RowOff + J] = Dir;
      if (Best > RowMax)
        RowMax = Best;
      if (Best > ColMax[J])
        ColMax[J] = Best;
    }
  }

  // Exact constructSoln recursion from SmithWaterman.h
  std::function<void(int, int, int, int)> reconstruct =
      [&](int StartR, int EndR, int StartC, int EndC) {
        if (StartR > EndR || StartC > EndC)
          return;
        int MaxR = EndR, MaxC = EndC;
        int MaxCost = CostMat[static_cast<size_t>(EndR) * NR + EndC];
        for (int I = StartR; I <= EndR; ++I) {
          const size_t Off = static_cast<size_t>(I) * NR;
          for (int J = StartC; J <= EndC; ++J) {
            if (CostMat[Off + J] > MaxCost) {
              MaxR = I;
              MaxC = J;
              MaxCost = CostMat[Off + J];
            }
          }
        }
        SmallVector<darm_qap::PairKey, 64> LocalPairs;
        int CurR = MaxR, CurC = MaxC;
        while (CurR >= StartR && CurC >= StartC) {
          uint8_t D = DirMat[static_cast<size_t>(CurR) * NR + CurC];
          if (D == 0) {
            if (scorePair(CurR, CurC) > 0)
              LocalPairs.push_back(
                  {static_cast<unsigned>(CurR), static_cast<unsigned>(CurC)});
            --CurR;
            --CurC;
          } else if (D == 1) {
            --CurC;
          } else {
            --CurR;
          }
        }
        for (auto It = LocalPairs.rbegin(); It != LocalPairs.rend(); ++It)
          Out.push_back(*It);
        if (MaxR < EndR && MaxC < EndC)
          reconstruct(MaxR + 1, EndR, MaxC + 1, EndC);
      };

  reconstruct(0, static_cast<int>(NL) - 1, 0, static_cast<int>(NR) - 1);
}
} // namespace

//===----------------------------------------------------------------------===//
// Debug printing helpers
//===----------------------------------------------------------------------===//

/// Known ROCm OCML scalar elementwise math functions that are strictly
/// lane-local (zero cross-lane/wavefront communication, zero memory writes,
/// nounwind, value-only arguments). ROCm Clang attaches `convergent` to all
/// external device declarations by default, which otherwise prevents melding
/// identical pure math calls across divergent arms.
static bool isKnownLaneLocalPureOCML(const CallBase *CB) {
  if (!CB || !CB->doesNotThrow() || CB->hasOperandBundles() ||
      CB->isInlineAsm())
    return false;
  const Function *Callee = CB->getCalledFunction();
  if (!Callee)
    return false;
  Type *RetTy = CB->getType();
  if (!RetTy || RetTy->isVoidTy() || RetTy->isPointerTy() ||
      RetTy->isTokenTy())
    return false;
  for (const Value *Arg : CB->args()) {
    Type *ATy = Arg->getType();
    if (!ATy || ATy->isPointerTy() || ATy->isTokenTy() || ATy->isLabelTy())
      return false;
  }
  StringRef Name = Callee->getName();
  if (!Name.startswith("__ocml_"))
    return false;
  StringRef Rest = Name.drop_front(7);
  if (Rest.endswith("_f64") || Rest.endswith("_f32") || Rest.endswith("_f16"))
    Rest = Rest.drop_back(4);
  else
    return false;
  return llvm::StringSwitch<bool>(Rest)
      .Cases("sin", "cos", "tan", "asin", "acos", "atan", "atan2", true)
      .Cases("sinh", "cosh", "tanh", "asinh", "acosh", "atanh", true)
      .Cases("exp", "exp2", "exp10", "expm1", "log", "log2", "log10", "log1p",
             true)
      .Cases("sqrt", "rsqrt", "cbrt", "pow", "pown", "powr", "hypot", true)
      .Cases("fma", "fmod", "remainder", "fabs", "copysign", "fmin", "fmax",
             true)
      .Cases("floor", "ceil", "trunc", "round", "rint", "nearbyint", true)
      .Cases("erf", "erfc", "tgamma", "lgamma", true)
      .Cases("isfinite", "isinf", "isnan", "signbit", "ldexp", "ilogb",
             "scalbn", true)
      .Default(false);
}

bool B2BPlan::isProfitable() const {
  const DARMCostModel &CM = getDARMCostModel();
  unsigned TotalSplits = Cost.NumBranch1Way + Cost.NumBranch2Way;
  if (Cost.NumMerged == 0 && TotalSplits > 0)
    return false;
  return CM.isProfitableGain(Cost.getNetGain());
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
        if (isKnownLaneLocalPureOCML(CB))
          return false;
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
      if (auto *CB = dyn_cast<CallBase>(Inst))
        if (isKnownLaneLocalPureOCML(CB))
          continue;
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

DDGB2BMelder::DDGB2BMelder(const GPUDivergenceAnalysis *GPUDA, AAResults *AA,
                           DDGPassState *PassState)
    : GPUDA(GPUDA), AA(AA), PassState(PassState) {
  if (PassState)
    for (const BasicBlock *BB : PassState->FreshDivergentBBs)
      FreshDivergentBBs.insert(BB);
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
    bool PureOCML =
        isKnownLaneLocalPureOCML(CI1) && isKnownLaneLocalPureOCML(CI2);
    if (!PureOCML && (CI1->isConvergent() || CI2->isConvergent()))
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
  return getDARMCostModel().getInstructionWeight(I, DL);
}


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
  }
  return UB;
}

double DDGB2BMelder::estimateBlockPairNetGainUpperBound(
    BasicBlock *LeftBB, BasicBlock *RightBB,
    bool IsCanonicalDiamond, BasicBlock *MergeBB, double OuterBrCredit) const {
  if (!LeftBB || !RightBB)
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
          std::map<CompatBucketKey, unsigned> &NonSpecCnt) {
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
      };

  for (Instruction &I : *LeftBB)
    recordInst(I, SinkableL, AllL, SpecL, NonSinkSpecL, NonSpecCntL);
  for (Instruction &I : *RightBB)
    recordInst(I, SinkableR, AllR, SpecR, NonSinkSpecR, NonSpecCntR);

  // 1) Admissible upper bound on DivBenefit / NBoth: compatibility-bucketed
  //    greedy sum of min(w_u, w_v).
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

  const double K1 = CM.CostSplit1Way;
  const double K2 = std::min(CM.CostSplit2Way, 2.0 * CM.CostSplit1Way);
  double MinGuardSpec = K2;
  if (!MustGuardL && !MustGuardR)
    MinGuardSpec = 0.0;
  else if (!MustGuardR || !MustGuardL)
    MinGuardSpec = std::min(MinGuardSpec, K1);
  (void)MandatorySpecWL;
  (void)MandatorySpecWR;
  (void)ExcessSpecWL;
  (void)ExcessSpecWR;

  // 3) Provable lower bound on mandatory external Exit-PHI selects (identical
  //    to UnmodeledExitSel for canonical diamonds).
  double MinExitSel = 0.0;
  if (IsCanonicalDiamond && MergeBB) {
    const DataLayout &DL = LeftBB->getModule()->getDataLayout();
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
        MinExitSel += CM.getSelectCost(VL, VR, DL);
    }
  }

  return MaxDivBen + (IsCanonicalDiamond ? OuterBrCredit : 0.0) -
         MinGuardSpec - MinExitSel;
}

namespace {

using PairKey = std::pair<unsigned, unsigned>;

struct DirectILPPlan {
  bool Valid = false;
  DenseMap<PairKey, bool> PairSwap;
  SmallVector<uint8_t, 64> GL, GR;
  SmallVector<unsigned, 64> HL, HR;
};

struct ContractNode {
  enum KindT { CK_MERGE, CK_LEFT, CK_RIGHT } Kind;
  unsigned IL = 0;
  unsigned IR = 0;
};

struct ContractedDAG {
  SmallVector<ContractNode, 64> Nodes;
  SmallVector<int, 64> NodeOfL;
  SmallVector<int, 64> NodeOfR;
  SmallVector<SmallVector<unsigned, 4>, 64> Adj;
  SmallVector<unsigned, 64> InDeg;
};

struct B2BStageContext {
  const DDGB2BMelder &Melder;
  BasicBlock *LeftBB;
  BasicBlock *RightBB;
  BasicBlock *MergeBB;
  bool IsCanonicalDiamond;
  const BlockDDG &DDGL;
  const BlockDDG &DDGR;
  const DataLayout &DL;
  const DARMCostModel &CM;
  const GPUDivergenceAnalysis *GPUDA;
  const SmallPtrSetImpl<const BasicBlock *> &FreshDivergentBBs;
  double NMerged;
  double MergeMult;
  double SpecLCount;
  double SpecRCount;
  double SpecLMult;
  double SpecRMult;
  double OuterBrCredit;
  double OuterBrNorm;
  int PeakVGPROrig;

  double getPairBenefit(const Instruction *L, const Instruction *R) const {
    return std::min(Melder.getInstructionBenefit(L),
                    Melder.getInstructionBenefit(R));
  }

  double getSigma(const Value *A, const Value *B) const {
    return CM.getSelectCost(A, B, DL);
  }
};

struct SchedLiveTracker {
  const BlockDDG &DDGL;
  const BlockDDG &DDGR;
  const DataLayout &DL;
  unsigned NL;
  unsigned NR;
  SmallVector<unsigned, 32> LiveRemUsesL;
  SmallVector<unsigned, 32> LiveRemUsesR;
  SmallVector<bool, 32> CountedL;
  SmallVector<bool, 32> CountedR;
  int CurVGPR = 0;
  int LocalRegHeadroom = 16;

  SchedLiveTracker(const B2BStageContext &Ctx)
      : DDGL(Ctx.DDGL), DDGR(Ctx.DDGR), DL(Ctx.DL),
        NL(Ctx.DDGL.Insts.size()), NR(Ctx.DDGR.Insts.size()),
        LiveRemUsesL(Ctx.DDGL.TotalUseCount),
        LiveRemUsesR(Ctx.DDGR.TotalUseCount),
        CountedL(NL, false), CountedR(NR, false),
        LocalRegHeadroom(std::max(Ctx.PeakVGPROrig + 12, 16)) {}

  void updateOnEmit(unsigned Idx, bool IsLeft, bool CountProduced) {
    const BlockDDG &DDG = IsLeft ? DDGL : DDGR;
    auto &Rem = IsLeft ? LiveRemUsesL : LiveRemUsesR;
    auto &Counted = IsLeft ? CountedL : CountedR;
    Instruction *I = DDG.Insts[Idx];
    if (CountProduced && Rem[Idx] > 0) {
      CurVGPR += DDGB2BMelder::getVGPRSlots(I->getType(), DL);
      Counted[Idx] = true;
    }
    for (Use &Op : I->operands()) {
      if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
        auto It = DDG.InstToIdx.find(OpI);
        if (It != DDG.InstToIdx.end()) {
          unsigned PIdx = It->second;
          if (Rem[PIdx] > 0 && --Rem[PIdx] == 0 && Counted[PIdx]) {
            Counted[PIdx] = false;
            CurVGPR = std::max(
                0, CurVGPR - DDGB2BMelder::getVGPRSlots(OpI->getType(), DL));
          }
        }
      }
    }
  }

  int estimateNodeVGPRDelta(const ContractNode &CN) const {
    int Produced = 0, Killed = 0;
    auto scanSide = [&](const BlockDDG &DDG,
                        const SmallVectorImpl<unsigned> &Rem,
                        const SmallVectorImpl<bool> &Counted, unsigned Idx) {
      for (Use &Op : DDG.Insts[Idx]->operands()) {
        if (auto *OpI = dyn_cast<Instruction>(Op.get())) {
          auto It = DDG.InstToIdx.find(OpI);
          if (It != DDG.InstToIdx.end() && Rem[It->second] == 1 &&
              Counted[It->second])
            Killed += DDGB2BMelder::getVGPRSlots(OpI->getType(), DL);
        }
      }
    };
    if (CN.Kind == ContractNode::CK_MERGE) {
      if (LiveRemUsesL[CN.IL] > 0 || LiveRemUsesR[CN.IR] > 0)
        Produced += DDGB2BMelder::getVGPRSlots(DDGL.Insts[CN.IL]->getType(), DL);
      scanSide(DDGL, LiveRemUsesL, CountedL, CN.IL);
      scanSide(DDGR, LiveRemUsesR, CountedR, CN.IR);
    } else if (CN.Kind == ContractNode::CK_LEFT) {
      if (LiveRemUsesL[CN.IL] > 0)
        Produced += DDGB2BMelder::getVGPRSlots(DDGL.Insts[CN.IL]->getType(), DL);
      scanSide(DDGL, LiveRemUsesL, CountedL, CN.IL);
    } else {
      if (LiveRemUsesR[CN.IR] > 0)
        Produced += DDGB2BMelder::getVGPRSlots(DDGR.Insts[CN.IR]->getType(), DL);
      scanSide(DDGR, LiveRemUsesR, CountedR, CN.IR);
    }
    return Produced - Killed;
  }

  double nodeNormPos(const ContractNode &CN) const {
    double InvL = 1.0 / static_cast<double>(std::max(1u, NL));
    double InvR = 1.0 / static_cast<double>(std::max(1u, NR));
    if (CN.Kind == ContractNode::CK_MERGE)
      return std::min(CN.IL * InvL, CN.IR * InvR);
    return (CN.Kind == ContractNode::CK_LEFT) ? (CN.IL * InvL) : (CN.IR * InvR);
  }
};

static darm_stage1::Stage1Instance
buildB2BStage1Instance(const B2BStageContext &Ctx, unsigned &OutCompatPairCount) {
  DenseSet<PairKey> MergePhiSeedSet;
  DenseSet<darm_qap::ValPair> FreeExtSelects;
  if (Ctx.IsCanonicalDiamond && Ctx.MergeBB) {
    for (PHINode &PN : Ctx.MergeBB->phis()) {
      int IdxInL = PN.getBasicBlockIndex(Ctx.LeftBB);
      int IdxInR = PN.getBasicBlockIndex(Ctx.RightBB);
      if (IdxInL < 0 || IdxInR < 0)
        continue;
      Value *ValL = PN.getIncomingValue(IdxInL);
      Value *ValR = PN.getIncomingValue(IdxInR);
      auto *InstL = dyn_cast<Instruction>(ValL);
      auto *InstR = dyn_cast<Instruction>(ValR);
      bool InL = (InstL && InstL->getParent() == Ctx.LeftBB);
      bool InR = (InstR && InstR->getParent() == Ctx.RightBB);
      if (InL && InR && DDGB2BMelder::canMatchInstructions(InstL, InstR)) {
        MergePhiSeedSet.insert(
            {Ctx.DDGL.InstToIdx.lookup(InstL), Ctx.DDGR.InstToIdx.lookup(InstR)});
      } else if (!InL && !InR && ValL != ValR && !isa<UndefValue>(ValL) &&
                 !isa<UndefValue>(ValR)) {
        FreeExtSelects.insert({ValL, ValR});
      }
    }
  }

  OutCompatPairCount = 0;
  darm_stage1::Stage1Instance S1Inst = darm_qap::buildStage1Instance(
      Ctx.LeftBB, Ctx.RightBB, Ctx.DDGL, Ctx.DDGR, MergePhiSeedSet,
      FreeExtSelects, Ctx.MergeMult, Ctx.SpecLMult, Ctx.SpecRMult,
      [](Instruction *U, Instruction *V) {
        return DDGB2BMelder::canMatchInstructions(U, V);
      },
      [](const Instruction *I) { return isCommutativeBinOp(I); },
      [&](const Instruction *I) { return Ctx.Melder.getInstructionBenefit(I); },
      [](const Instruction *, const Instruction *) { return 0.0; },
      [&](const Instruction *I) { return Ctx.Melder.canSafelySpeculate(I); },
      [&](const Value *A, const Value *B) { return Ctx.getSigma(A, B); },
      &OutCompatPairCount);
  S1Inst.NMergedScale = Ctx.NMerged;
  for (const Instruction *I : Ctx.DDGL.Insts)
    S1Inst.GuardScoresL.push_back(Ctx.CM.guardInstructionScore(*I));
  for (const Instruction *I : Ctx.DDGR.Insts)
    S1Inst.GuardScoresR.push_back(Ctx.CM.guardInstructionScore(*I));

  // Account for canonical-diamond exit-PHI external selects (UnmodeledExitSel)
  // directly inside Stage1Instance so Stage-1 ObjFull matches Stage-2 NetGain
  // via DARMCostModel::evaluate() with zero offset.
  if (Ctx.IsCanonicalDiamond && Ctx.MergeBB) {
    DenseSet<std::pair<const Value *, const Value *>> SeenUnm;
    for (PHINode &PN : Ctx.MergeBB->phis()) {
      int IdxL = PN.getBasicBlockIndex(Ctx.LeftBB);
      int IdxR = PN.getBasicBlockIndex(Ctx.RightBB);
      if (IdxL < 0 || IdxR < 0)
        continue;
      Value *VL = PN.getIncomingValue(IdxL);
      Value *VR = PN.getIncomingValue(IdxR);
      if (VL == VR || isa<UndefValue>(VL) || isa<UndefValue>(VR))
        continue;
      auto *IL = dyn_cast<Instruction>(VL);
      auto *IR = dyn_cast<Instruction>(VR);
      bool InSeed =
          (IL && IR && IL->getParent() == Ctx.LeftBB &&
           IR->getParent() == Ctx.RightBB &&
           MergePhiSeedSet.count({Ctx.DDGL.InstToIdx.lookup(IL),
                                  Ctx.DDGR.InstToIdx.lookup(IR)}));
      if (!InSeed && SeenUnm.insert({VL, VR}).second)
        S1Inst.UnmodeledExitSel += Ctx.getSigma(VL, VR);
    }
  }
  return S1Inst;
}

static void solveB2BStage1Matching(
    const B2BStageContext &Ctx, const darm_stage1::Stage1Instance &S1Inst,
    unsigned CompatPairCount, bool SilentDryRun,
    DDGPassState *PassState, darm_qap::Stage1MatchResult &OutQAPRes,
    DirectILPPlan &OutDirectPlan) {
  if (S1Inst.Cands.empty())
    return;
  const auto ProfT0 = std::chrono::steady_clock::now();

  const bool UseILP = UseBuiltinILP && darm_stage1::isBuiltinHiGHSAvailable();
  const darm_stage1::FullILPStage1Solver ILPSolver;
  const darm_stage1::LagFlowStage1Solver LagSolver;
  const darm_stage1::Stage1Solver &Solver =
      UseILP ? static_cast<const darm_stage1::Stage1Solver &>(ILPSolver)
             : static_cast<const darm_stage1::Stage1Solver &>(LagSolver);

  darm_stage1::FullILPConfig ICfg;
  ICfg.IsCanonicalDiamond = Ctx.IsCanonicalDiamond;
  ICfg.CostSplit1Way = Ctx.CM.CostSplit1Way;
  ICfg.CostSplit2Way = Ctx.CM.CostSplit2Way;
  ICfg.RetainedExtra1Way = Ctx.CM.CostRetainedSplit1Way - ICfg.CostSplit1Way;
  ICfg.RetainedExtra2Way = Ctx.CM.CostRetainedSplit2Way - ICfg.CostSplit2Way;
  ICfg.OuterBranchCredit = Ctx.OuterBrNorm;
  ICfg.MaxBranchSplits = Ctx.CM.MaxBranchSplitsPerBlock;
  ICfg.LagMaxIters = Ctx.CM.LagrangianMaxIters;
  ICfg.MaxMipNodes = ILPMaxNodes.getValue();
  ICfg.SafetyTimeoutSec = std::max(600.0, ILPTimeLimit.getValue());
  ICfg.MaxCompatPairs = ILPMaxCands.getValue();
  ICfg.SkipStep0 = ILPSkipStep0.getValue();
  ICfg.AuditStats = ILPAuditStats.getValue();

  std::string HashHex;
  bool WasCached = false;
  darm_stage1::FullILPResult Res;

  {
    HashHex = darm_stage1::computeStage1StructuralHash(
        S1Inst, Ctx.IsCanonicalDiamond);
    std::string CacheKey =
        HashHex + "|" + (UseILP ? "1" : "0") + "|" +
        (Ctx.IsCanonicalDiamond ? "1" : "0") + "|" +
        std::to_string(static_cast<int64_t>(
            std::llround(S1Inst.UnmodeledExitSel * 1000.0))) +
        "|" +
        std::to_string(
            static_cast<int64_t>(std::llround(Ctx.OuterBrNorm * 10000.0))) +
        "|" +
        std::to_string(
            static_cast<int64_t>(std::llround(Ctx.NMerged * 100.0))) +
        "|" + std::to_string(ILPMaxLpIters.getValue()) + "|" +
        std::to_string(ILPMaxNodes.getValue()) + "|" +
        (ICfg.SkipStep0 ? "1" : "0");

    if (PassState) {
      auto ItC = PassState->ILPCache.find(CacheKey);
      if (ItC != PassState->ILPCache.end()) {
        Res = ItC->second;
        WasCached = true;
        darm_stage1::gDARMProf.Stage1CacheHits++;
      }
    }
    if (!WasCached) {
      bool UsedPrefetch = false;
      if (PassState) {
        auto ItP = PassState->PrefetchCache.find(CacheKey);
        if (ItP != PassState->PrefetchCache.end()) {
          const int64_t FnCap = ILPFnMaxLpIters.getValue();
          const int64_t BlkCap = ILPMaxLpIters.getValue();
          bool BudgetMatch =
              (!UseILP || FnCap <= 0 ||
               (BlkCap > 0 && PassState->FnILPLpItersUsed < FnCap &&
                (FnCap - PassState->FnILPLpItersUsed) >= BlkCap));
          if (BudgetMatch) {
            Res = std::move(ItP->second);
            PassState->PrefetchCache.erase(ItP);
            UsedPrefetch = true;
            darm_stage1::gDARMProf.Stage1SolveCalls++;
            if (UseILP)
              PassState->FnILPLpItersUsed += Res.LpIters;
            if (ICfg.AuditStats && !Res.AuditLine.empty())
              llvm::errs() << Res.AuditLine;
          }
        }
      }
      if (UsedPrefetch) {
        // Already solved in deterministic parallel batch with identical MaxLpIters
      } else if (!UseILP) {
        darm_stage1::gDARMProf.Stage1SolveCalls++;
        const auto SolT0 = std::chrono::steady_clock::now();
        Res = LagSolver.solve(S1Inst, CompatPairCount, ICfg);
        darm_stage1::gDARMProf.Stage1SolveMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - SolT0).count();
      } else {
        int64_t LocalFallbackUsed = 0;
        int64_t &FnUsed =
            PassState ? PassState->FnILPLpItersUsed : LocalFallbackUsed;
        const int64_t FnCap = ILPFnMaxLpIters.getValue();
        if (FnCap > 0 && FnUsed >= FnCap) {
          Res = LagSolver.solve(S1Inst, CompatPairCount, ICfg);
          Res.Certified = false;
          Res.FallbackLag = true;
          Res.Status = "FallbackLag(fn_budget)";
          Res.LimitHit = "fn_budget";
          if (ICfg.AuditStats) {
            llvm::errs() << "ILP_AUDIT fn=" << S1Inst.Fn
                         << " status=FallbackLag(fn_budget) keff_full=0 keff=0"
                         << " stage2=0 step1_obj=0.0000 obj="
                         << llvm::format("%.4f", Res.ObjFull)
                         << " h=0 n1=0 n2=0 nodes=0 lp=0 ms=0.000\n";
          }
        } else {
          int64_t BlkCap = ILPMaxLpIters.getValue();
          if (FnCap > 0) {
            int64_t FnRem = std::max<int64_t>(1, FnCap - FnUsed);
            ICfg.MaxLpIters = (BlkCap > 0) ? std::min(BlkCap, FnRem) : FnRem;
          } else {
            ICfg.MaxLpIters = BlkCap;
          }
          darm_stage1::gDARMProf.Stage1SolveCalls++;
          const auto SolT0 = std::chrono::steady_clock::now();
          Res = Solver.solve(S1Inst, CompatPairCount, ICfg);
          darm_stage1::gDARMProf.Stage1SolveMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - SolT0).count();
          FnUsed += Res.LpIters;
          if (FnCap > 0 && Res.LimitHit == "lp_iters" && FnUsed >= FnCap &&
              (BlkCap <= 0 || Res.LpIters < BlkCap)) {
            Res.LimitHit = "fn_budget";
            if (Res.FallbackLag)
              Res.Status = "FallbackLag(fn_budget)";
          }
        }
      }
      if (PassState)
        PassState->ILPCache.emplace(CacheKey, Res);
    }

    if (!SilentDryRun && Res.LimitHit == "time_limit") {
      bool SkippedHiGHS =
          (Res.LimitHit == "max_cands" || Res.LimitHit == "fn_budget" ||
           Res.LimitHit == "no_highs");
      double TLRatio =
          (!SkippedHiGHS && ILPTimeLimit.getValue() > 0.0)
              ? (Res.SolveMs / (ILPTimeLimit.getValue() * 1000.0))
              : 0.0;
      errs() << "ILP_SOLVE hash=" << HashHex << " fn=" << S1Inst.Fn
             << " L=" << S1Inst.L << " R=" << S1Inst.R
             << " NL=" << Ctx.DDGL.Insts.size()
             << " NR=" << Ctx.DDGR.Insts.size() << " status=" << Res.Status
             << " certified=" << (Res.Certified ? 1 : 0)
             << " obj=" << format("%.6f", Res.ObjFull)
             << " dual=" << format("%.6f", Res.DualBound)
             << " gap_pct=" << format("%.4f", Res.GapPct)
             << " nodes=" << Res.MipNodes << " lp_iters=" << Res.LpIters
             << " ms=" << format("%.2f", Res.SolveMs)
             << " tl_ratio=" << format("%.4f", TLRatio)
             << " limit=" << Res.LimitHit
             << " fallback_lag=" << (Res.FallbackLag ? 1 : 0)
             << " cached=" << (WasCached ? 1 : 0) << "\n";
    }
  }

  if (Res.Valid && !Res.FallbackLag) {
    OutDirectPlan.Valid = true;
    for (size_t I = 0; I < Res.Pairs.size(); ++I) {
      unsigned UU = Res.Pairs[I].first;
      unsigned VV = Res.Pairs[I].second;
      OutQAPRes.Matching.push_back({UU, VV});
      OutDirectPlan.PairSwap[{UU, VV}] = (Res.PairSwap[I] != 0);
    }
    OutDirectPlan.GL.assign(Res.GL.begin(), Res.GL.end());
    OutDirectPlan.GR.assign(Res.GR.begin(), Res.GR.end());
    OutDirectPlan.HL.assign(Res.HL.begin(), Res.HL.end());
    OutDirectPlan.HR.assign(Res.HR.begin(), Res.HR.end());
    OutQAPRes.QAPObjective = Res.ObjFull;
    OutQAPRes.AcyclicComponents = OutQAPRes.Matching.size();
  } else if (Res.Valid && Res.FallbackLag) {
    for (const auto &P : Res.Pairs)
      OutQAPRes.Matching.push_back({P.first, P.second});
    OutQAPRes.QAPObjective = Res.ObjFull;
    OutQAPRes.AcyclicComponents = OutQAPRes.Matching.size();
  }
}

static ContractedDAG
buildContractedDAG(const BlockDDG &DDGL, const BlockDDG &DDGR,
                   const darm_qap::Stage1MatchResult &Stage1M) {
  unsigned NL = DDGL.Insts.size();
  unsigned NR = DDGR.Insts.size();
  ContractedDAG DAG;
  DAG.NodeOfL.assign(NL, -1);
  DAG.NodeOfR.assign(NR, -1);
  DAG.Nodes.reserve(NL + NR - Stage1M.Matching.size());

  for (const auto &P : Stage1M.Matching) {
    int Id = static_cast<int>(DAG.Nodes.size());
    DAG.Nodes.push_back({ContractNode::CK_MERGE, P.first, P.second});
    DAG.NodeOfL[P.first] = Id;
    DAG.NodeOfR[P.second] = Id;
  }
  for (unsigned IL = 0; IL < NL; ++IL) {
    if (DAG.NodeOfL[IL] < 0) {
      DAG.NodeOfL[IL] = static_cast<int>(DAG.Nodes.size());
      DAG.Nodes.push_back({ContractNode::CK_LEFT, IL, 0});
    }
  }
  for (unsigned IR = 0; IR < NR; ++IR) {
    if (DAG.NodeOfR[IR] < 0) {
      DAG.NodeOfR[IR] = static_cast<int>(DAG.Nodes.size());
      DAG.Nodes.push_back({ContractNode::CK_RIGHT, 0, IR});
    }
  }

  unsigned NumCN = DAG.Nodes.size();
  DAG.Adj.resize(NumCN);
  DAG.InDeg.assign(NumCN, 0);
  DenseSet<std::pair<unsigned, unsigned>> CEdges;
  auto addCEdge = [&](int From, int To) {
    if (From >= 0 && To >= 0 && From != To &&
        CEdges.insert({static_cast<unsigned>(From), static_cast<unsigned>(To)})
            .second) {
      DAG.Adj[From].push_back(static_cast<unsigned>(To));
      DAG.InDeg[To]++;
    }
  };
  for (unsigned IL = 0; IL < NL; ++IL)
    for (unsigned Succ : DDGL.Succs[IL])
      addCEdge(DAG.NodeOfL[IL], DAG.NodeOfL[Succ]);
  for (unsigned IR = 0; IR < NR; ++IR)
    for (unsigned Succ : DDGR.Succs[IR])
      addCEdge(DAG.NodeOfR[IR], DAG.NodeOfR[Succ]);
  return DAG;
}

static void sinkExclusiveSpecs(const BlockDDG &DDGL, const BlockDDG &DDGR,
                               SmallVectorImpl<B2BSegment> &Segs,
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
            unsigned IdxL = DDGL.InstToIdx.lookup(St.LeftI);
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
            unsigned IdxR = DDGR.InstToIdx.lookup(St.RightI);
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
}

static void normalizeSegments(SmallVectorImpl<B2BSegment> &Segs) {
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
}

static void scheduleILPDirect(const B2BStageContext &Ctx,
                              const ContractedDAG &DAG,
                              const DirectILPPlan &DirectPlan,
                              SchedLiveTracker &Live, B2BPlan &Plan) {
  unsigned NL = Ctx.DDGL.Insts.size();
  unsigned NR = Ctx.DDGR.Insts.size();
  unsigned NumCN = DAG.Nodes.size();

  unsigned MaxLevel = 0;
  for (unsigned U = 0; U < NL; ++U)
    MaxLevel = std::max(MaxLevel, DirectPlan.HL[U]);
  for (unsigned V = 0; V < NR; ++V)
    MaxLevel = std::max(MaxLevel, DirectPlan.HR[V]);

  SmallVector<uint8_t, 64> NodeG(NumCN, 0);
  SmallVector<unsigned, 64> NodeH(NumCN, 0);
  for (unsigned Id = 0; Id < NumCN; ++Id) {
    const ContractNode &CN = DAG.Nodes[Id];
    if (CN.Kind == ContractNode::CK_MERGE) {
      NodeG[Id] = 0;
      NodeH[Id] = DirectPlan.HL[CN.IL];
      assert(DirectPlan.HL[CN.IL] == DirectPlan.HR[CN.IR] &&
             "ILP L2 violation: merged pair has mismatched layer h");
    } else if (CN.Kind == ContractNode::CK_LEFT) {
      NodeG[Id] = DirectPlan.GL[CN.IL];
      NodeH[Id] = DirectPlan.HL[CN.IL];
    } else {
      NodeG[Id] = DirectPlan.GR[CN.IR];
      NodeH[Id] = DirectPlan.HR[CN.IR];
    }
  }

#ifndef NDEBUG
  for (unsigned A = 0; A < NumCN; ++A) {
    for (unsigned B : DAG.Adj[A]) {
      assert((NodeH[A] < NodeH[B] ||
              (NodeH[A] == NodeH[B] && NodeG[A] <= NodeG[B])) &&
             "ILP plan violates (h,g) lexicographic topological order!");
    }
  }
#endif

  for (unsigned K = 0; K <= MaxLevel; ++K) {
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
        for (unsigned B : DAG.Adj[A]) {
          auto It = LocalInDeg.find(B);
          if (It != LocalInDeg.end())
            It->second++;
        }
      SmallVector<unsigned, 32> SlotReady;
      for (unsigned Id : SlotNodes)
        if (LocalInDeg[Id] == 0)
          SlotReady.push_back(Id);

      auto slotKey = [&](unsigned Id) -> std::tuple<unsigned, unsigned, unsigned> {
        const ContractNode &CN = DAG.Nodes[Id];
        if (CN.Kind == ContractNode::CK_MERGE)
          return {std::min(CN.IL, CN.IR), 0u, CN.IL};
        if (CN.Kind == ContractNode::CK_LEFT)
          return {CN.IL, 1u, CN.IL};
        return {CN.IR, 2u, CN.IR};
      };

      B2BSegment SharedSeg;
      SharedSeg.IsBranch = false;
      unsigned EmittedInSlot = 0;
      (void)EmittedInSlot;
      while (!SlotReady.empty()) {
        bool HighReg = (Live.CurVGPR >= Live.LocalRegHeadroom);
        int BestPos = -1;
        double BestPosNorm = 1e9;
        int BestReg = std::numeric_limits<int>::max();
        bool BestMerge = false;
        for (unsigned Pos = 0; Pos < SlotReady.size(); ++Pos) {
          unsigned Id = SlotReady[Pos];
          const ContractNode &CN = DAG.Nodes[Id];
          double NP = Live.nodeNormPos(CN);
          int RegD = Live.estimateNodeVGPRDelta(CN);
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

        const ContractNode &CN = DAG.Nodes[CId];
        if (CN.Kind == ContractNode::CK_MERGE) {
          Live.updateOnEmit(CN.IL, true, /*CountProduced=*/true);
          Live.updateOnEmit(CN.IR, false, /*CountProduced=*/false);
          bool SwapOps = DirectPlan.PairSwap.lookup({CN.IL, CN.IR});
          B2BStep St{B2BStep::MERGE, Ctx.DDGL.Insts[CN.IL],
                     Ctx.DDGR.Insts[CN.IR], SwapOps};
          Plan.Steps.push_back(St);
          SharedSeg.SharedSteps.push_back(St);
        } else if (CN.Kind == ContractNode::CK_LEFT) {
          Live.updateOnEmit(CN.IL, true, /*CountProduced=*/true);
          B2BStep St{B2BStep::SPECULATE_L, Ctx.DDGL.Insts[CN.IL], nullptr,
                     false};
          Plan.Steps.push_back(St);
          SharedSeg.SharedSteps.push_back(St);
        } else {
          Live.updateOnEmit(CN.IR, false, /*CountProduced=*/true);
          B2BStep St{B2BStep::SPECULATE_R, nullptr, Ctx.DDGR.Insts[CN.IR],
                     false};
          Plan.Steps.push_back(St);
          SharedSeg.SharedSteps.push_back(St);
        }

        for (unsigned Succ : DAG.Adj[CId]) {
          auto It = LocalInDeg.find(Succ);
          if (It != LocalInDeg.end() && --It->second == 0)
            SlotReady.push_back(Succ);
        }
      }
      assert(EmittedInSlot == SlotNodes.size() &&
             "Cycle detected inside ILP SHARED layer slot!");
      Plan.Segments.push_back(std::move(SharedSeg));
    }

    B2BSegment BrSeg;
    BrSeg.IsBranch = true;
    for (unsigned U = 0; U < NL; ++U) {
      if (DirectPlan.GL[U] == 1 && DirectPlan.HL[U] == K) {
        Live.updateOnEmit(U, true, /*CountProduced=*/true);
        BrSeg.BranchLeftInsts.push_back(Ctx.DDGL.Insts[U]);
        Plan.Steps.push_back(
            {B2BStep::BRANCH_L, Ctx.DDGL.Insts[U], nullptr, false});
      }
    }
    for (unsigned V = 0; V < NR; ++V) {
      if (DirectPlan.GR[V] == 1 && DirectPlan.HR[V] == K) {
        Live.updateOnEmit(V, false, /*CountProduced=*/true);
        BrSeg.BranchRightInsts.push_back(Ctx.DDGR.Insts[V]);
        Plan.Steps.push_back(
            {B2BStep::BRANCH_R, nullptr, Ctx.DDGR.Insts[V], false});
      }
    }
    if (!BrSeg.BranchLeftInsts.empty() || !BrSeg.BranchRightInsts.empty())
      Plan.Segments.push_back(std::move(BrSeg));
  }

  sinkExclusiveSpecs(Ctx.DDGL, Ctx.DDGR, Plan.Segments,
                     /*SinkNonTrailing=*/false);
  sinkExclusiveSpecs(Ctx.DDGL, Ctx.DDGR, Plan.Segments,
                     /*SinkNonTrailing=*/true);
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
}

static void scheduleStage2Default(const B2BStageContext &Ctx,
                                  ContractedDAG &DAG, SchedLiveTracker &Live,
                                  B2BPlan &Plan) {
  unsigned NL = Ctx.DDGL.Insts.size();
  unsigned NR = Ctx.DDGR.Insts.size();
  unsigned NumCN = DAG.Nodes.size();
  SmallVector<bool, 32> InBranchL(NL, false), InBranchR(NR, false);

  auto dependsOnBranchVal = [&](unsigned Idx, bool IsLeft) -> bool {
    const BlockDDG &DDG = IsLeft ? Ctx.DDGL : Ctx.DDGR;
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
      return !Ctx.Melder.canSafelySpeculate(Ctx.DDGL.Insts[CN.IL]) ||
             dependsOnBranchVal(CN.IL, true);
    return !Ctx.Melder.canSafelySpeculate(Ctx.DDGR.Insts[CN.IR]) ||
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
    return Ctx.getSigma(OpL, OpR);
  };

  SmallVector<unsigned, 32> Ready;
  for (unsigned N = 0; N < NumCN; ++N)
    if (DAG.InDeg[N] == 0)
      Ready.push_back(N);

  bool InBranchSeg = false;
  while (!Ready.empty()) {
    int BestShared = -1, BestBranch = -1;
    double BestSharedPos = 1e9, BestBranchPos = 1e9;
    int BestSharedReg = std::numeric_limits<int>::max();
    bool BestSharedMerge = false;
    bool HighReg = (Live.CurVGPR >= Live.LocalRegHeadroom);

    for (unsigned Pos = 0; Pos < Ready.size(); ++Pos) {
      const ContractNode &CN = DAG.Nodes[Ready[Pos]];
      double NP = Live.nodeNormPos(CN);
      if (isBranchNode(CN)) {
        if (BestBranch < 0 || NP < BestBranchPos) {
          BestBranch = static_cast<int>(Pos);
          BestBranchPos = NP;
        }
      } else {
        int RegD = Live.estimateNodeVGPRDelta(CN);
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
    const ContractNode &CN = DAG.Nodes[CId];

    if (CN.Kind == ContractNode::CK_MERGE) {
      Instruction *U = Ctx.DDGL.Insts[CN.IL];
      Instruction *V = Ctx.DDGR.Insts[CN.IR];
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

      Live.updateOnEmit(CN.IL, true, /*CountProduced=*/true);
      Live.updateOnEmit(CN.IR, false, /*CountProduced=*/false);
      int Mid = NextSimId++;
      SimValIdL[U] = Mid;
      SimValIdR[V] = Mid;
      Plan.Steps.push_back({B2BStep::MERGE, U, V, SwapOps});
    } else if (CN.Kind == ContractNode::CK_LEFT) {
      Instruction *U = Ctx.DDGL.Insts[CN.IL];
      Live.updateOnEmit(CN.IL, true, /*CountProduced=*/true);
      SimValIdL[U] = NextSimId++;
      if (InBranchSeg) {
        InBranchL[CN.IL] = true;
        Plan.Steps.push_back({B2BStep::BRANCH_L, U, nullptr, false});
      } else {
        Plan.Steps.push_back({B2BStep::SPECULATE_L, U, nullptr, false});
      }
    } else {
      Instruction *V = Ctx.DDGR.Insts[CN.IR];
      Live.updateOnEmit(CN.IR, false, /*CountProduced=*/true);
      SimValIdR[V] = NextSimId++;
      if (InBranchSeg) {
        InBranchR[CN.IR] = true;
        Plan.Steps.push_back({B2BStep::BRANCH_R, nullptr, V, false});
      } else {
        Plan.Steps.push_back({B2BStep::SPECULATE_R, nullptr, V, false});
      }
    }

    for (unsigned Succ : DAG.Adj[CId])
      if (--DAG.InDeg[Succ] == 0)
        Ready.push_back(Succ);
  }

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

  sinkExclusiveSpecs(Ctx.DDGL, Ctx.DDGR, Plan.Segments,
                     /*SinkNonTrailing=*/false);
  normalizeSegments(Plan.Segments);
}

static bool coalesceBranchSegments(const B2BStageContext &Ctx,
                                   SmallVectorImpl<B2BSegment> &Segs,
                                   SmallVectorImpl<B2BSegment> &OutOrigSegs) {
  if (!Ctx.CM.EnableBranchCoalescing)
    return false;

  OutOrigSegs.assign(Segs.begin(), Segs.end());
  sinkExclusiveSpecs(Ctx.DDGL, Ctx.DDGR, Segs, /*SinkNonTrailing=*/true);
  normalizeSegments(Segs);

  bool TriedBranchCoalescing = false;
  bool Changed = true;
  while (Changed) {
    Changed = false;
    for (unsigned S = 0; S + 2 < Segs.size(); ++S) {
      if (!Segs[S].IsBranch || Segs[S + 1].IsBranch || !Segs[S + 2].IsBranch)
        continue;

      const auto &SegA = Segs[S];
      const auto &SegM = Segs[S + 1];
      const auto &SegB = Segs[S + 2];

      DenseSet<unsigned> AL, AR, BL, BR;
      for (Instruction *U : SegA.BranchLeftInsts)
        AL.insert(Ctx.DDGL.InstToIdx.lookup(U));
      for (Instruction *V : SegA.BranchRightInsts)
        AR.insert(Ctx.DDGR.InstToIdx.lookup(V));
      for (Instruction *U : SegB.BranchLeftInsts)
        BL.insert(Ctx.DDGL.InstToIdx.lookup(U));
      for (Instruction *V : SegB.BranchRightInsts)
        BR.insert(Ctx.DDGR.InstToIdx.lookup(V));

      unsigned NM = SegM.SharedSteps.size();
      DenseMap<unsigned, unsigned> StepOfL, StepOfR;
      StepOfL.reserve(NM);
      StepOfR.reserve(NM);
      for (unsigned K = 0; K < NM; ++K) {
        const auto &St = SegM.SharedSteps[K];
        if (St.LeftI)
          StepOfL[Ctx.DDGL.InstToIdx.lookup(St.LeftI)] = K;
        if (St.RightI)
          StepOfR[Ctx.DDGR.InstToIdx.lookup(St.RightI)] = K;
      }

      SmallVector<bool, 32> DepOnA(NM, false);
      SmallVector<unsigned, 32> Q;
      for (unsigned U : AL)
        for (unsigned Succ : Ctx.DDGL.Succs[U]) {
          auto It = StepOfL.find(Succ);
          if (It != StepOfL.end() && !DepOnA[It->second]) {
            DepOnA[It->second] = true;
            Q.push_back(It->second);
          }
        }
      for (unsigned V : AR)
        for (unsigned Succ : Ctx.DDGR.Succs[V]) {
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
          for (unsigned Succ : Ctx.DDGL.Succs[Ctx.DDGL.InstToIdx.lookup(St.LeftI)]) {
            auto It = StepOfL.find(Succ);
            if (It != StepOfL.end() && !DepOnA[It->second]) {
              DepOnA[It->second] = true;
              Q.push_back(It->second);
            }
          }
        }
        if (St.RightI) {
          for (unsigned Succ : Ctx.DDGR.Succs[Ctx.DDGR.InstToIdx.lookup(St.RightI)]) {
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
          for (unsigned Succ : Ctx.DDGL.Succs[Ctx.DDGL.InstToIdx.lookup(St.LeftI)])
            if (BL.count(Succ))
              Blocked = true;
        }
        if (St.RightI) {
          for (unsigned Succ : Ctx.DDGR.Succs[Ctx.DDGR.InstToIdx.lookup(St.RightI)])
            if (BR.count(Succ))
              Blocked = true;
        }
      }
      if (Blocked)
        continue;

      SmallVector<bool, 32> AncOfB(NM, false);
      for (unsigned U : BL)
        for (unsigned Pred : Ctx.DDGL.Preds[U]) {
          auto It = StepOfL.find(Pred);
          if (It != StepOfL.end() && !AncOfB[It->second]) {
            AncOfB[It->second] = true;
            Q.push_back(It->second);
          }
        }
      for (unsigned V : BR)
        for (unsigned Pred : Ctx.DDGR.Preds[V]) {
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
          for (unsigned Pred : Ctx.DDGL.Preds[Ctx.DDGL.InstToIdx.lookup(St.LeftI)]) {
            auto It = StepOfL.find(Pred);
            if (It != StepOfL.end() && !AncOfB[It->second]) {
              AncOfB[It->second] = true;
              Q.push_back(It->second);
            }
          }
        }
        if (St.RightI) {
          for (unsigned Pred : Ctx.DDGR.Preds[Ctx.DDGR.InstToIdx.lookup(St.RightI)]) {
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
        NewSegs.push_back(std::move(Segs[I]));
      if (!BeforeShared.SharedSteps.empty())
        NewSegs.push_back(std::move(BeforeShared));
      NewSegs.push_back(std::move(MergedBr));
      if (!AfterShared.SharedSteps.empty())
        NewSegs.push_back(std::move(AfterShared));
      for (unsigned I = S + 3; I < Segs.size(); ++I)
        NewSegs.push_back(std::move(Segs[I]));

      Segs.assign(NewSegs.begin(), NewSegs.end());
      normalizeSegments(Segs);
      sinkExclusiveSpecs(Ctx.DDGL, Ctx.DDGR, Segs, /*SinkNonTrailing=*/true);
      normalizeSegments(Segs);
      TriedBranchCoalescing = true;
      Changed = true;
      break;
    }
  }
  if (!TriedBranchCoalescing && Segs.size() != OutOrigSegs.size())
    TriedBranchCoalescing = true;
  return TriedBranchCoalescing;
}

static B2BCostBreakdown
evaluateSegmentsCost(const B2BStageContext &Ctx,
                     const SmallVectorImpl<B2BSegment> &Segs) {
  B2BCostBreakdown Cost;
  Cost.PeakVGPROrig = Ctx.PeakVGPROrig;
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
    Cost.SelectCost += Ctx.NMerged * Ctx.getSigma(OpL, OpR);
  };

  DenseMap<const Value *, unsigned> RemUses;
  DenseMap<const Value *, const Value *> MergedRep;
  DenseSet<const Value *> LiveVals;
  int CurVGPR = 0;
  int PeakVGPRNew = 0;

  auto isTrackedVGPR = [&](const Value *V) -> bool {
    if (!V || isa<Constant>(V) || isa<BasicBlock>(V) || isa<Function>(V))
      return false;
    if (DDGB2BMelder::getVGPRSlots(V->getType(), Ctx.DL) <= 0)
      return false;
    if (Ctx.GPUDA) {
      auto *VI = dyn_cast<Instruction>(V);
      if ((!VI || !Ctx.FreshDivergentBBs.count(VI->getParent())) &&
          Ctx.GPUDA->isUniform(*V))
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
          if (!OpI || (OpI->getParent() != Ctx.LeftBB &&
                       OpI->getParent() != Ctx.RightBB)) {
            if (LiveVals.insert(V).second)
              CurVGPR += DDGB2BMelder::getVGPRSlots(V->getType(), Ctx.DL);
          }
        }
      }
      if (DDG.ExternalUseCount[Idx] > 0 && isTrackedVGPR(I))
        RemUses[I] += DDG.ExternalUseCount[Idx];
    }
  };
  countBlockUses(Ctx.DDGL);
  countBlockUses(Ctx.DDGR);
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
          CurVGPR -= DDGB2BMelder::getVGPRSlots(V->getType(), Ctx.DL);
      }
    }
  };

  auto produceValue = [&](const Value *V) {
    if (isTrackedVGPR(V) && RemUses.lookup(V) > 0) {
      if (LiveVals.insert(V).second)
        CurVGPR += DDGB2BMelder::getVGPRSlots(V->getType(), Ctx.DL);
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
          Cost.DivBenefit += Ctx.getPairBenefit(U, V);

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
              Ctx.SpecLCount * Ctx.Melder.getInstructionBenefit(St.LeftI);
          FinalIdL[St.LeftI] = FinalNextId++;
          produceValue(St.LeftI);
          consumeOperands(St.LeftI);
        } else {
          Cost.NumSpecR++;
          Cost.SpecCost +=
              Ctx.SpecRCount * Ctx.Melder.getInstructionBenefit(St.RightI);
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
      unsigned GuardScore = 0;
      for (const Instruction *I : Seg.BranchLeftInsts)
        GuardScore += Ctx.CM.guardInstructionScore(*I);
      for (const Instruction *I : Seg.BranchRightInsts)
        GuardScore += Ctx.CM.guardInstructionScore(*I);
      if (HasL || HasR)
        Cost.GuardSegmentCost +=
            Ctx.NMerged * Ctx.CM.guardSegmentCost(GuardScore, HasL && HasR);

      for (Instruction *U : Seg.BranchLeftInsts) {
        if (Ctx.Melder.canSafelySpeculate(U))
          Cost.GuardedSpecSaving +=
              Ctx.SpecLCount * Ctx.Melder.getInstructionBenefit(U);
        FinalIdL[U] = FinalNextId++;
        produceValue(U);
        consumeOperands(U);
      }
      for (Instruction *V : Seg.BranchRightInsts) {
        if (Ctx.Melder.canSafelySpeculate(V))
          Cost.GuardedSpecSaving +=
              Ctx.SpecRCount * Ctx.Melder.getInstructionBenefit(V);
        FinalIdR[V] = FinalNextId++;
        produceValue(V);
        consumeOperands(V);
      }
    }
  }

  if (Ctx.IsCanonicalDiamond && Ctx.MergeBB) {
    for (PHINode &PN : Ctx.MergeBB->phis()) {
      int IdxL = PN.getBasicBlockIndex(Ctx.LeftBB);
      int IdxR = PN.getBasicBlockIndex(Ctx.RightBB);
      if (IdxL >= 0 && IdxR >= 0) {
        chargeSelect(PN.getIncomingValue(IdxL), PN.getIncomingValue(IdxR));
      }
    }
  }

  Cost.IsCanonicalDiamond = Ctx.IsCanonicalDiamond;
  Cost.NMergedCount = Ctx.NMerged;
  Cost.OuterBranchCredit = Ctx.OuterBrCredit;
  double NewSplitCost = Cost.GuardSegmentCost;
  if (Ctx.IsCanonicalDiamond) {
    Cost.SplitCostDelta = NewSplitCost - Ctx.OuterBrCredit;
  } else {
    Cost.SplitCostDelta = NewSplitCost;
  }

  Cost.PeakVGPRNew = PeakVGPRNew;
  return Cost;
}

// Promote heavy single-sided unmatched pure instruction clusters inside SHARED
// segments into guarded BRANCH segments so coherent wavefronts can skip them
// via s_cbranch_execz instead of unconditionally executing hundreds of wasted
// instructions (e.g. inlined FP64 pow/transcendental or polynomial chains).
// Preserves all DDG dependencies within each SHARED segment by assigning each
// unmatched pure instruction to the latest slot before its first dependent
// MERGE in that segment.
static void guardHeavySpeculatedClusters(const B2BStageContext &Ctx,
                                         SmallVectorImpl<B2BSegment> &Segs) {
  auto isHeavyCluster = [&](ArrayRef<Instruction *> Insts) -> bool {
    if (Insts.empty())
      return false;
    unsigned Score = 0;
    double Weight = 0.0;
    for (Instruction *I : Insts) {
      Score += Ctx.CM.guardInstructionScore(*I);
      Weight += Ctx.Melder.getInstructionBenefit(I);
    }
    if (Score < DARMCostModel::GuardSkipThreshold)
      return false;
    double Br1Cost = Ctx.CM.guardSegmentCost(Score, /*TwoWay=*/false);
    // Keep small/medium unmatched ALU speculative; guard only when the cluster
    // payload clearly outweighs a 1-way EXECZ guard (6x margin).
    return Weight >= 6.0 * Br1Cost;
  };

  SmallVector<B2BSegment, 8> Out;
  Out.reserve(Segs.size() + 2);

  auto appendBranchSeg = [&](SmallVectorImpl<Instruction *> &LInsts,
                             SmallVectorImpl<Instruction *> &RInsts,
                             bool FromHeavyGuard) {
    if (LInsts.empty() && RInsts.empty())
      return;
    if (!Out.empty() && Out.back().IsBranch) {
      Out.back().BranchLeftInsts.append(LInsts.begin(), LInsts.end());
      Out.back().BranchRightInsts.append(RInsts.begin(), RInsts.end());
      Out.back().IsHeavySpecGuard |= FromHeavyGuard;
    } else {
      B2BSegment BrSeg;
      BrSeg.IsBranch = true;
      BrSeg.IsHeavySpecGuard = FromHeavyGuard;
      BrSeg.BranchLeftInsts.assign(LInsts.begin(), LInsts.end());
      BrSeg.BranchRightInsts.assign(RInsts.begin(), RInsts.end());
      Out.push_back(std::move(BrSeg));
    }
  };

  for (auto &Seg : Segs) {
    if (Seg.IsBranch) {
      appendBranchSeg(Seg.BranchLeftInsts, Seg.BranchRightInsts,
                      Seg.IsHeavySpecGuard);
      continue;
    }

    const auto &Steps = Seg.SharedSteps;
    const unsigned M = Steps.size();
    SmallVector<unsigned, 16> MergeIndices;
    for (unsigned I = 0; I < M; ++I)
      if (Steps[I].StepKind == B2BStep::MERGE)
        MergeIndices.push_back(I);
    const unsigned K = MergeIndices.size();

    // Compute Latest[step] in [0..K] for each SPECULATE_L and SPECULATE_R step
    // via a reverse topological pass over Steps (which already respects DDGL
    // and DDGR).
    DenseMap<const Instruction *, unsigned> LatestL, LatestR;
    SmallVector<unsigned, 32> StepSlot(M, K);
    unsigned CurMergeRank = K;
    for (int I = static_cast<int>(M) - 1; I >= 0; --I) {
      const B2BStep &St = Steps[I];
      if (St.StepKind == B2BStep::MERGE) {
        --CurMergeRank;
        LatestL[St.LeftI] = CurMergeRank;
        LatestR[St.RightI] = CurMergeRank;
        StepSlot[I] = CurMergeRank;
      } else if (St.StepKind == B2BStep::SPECULATE_L) {
        unsigned LIdx = Ctx.DDGL.InstToIdx.lookup(St.LeftI);
        unsigned Slot = K;
        for (unsigned Succ : Ctx.DDGL.Succs[LIdx]) {
          auto It = LatestL.find(Ctx.DDGL.Insts[Succ]);
          if (It != LatestL.end())
            Slot = std::min(Slot, It->second);
        }
        LatestL[St.LeftI] = Slot;
        StepSlot[I] = Slot;
      } else if (St.StepKind == B2BStep::SPECULATE_R) {
        unsigned RIdx = Ctx.DDGR.InstToIdx.lookup(St.RightI);
        unsigned Slot = K;
        for (unsigned Succ : Ctx.DDGR.Succs[RIdx]) {
          auto It = LatestR.find(Ctx.DDGR.Insts[Succ]);
          if (It != LatestR.end())
            Slot = std::min(Slot, It->second);
        }
        LatestR[St.RightI] = Slot;
        StepSlot[I] = Slot;
      }
    }

    SmallVector<SmallVector<Instruction *, 8>, 8> ClusterL(K + 1);
    SmallVector<SmallVector<Instruction *, 8>, 8> ClusterR(K + 1);
    for (unsigned I = 0; I < M; ++I) {
      if (Steps[I].StepKind == B2BStep::SPECULATE_L)
        ClusterL[StepSlot[I]].push_back(Steps[I].LeftI);
      else if (Steps[I].StepKind == B2BStep::SPECULATE_R)
        ClusterR[StepSlot[I]].push_back(Steps[I].RightI);
    }

    SmallVector<bool, 8> HeavyL(K + 1, false), HeavyR(K + 1, false);
    bool SegHasHeavy = false;
    for (unsigned S = 0; S <= K; ++S) {
      HeavyL[S] = isHeavyCluster(ClusterL[S]);
      HeavyR[S] = isHeavyCluster(ClusterR[S]);
      SegHasHeavy |= (HeavyL[S] || HeavyR[S]);
    }

    if (!SegHasHeavy) {
      Out.push_back(std::move(Seg));
      continue;
    }

    B2BSegment CurShared;
    CurShared.IsBranch = false;
    auto flushShared = [&]() {
      if (!CurShared.SharedSteps.empty()) {
        Out.push_back(std::move(CurShared));
        CurShared = B2BSegment();
        CurShared.IsBranch = false;
      }
    };

    for (unsigned S = 0; S <= K; ++S) {
      if (!HeavyL[S]) {
        for (Instruction *U : ClusterL[S])
          CurShared.SharedSteps.push_back(
              {B2BStep::SPECULATE_L, U, nullptr, false});
      }
      if (!HeavyR[S]) {
        for (Instruction *V : ClusterR[S])
          CurShared.SharedSteps.push_back(
              {B2BStep::SPECULATE_R, nullptr, V, false});
      }
      if (HeavyL[S] || HeavyR[S]) {
        flushShared();
        SmallVector<Instruction *, 8> Empty;
        appendBranchSeg(HeavyL[S] ? ClusterL[S] : Empty,
                        HeavyR[S] ? ClusterR[S] : Empty,
                        /*FromHeavyGuard=*/true);
      }
      if (S < K)
        CurShared.SharedSteps.push_back(Steps[MergeIndices[S]]);
    }
    flushShared();
  }

  Segs = std::move(Out);
}

static B2BPlan buildStage2Plan(const B2BStageContext &Ctx,
                               const B2BPlan &PlanTemplate,
                               const darm_qap::Stage1MatchResult &Stage1M,
                               const DirectILPPlan *DirectPlanPtr) {
  B2BPlan Plan = PlanTemplate;
  ContractedDAG DAG = buildContractedDAG(Ctx.DDGL, Ctx.DDGR, Stage1M);
  SchedLiveTracker Live(Ctx);

  SmallVector<B2BSegment, 8> OrigSegments;
  bool TriedBranchCoalescing = false;
  if (DirectPlanPtr && DirectPlanPtr->Valid) {
    scheduleILPDirect(Ctx, DAG, *DirectPlanPtr, Live, Plan);
  } else {
    scheduleStage2Default(Ctx, DAG, Live, Plan);
    TriedBranchCoalescing =
        coalesceBranchSegments(Ctx, Plan.Segments, OrigSegments);
  }

  guardHeavySpeculatedClusters(Ctx, Plan.Segments);
  if (TriedBranchCoalescing) {
    guardHeavySpeculatedClusters(Ctx, OrigSegments);
    B2BCostBreakdown OrigCost = evaluateSegmentsCost(Ctx, OrigSegments);
    B2BCostBreakdown CoalCost = evaluateSegmentsCost(Ctx, Plan.Segments);
    unsigned OrigSplits = OrigCost.NumBranch1Way + OrigCost.NumBranch2Way;
    unsigned CoalSplits = CoalCost.NumBranch1Way + CoalCost.NumBranch2Way;
    bool RescuesSplitLimit =
        (OrigSplits > Ctx.CM.MaxBranchSplitsPerBlock &&
         CoalSplits <= Ctx.CM.MaxBranchSplitsPerBlock &&
         Ctx.CM.isProfitableGain(CoalCost.getNetGain()));
    if (CoalCost.getNetGain() >= OrigCost.getNetGain() - 1e-6 ||
        RescuesSplitLimit) {
      Plan.Cost = CoalCost;
    } else {
      Plan.Segments = std::move(OrigSegments);
      Plan.Cost = OrigCost;
    }
  } else {
    Plan.Cost = evaluateSegmentsCost(Ctx, Plan.Segments);
  }

  return Plan;
}

} // namespace

B2BPlan DDGB2BMelder::planBlockPair(BasicBlock *LeftBB, BasicBlock *RightBB,
                                    BasicBlock *DivergentBB,
                                    Value *DivergentCond,
                                    BasicBlock *ExplicitMergeBB,
                                    unsigned NestedDepthL,
                                    unsigned NestedDepthR,
                                    bool AllowUnprofitablePlan) {
  (void)NestedDepthL;
  (void)NestedDepthR;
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
  const double NMerged = 1.0;
  const double MergeMult = 1.0;
  const double SpecLCount = 0.0;
  const double SpecRCount = 0.0;
  const double SpecLMult = 0.0;
  const double SpecRMult = 0.0;
  const double OuterBrCredit =
      Plan.IsCanonicalDiamond ? CM.outerDiamondCredit(LeftBB, RightBB) : 0.0;
  const double OuterBrNorm = OuterBrCredit;

  const bool UseSWB2B = (B2BEngineMode == "sw");

  if (!UseSWB2B && Plan.IsCanonicalDiamond && !AllowUnprofitablePlan) {
    double PairUB = estimateBlockPairNetGainUpperBound(
        LeftBB, RightBB, /*IsCanonicalDiamond=*/true, Plan.MergeBB,
        OuterBrCredit);
    if (!CM.isProfitableGain(PairUB + 1e-7)) {
      Plan.Cost.IsCanonicalDiamond = false;
      Plan.Cost.NMergedCount = NMerged;
      Plan.Cost.OuterBranchCredit = 0.0;
      return Plan;
    }
  }

  const DataLayout &DL = LeftBB->getModule()->getDataLayout();

  BlockDDG DDGL, DDGR;
  DDGL.build(LeftBB, AA);
  DDGR.build(RightBB, AA);
  unsigned NL = DDGL.Insts.size();
  unsigned NR = DDGR.Insts.size();

  int PeakL = estimateSingleBBPeakVGPR(DDGL, DL, GPUDA, FreshDivergentBBs);
  int PeakR = estimateSingleBBPeakVGPR(DDGR, DL, GPUDA, FreshDivergentBBs);
  Plan.Cost.PeakVGPROrig = std::max(PeakL, PeakR);

  if (NL == 0 && NR == 0) {
    Plan.Cost.IsCanonicalDiamond = Plan.IsCanonicalDiamond;
    Plan.Cost.NMergedCount = NMerged;
    Plan.Cost.OuterBranchCredit = OuterBrCredit;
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
            Plan.Cost.SelectCost += NMerged * CM.getSelectCost(VL, VR, DL);
          }
        }
      }
      Plan.Cost.SplitCostDelta = -OuterBrCredit;
    }
    return Plan;
  }

  B2BStageContext Ctx{*this,
                      LeftBB,
                      RightBB,
                      Plan.MergeBB,
                      Plan.IsCanonicalDiamond,
                      DDGL,
                      DDGR,
                      DL,
                      CM,
                      GPUDA,
                      FreshDivergentBBs,
                      NMerged,
                      MergeMult,
                      SpecLCount,
                      SpecRCount,
                      SpecLMult,
                      SpecRMult,
                      OuterBrCredit,
                      OuterBrNorm,
                      Plan.Cost.PeakVGPROrig};

  darm_qap::Stage1MatchResult QAPRes;
  DirectILPPlan DirectPlan;
  if (NL > 0 && NR > 0) {
    if (UseSWB2B) {
      // Ablation (DARM + Ours-Greedy): preserve DARM's exact order-preserving
      // Smith-Waterman instruction sequence alignment, then feed the matched
      // pairs into Stage 2 legalization and cycle-cost gain evaluation.
      computeDarmSWMatching(DDGL.Insts, DDGR.Insts, QAPRes.Matching);
    } else {
      unsigned CompatPairCount = 0;
      const auto InstT0 = std::chrono::steady_clock::now();
      darm_stage1::Stage1Instance S1Inst =
          buildB2BStage1Instance(Ctx, CompatPairCount);
      darm_stage1::gDARMProf.BuildInstMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - InstT0).count();
      const auto MatchT0 = std::chrono::steady_clock::now();
      solveB2BStage1Matching(Ctx, S1Inst, CompatPairCount, SilentDryRun,
                             PassState, QAPRes, DirectPlan);
      darm_stage1::gDARMProf.Stage1CacheHitMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - MatchT0).count();
    }
  }

  const B2BPlan PlanTemplate = Plan;
  const auto S2T0 = std::chrono::steady_clock::now();
  Plan = buildStage2Plan(Ctx, PlanTemplate, QAPRes,
                         UseSWB2B ? nullptr : &DirectPlan);
  darm_stage1::gDARMProf.Stage2SchedMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - S2T0).count();

  // Compete an explicit all-speculative (empty-matching) flattening candidate
  // whenever the canonical diamond contains only speculatable instructions.
  if (!UseSWB2B && Plan.IsCanonicalDiamond && !QAPRes.Matching.empty()) {
    bool AllSpecSafe = true;
    for (unsigned U = 0; U < NL && AllSpecSafe; ++U)
      if (!canSafelySpeculate(DDGL.Insts[U]))
        AllSpecSafe = false;
    for (unsigned V = 0; V < NR && AllSpecSafe; ++V)
      if (!canSafelySpeculate(DDGR.Insts[V]))
        AllSpecSafe = false;
    if (AllSpecSafe) {
      darm_qap::Stage1MatchResult EmptyMatch;
      B2BPlan AllSpecPlan = buildStage2Plan(Ctx, PlanTemplate, EmptyMatch,
                                            nullptr);
      if (AllSpecPlan.isProfitable() &&
          (!Plan.isProfitable() ||
           AllSpecPlan.Cost.getNetGain() > Plan.Cost.getNetGain() + 1e-6)) {
        Plan = std::move(AllSpecPlan);
      }
    }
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
  // Drop stale cache entries before returning.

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


namespace llvm {

bool collectB2BStage1Job(
    BasicBlock *LeftBB, BasicBlock *RightBB, BasicBlock *DivergentBB,
    BasicBlock *MergeBB, const GPUDivergenceAnalysis *DA, AAResults *AA,
    const LoopInfo *LI, DDGPassState *PassState, Stage1BatchJob &OutJob,
    bool AllowUnprofitablePlan) {
  (void)LI;
  if (!LeftBB || !RightBB || !PassState)
    return false;

  BasicBlock *ResolvedMerge = nullptr;
  bool IsCanonicalDiamond = false;
  if (MergeBB) {
    ResolvedMerge = MergeBB;
    IsCanonicalDiamond = true;
  } else {
    if (!DivergentBB)
      return false;
    auto *BI = dyn_cast<BranchInst>(DivergentBB->getTerminator());
    if (!BI || !BI->isConditional())
      return false;
    IsCanonicalDiamond = DDGB2BMelder::isCanonicalDiamond(
        DivergentBB, LeftBB, RightBB, ResolvedMerge);
  }
  if (!IsCanonicalDiamond)
    return false;

  const DARMCostModel &CM = getDARMCostModel();
  const double NMerged = 1.0;
  const double MergeMult = 1.0;
  const double SpecLCount = 0.0;
  const double SpecRCount = 0.0;
  const double SpecLMult = 0.0;
  const double SpecRMult = 0.0;
  const double OuterBrCredit = CM.outerDiamondCredit(LeftBB, RightBB);
  const double OuterBrNorm = OuterBrCredit;

  DDGB2BMelder Dummy(DA, AA, PassState);
  if (!AllowUnprofitablePlan) {
    double PairUB = Dummy.estimateBlockPairNetGainUpperBound(
        LeftBB, RightBB, /*IsCanonicalDiamond=*/true, ResolvedMerge,
        OuterBrCredit);
    if (!CM.isProfitableGain(PairUB + 1e-7))
      return false;
  }

  BlockDDG DDGL, DDGR;
  DDGL.build(LeftBB, AA);
  DDGR.build(RightBB, AA);
  if (DDGL.Insts.empty() || DDGR.Insts.empty())
    return false;

  const DataLayout &DL = LeftBB->getModule()->getDataLayout();
  SmallPtrSet<const BasicBlock *, 16> EmptyFresh;
  const auto &FreshSet =
      PassState ? PassState->FreshDivergentBBs : EmptyFresh;
  B2BStageContext Ctx{Dummy,
                      LeftBB,
                      RightBB,
                      ResolvedMerge,
                      IsCanonicalDiamond,
                      DDGL,
                      DDGR,
                      DL,
                      CM,
                      DA,
                      FreshSet,
                      NMerged,
                      MergeMult,
                      SpecLCount,
                      SpecRCount,
                      SpecLMult,
                      SpecRMult,
                      OuterBrCredit,
                      OuterBrNorm,
                      0};

  unsigned CompatPairCount = 0;
  darm_stage1::Stage1Instance S1Inst =
      buildB2BStage1Instance(Ctx, CompatPairCount);
  if (S1Inst.Cands.empty())
    return false;

  const bool UseILP = UseBuiltinILP && darm_stage1::isBuiltinHiGHSAvailable();
  darm_stage1::FullILPConfig ICfg;
  ICfg.IsCanonicalDiamond = Ctx.IsCanonicalDiamond;
  ICfg.CostSplit1Way = Ctx.CM.CostSplit1Way;
  ICfg.CostSplit2Way = Ctx.CM.CostSplit2Way;
  ICfg.RetainedExtra1Way = Ctx.CM.CostRetainedSplit1Way - ICfg.CostSplit1Way;
  ICfg.RetainedExtra2Way = Ctx.CM.CostRetainedSplit2Way - ICfg.CostSplit2Way;
  ICfg.OuterBranchCredit = Ctx.OuterBrNorm;
  ICfg.MaxBranchSplits = Ctx.CM.MaxBranchSplitsPerBlock;
  ICfg.LagMaxIters = Ctx.CM.LagrangianMaxIters;
  ICfg.MaxMipNodes = ILPMaxNodes.getValue();
  ICfg.SafetyTimeoutSec = std::max(600.0, ILPTimeLimit.getValue());
  ICfg.MaxCompatPairs = ILPMaxCands.getValue();
  ICfg.SkipStep0 = ILPSkipStep0.getValue();
  ICfg.AuditStats = ILPAuditStats.getValue();

  std::string HashHex = darm_stage1::computeStage1StructuralHash(
      S1Inst, Ctx.IsCanonicalDiamond);
  std::string CacheKey =
      HashHex + "|" + (UseILP ? "1" : "0") + "|" +
      (Ctx.IsCanonicalDiamond ? "1" : "0") + "|" +
      std::to_string(static_cast<int64_t>(
          std::llround(S1Inst.UnmodeledExitSel * 1000.0))) +
      "|" +
      std::to_string(
          static_cast<int64_t>(std::llround(Ctx.OuterBrNorm * 10000.0))) +
      "|" +
      std::to_string(
          static_cast<int64_t>(std::llround(Ctx.NMerged * 100.0))) +
      "|" + std::to_string(ILPMaxLpIters.getValue()) + "|" +
      std::to_string(ILPMaxNodes.getValue()) + "|" +
      (ICfg.SkipStep0 ? "1" : "0");

  if (PassState->ILPCache.count(CacheKey) ||
      PassState->PrefetchCache.count(CacheKey))
    return false;

  OutJob.CacheKey = std::move(CacheKey);
  OutJob.Inst = std::move(S1Inst);
  OutJob.CompatPairCount = CompatPairCount;
  OutJob.Cfg = ICfg;
  OutJob.UseILP = UseILP;
  return true;
}

unsigned getParallelJobs() { return ParallelJobs.getValue(); }

void prefetchB2BStage1Jobs(std::vector<Stage1BatchJob> &Jobs,
                           DDGPassState *PassState) {
  if (!PassState || Jobs.size() < 2)
    return;
  unsigned MaxW = ParallelJobs.getValue();
  if (MaxW <= 1)
    return;
  unsigned HW = std::thread::hardware_concurrency();
  if (HW > 0)
    MaxW = std::min(MaxW, HW);
  if (MaxW <= 1)
    return;

  std::vector<Stage1BatchJob> Unique;
  std::set<std::string> Seen;
  for (auto &J : Jobs) {
    if (!PassState->ILPCache.count(J.CacheKey) &&
        !PassState->PrefetchCache.count(J.CacheKey) &&
        Seen.insert(J.CacheKey).second)
      Unique.push_back(std::move(J));
  }
  if (Unique.size() < 2)
    return;

  const int64_t FnCap = ILPFnMaxLpIters.getValue();
  const int64_t BlkCap = ILPMaxLpIters.getValue();
  size_t BatchLen = Unique.size();
  if (Unique[0].UseILP && FnCap > 0) {
    if (BlkCap <= 0 || PassState->FnILPLpItersUsed >= FnCap)
      return;
    int64_t Rem = FnCap - PassState->FnILPLpItersUsed;
    size_t SafeN = static_cast<size_t>(Rem / BlkCap);
    if (SafeN < 2)
      return;
    BatchLen = std::min(BatchLen, SafeN);
  }
  for (size_t I = 0; I < BatchLen; ++I)
    Unique[I].Cfg.MaxLpIters = BlkCap;

  std::vector<darm_stage1::FullILPResult> Results(BatchLen);
  unsigned NumThreads = std::min<unsigned>(MaxW, static_cast<unsigned>(BatchLen));
  std::vector<std::thread> Workers;
  Workers.reserve(NumThreads);
  for (unsigned T = 0; T < NumThreads; ++T) {
    Workers.emplace_back([T, NumThreads, BatchLen, &Unique, &Results]() {
      const darm_stage1::FullILPStage1Solver ILPSolver;
      const darm_stage1::LagFlowStage1Solver LagSolver;
      for (size_t I = T; I < BatchLen; I += NumThreads) {
        auto &J = Unique[I];
        darm_stage1::FullILPConfig LocalCfg = J.Cfg;
        LocalCfg.CaptureAuditOnly = J.Cfg.AuditStats;
        LocalCfg.AuditStats = false;
        Results[I] = J.UseILP
                         ? ILPSolver.solve(J.Inst, J.CompatPairCount, LocalCfg)
                         : LagSolver.solve(J.Inst, J.CompatPairCount, LocalCfg);
      }
    });
  }
  for (auto &W : Workers)
    W.join();

  for (size_t I = 0; I < BatchLen; ++I)
    PassState->PrefetchCache.emplace(Unique[I].CacheKey, std::move(Results[I]));
}

} // namespace llvm
