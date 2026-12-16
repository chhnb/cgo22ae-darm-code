//===- DARMCostModel.cpp - Centralized GPU Cost Model Options ---*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "DARMCostModel.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/Type.h"
#include <algorithm>
#include <cmath>

using namespace llvm;

namespace {

// --- Cost mode & occupancy controls (cycles vs insts) ---
cl::opt<std::string> OptCostMode(
    "darm-cost-mode", cl::init("cycles"), cl::Hidden,
    cl::desc("Objective unit for DARM DDG cost model: 'cycles' (gfx906 "
             "empirical SIMD cycles/wave64, default) or 'insts' "
             "(instruction-count ablation)"));

cl::opt<std::string> OptGlobalLoadTier(
    "darm-global-load-tier", cl::init("l2"), cl::Hidden,
    cl::desc("Assumed cache tier for latency-exposed global/flat loads and "
             "atomics in cycle mode: 'l2' (default), 'l1', or 'hbm'"));

cl::opt<std::string> OptTargetProfile(
    "darm-target-profile", cl::init("gfx906"), cl::Hidden,
    cl::desc("Hardware cycle calibration profile: 'gfx906' (Vega20, default) "
             "or 'gfx1100' (RDNA3 / Radeon PRO W7900D)"));

cl::opt<double> OptModelOccupancy(
    "darm-model-occupancy", cl::init(2.0), cl::Hidden,
    cl::desc("Fixed gfx906 model occupancy O (waves/SIMD in [1.0, 8.5333], "
             "default 2.0) used by the cycle cost model"));

// --- Solver iteration knob ---
cl::opt<unsigned> OptLagrangianMaxIters(
    "darm-lag-iters", cl::init(50), cl::Hidden,
    cl::desc("Max Polyak subgradient iterations in LagrangianFlowMatcher"));

// gfx906 occupancy interpolation grid (waves/SIMD).
constexpr unsigned kOccGridSize = 6;
constexpr double kOccGrid[kOccGridSize] = {
    1.0, 2.0, 4.0, 6.0, 8.0, 2048.0 / 240.0};

double interpOcc(double Occ, const double (&Vals)[kOccGridSize]) {
  assert(Occ >= kOccGrid[0] && Occ <= kOccGrid[kOccGridSize - 1] &&
         "Occupancy out of gfx906 bounds");
  if (Occ <= kOccGrid[0])
    return Vals[0];
  if (Occ >= kOccGrid[kOccGridSize - 1])
    return Vals[kOccGridSize - 1];
  for (unsigned i = 0; i + 1 < kOccGridSize; ++i) {
    if (Occ <= kOccGrid[i + 1]) {
      double T = (Occ - kOccGrid[i]) / (kOccGrid[i + 1] - kOccGrid[i]);
      return Vals[i] + T * (Vals[i + 1] - Vals[i]);
    }
  }
  llvm_unreachable("Occupancy interpolation fell off grid");
}

// Divergent branch split costs kappa1(O) & kappa2(O) (cycles/wave64).
constexpr double kBr1DivCycles[kOccGridSize] = {40.7, 18.9, 9.7, 7.6, 7.2, 7.2};
constexpr double kBr2DivCycles[kOccGridSize] = {57.2, 24.9, 11.7, 9.3, 8.3, 8.3};

// Guard control cost at the same occupancy knots, measured with mixed
// wave64 masks by measure_gfx906_guard_cost.py. Use the larger of the LDS
// and global-store estimates when the final memory class is unknown.
constexpr double kBr1RetainedCycles[kOccGridSize] =
    {52.01, 25.98, 10.97, 9.19, 12.11, 9.94};
constexpr double kBr2RetainedCycles[kOccGridSize] =
    {64.11, 30.06, 20.79, 19.88, 11.28, 10.98};

// Latency-exposed load/atomic costs (cycles/wave64) across occupancy grid.
constexpr double kLoadLDS32Cycles[kOccGridSize]     = {63.0, 31.4, 15.3, 9.9, 7.3, 7.3};
constexpr double kLoadLDS64Cycles[kOccGridSize]     = {63.1, 31.4, 15.8, 15.3, 15.3, 15.3};
constexpr double kAtomicLDS32Cycles[kOccGridSize]   = {63.0, 31.4, 15.3, 9.9, 7.3, 7.3};
constexpr double kAtomicLDS64Cycles[kOccGridSize]   = {67.0, 33.4, 18.2, 15.3, 15.3, 15.3};
constexpr double kLoadScratch32Cycles[kOccGridSize] = {463.6, 293.9, 163.0, 136.4, 130.0, 130.0};

constexpr double kLoadGL1_32Cycles[kOccGridSize]    = {158.6, 75.0, 36.7, 24.0, 20.5, 20.4};
constexpr double kLoadGL1_64Cycles[kOccGridSize]    = {162.6, 81.0, 62.7, 62.6, 62.6, 62.6};
constexpr double kLoadGL2_32Cycles[kOccGridSize]    = {301.3, 146.6, 75.2, 50.8, 39.0, 36.9};
constexpr double kLoadGL2_64Cycles[kOccGridSize]    = {313.0, 153.6, 80.3, 65.6, 63.6, 63.6};
constexpr double kLoadGHBM_32Cycles[kOccGridSize]   = {558.3, 285.8, 146.8, 96.2, 74.2, 69.6};
constexpr double kLoadGHBM_64Cycles[kOccGridSize]   = {575.7, 292.6, 149.3, 99.4, 76.8, 73.2};

constexpr double kAtomicGL2_32Cycles[kOccGridSize]  = {298.6, 147.3, 75.5, 50.7, 39.0, 36.8};
constexpr double kAtomicGL2_64Cycles[kOccGridSize]  = {317.0, 155.6, 79.5, 65.3, 63.6, 63.6};
constexpr double kAtomicGHBM_32Cycles[kOccGridSize] = {558.9, 285.2, 147.1, 97.8, 74.0, 69.7};

// Empirically calibrated RDNA 3 (gfx1100 / Radeon PRO W7900D, Wave64 on SIMD32)
// cycle tables measured by measure_gfx1100_cycles.py across O in {1,2,4,6,8}.
constexpr double kBr1DivCycles_1100[kOccGridSize] = {34.78, 14.09, 5.46, 2.28, 0.75, 0.75};
constexpr double kBr2DivCycles_1100[kOccGridSize] = {39.73, 16.17, 4.58, 0.39, 0.39, 0.39};
constexpr double kBr1RetainedCycles_1100[kOccGridSize] = {39.40, 17.36, 7.20, 3.38, 1.25, 1.25};
constexpr double kBr2RetainedCycles_1100[kOccGridSize] = {50.51, 22.33, 10.36, 5.32, 3.27, 3.27};

constexpr double kLoadLDS32Cycles_1100[kOccGridSize]     = {46.6, 23.8, 12.5, 8.4, 6.6, 6.6};
constexpr double kLoadLDS64Cycles_1100[kOccGridSize]     = {47.3, 24.7, 13.1, 9.1, 8.0, 8.0};
constexpr double kAtomicLDS32Cycles_1100[kOccGridSize]   = {46.6, 23.3, 12.9, 8.4, 6.9, 6.9};
constexpr double kAtomicLDS64Cycles_1100[kOccGridSize]   = {47.8, 25.2, 13.4, 9.3, 8.3, 8.3};
constexpr double kLoadScratch32Cycles_1100[kOccGridSize] = {26.0, 39.7, 29.2, 30.8, 30.2, 30.2};

constexpr double kLoadGL1_32Cycles_1100[kOccGridSize]    = {94.9, 47.8, 27.1, 17.7, 14.4, 14.4};
constexpr double kLoadGL1_64Cycles_1100[kOccGridSize]    = {93.8, 51.3, 26.9, 18.6, 14.6, 14.6};
constexpr double kLoadGL2_32Cycles_1100[kOccGridSize]    = {252.4, 128.7, 71.5, 47.0, 36.3, 36.3};
constexpr double kLoadGL2_64Cycles_1100[kOccGridSize]    = {254.9, 129.9, 70.8, 46.2, 36.6, 36.6};
constexpr double kLoadGHBM_32Cycles_1100[kOccGridSize]   = {435.3, 223.2, 154.3, 108.4, 89.1, 89.1};
constexpr double kLoadGHBM_64Cycles_1100[kOccGridSize]   = {438.0, 264.4, 178.4, 107.7, 88.3, 88.3};

constexpr double kAtomicGL2_32Cycles_1100[kOccGridSize]  = {248.3, 130.2, 68.8, 47.2, 35.6, 35.6};
constexpr double kAtomicGL2_64Cycles_1100[kOccGridSize]  = {259.5, 131.3, 71.8, 47.5, 36.7, 36.7};
constexpr double kAtomicGHBM_32Cycles_1100[kOccGridSize] = {602.0, 262.4, 154.1, 108.1, 88.5, 88.5};

} // namespace

unsigned DARMCostModel::guardInstructionScore(const Instruction &I) {
  if (isa<PHINode>(I) || I.isDebugOrPseudoInst() || isa<BitCastInst>(I))
    return 0;
  // SIPreEmitPeephole tests the post-RA interval, including generated waits,
  // spills and control flow. Use a conservative IR proxy for the payload.
  if (I.mayReadOrWriteMemory() || isa<FenceInst>(I) ||
      isa<AtomicRMWInst>(I) || isa<AtomicCmpXchgInst>(I) ||
      isa<ReturnInst>(I) || isa<SwitchInst>(I))
    return GuardSkipThreshold;
  if (auto *Br = dyn_cast<BranchInst>(&I))
    return Br->isConditional() ? GuardSkipThreshold : 1;
  if (auto *Call = dyn_cast<CallBase>(&I)) {
    auto *II = dyn_cast<IntrinsicInst>(Call);
    if (!II || I.mayHaveSideEffects())
      return GuardSkipThreshold;
    StringRef Name = II->getCalledFunction()->getName();
    if (Name.starts_with("llvm.amdgcn.readlane") ||
        Name.starts_with("llvm.amdgcn.readfirstlane") ||
        Name.starts_with("llvm.amdgcn.writelane"))
      return GuardSkipThreshold;
  }
  return 1;
}

double DARMCostModel::outerDiamondCredit(const BasicBlock *LeftBB,
                                         const BasicBlock *RightBB) const {
  unsigned Score = 0;
  auto scoreBB = [&](const BasicBlock *BB) {
    if (!BB)
      return;
    for (const Instruction &I : *BB) {
      if (isa<PHINode>(&I) || I.isTerminator())
        continue;
      Score += guardInstructionScore(I);
      if (Score >= GuardSkipThreshold)
        return;
    }
  };
  scoreBB(LeftBB);
  if (Score < GuardSkipThreshold)
    scoreBB(RightBB);
  return guardSegmentCost(Score, /*TwoWay=*/true);
}

double DARMCostModel::outerBranchCredit(const BasicBlock *DivBB,
                                        const DominatorTree *DT,
                                        const PostDominatorTree *PDT) const {
  if (!DivBB || !DT || !PDT)
    return CostSplit2Way;
  auto *DivBr = dyn_cast<BranchInst>(DivBB->getTerminator());
  if (!DivBr || !DivBr->isConditional())
    return CostSplit2Way;
  BasicBlock *IPDom = nullptr;
  if (auto *PDNode = PDT->getNode(const_cast<BasicBlock *>(DivBB)))
    if (auto *IDom = PDNode->getIDom())
      IPDom = IDom->getBlock();

  unsigned Score = 0;
  SmallVector<const BasicBlock *, 16> Work;
  SmallPtrSet<const BasicBlock *, 32> Visited;
  for (const BasicBlock *Succ : successors(DivBB)) {
    if (Succ != IPDom && DT->dominates(DivBB, Succ) &&
        (!IPDom || PDT->dominates(IPDom, Succ)) &&
        Visited.insert(Succ).second)
      Work.push_back(Succ);
  }
  while (!Work.empty()) {
    const BasicBlock *BB = Work.pop_back_val();
    for (const Instruction &I : *BB) {
      if (isa<PHINode>(&I) || I.isTerminator())
        continue;
      Score += guardInstructionScore(I);
      if (Score >= GuardSkipThreshold)
        return CostRetainedSplit2Way;
    }
    for (const BasicBlock *Succ : successors(BB)) {
      if (Succ != IPDom && DT->dominates(DivBB, Succ) &&
          (!IPDom || PDT->dominates(IPDom, Succ)) &&
          Visited.insert(Succ).second)
        Work.push_back(Succ);
    }
  }
  return guardSegmentCost(Score, /*TwoWay=*/true);
}

DARMCostModel llvm::getDARMCostModel() {
  DARMCostModel M;
  M.Mode = (OptCostMode == "insts") ? DARMCostMode::Insts
                                    : DARMCostMode::Cycles;
  if (OptGlobalLoadTier == "l1")
    M.LoadTier = GlobalLoadTier::L1;
  else if (OptGlobalLoadTier == "hbm")
    M.LoadTier = GlobalLoadTier::HBM;
  else
    M.LoadTier = GlobalLoadTier::L2;

  constexpr double kCap = 2048.0 / 240.0;
  M.ActiveOccupancy =
      std::max(1.0, std::min(kCap, static_cast<double>(OptModelOccupancy)));
  assert(M.ActiveOccupancy >= 1.0 && M.ActiveOccupancy <= kCap &&
         "ActiveOccupancy out of range");

  M.Profile = (OptTargetProfile == "gfx1100") ? TargetProfile::GFX1100
                                              : TargetProfile::GFX906;

  if (M.Mode == DARMCostMode::Cycles) {
    if (M.Profile == TargetProfile::GFX1100) {
      M.CostSelectUnit = 1.47;
      M.CostSplit1Way = interpOcc(M.ActiveOccupancy, kBr1DivCycles_1100);
      M.CostSplit2Way = interpOcc(M.ActiveOccupancy, kBr2DivCycles_1100);
      M.CostRetainedSplit1Way = interpOcc(M.ActiveOccupancy, kBr1RetainedCycles_1100);
      M.CostRetainedSplit2Way = interpOcc(M.ActiveOccupancy, kBr2RetainedCycles_1100);
      M.SafeRMWLoadPer32bWord = interpOcc(M.ActiveOccupancy, kLoadScratch32Cycles_1100);
      M.NonFoldableFlipXorCost = 2.02;
    } else {
      M.CostSelectUnit = 4.0;
      M.CostSplit1Way = interpOcc(M.ActiveOccupancy, kBr1DivCycles);
      M.CostSplit2Way = interpOcc(M.ActiveOccupancy, kBr2DivCycles);
      M.CostRetainedSplit1Way = interpOcc(M.ActiveOccupancy, kBr1RetainedCycles);
      M.CostRetainedSplit2Way = interpOcc(M.ActiveOccupancy, kBr2RetainedCycles);
      M.SafeRMWLoadPer32bWord = interpOcc(M.ActiveOccupancy, kLoadScratch32Cycles);
      M.NonFoldableFlipXorCost = 4.0;
    }
  } else {
    M.CostSelectUnit = 1.0;
    M.CostSplit1Way = 4.0;
    M.CostSplit2Way = 7.0;
    M.SafeRMWLoadPer32bWord = 3.0;
    M.NonFoldableFlipXorCost = 1.0;
  }

  M.MinNetGainThreshold = 0.0;
  M.MaxBranchSplitsPerBlock = 16;
  M.EnableBranchCoalescing = true;
  M.LagrangianMaxIters = OptLagrangianMaxIters;
  return M;
}

bool DARMCostModel::isAMDGPUInline32bWord(uint32_t W) {
  int32_t SW = static_cast<int32_t>(W);
  if (SW >= -16 && SW <= 64)
    return true;
  // AMDGPU 32-bit inline FP literals: +-0.5, +-1.0, +-2.0, +-4.0
  uint32_t AbsW = W & 0x7FFFFFFFu;
  return AbsW == 0x3F000000u || AbsW == 0x3F800000u ||
         AbsW == 0x40000000u || AbsW == 0x40800000u;
}

static int getTypeVGPRSlots(Type *Ty, const DataLayout &DL) {
  if (!Ty || Ty->isVoidTy() || Ty->isMetadataTy() || Ty->isLabelTy() ||
      Ty->isIntegerTy(1))
    return 0;
  if (auto *PT = dyn_cast<PointerType>(Ty)) {
    unsigned Bits = DL.getPointerSizeInBits(PT->getAddressSpace());
    return std::max(1, static_cast<int>((Bits + 31) / 32));
  }
  unsigned Bits = static_cast<unsigned>(DL.getTypeSizeInBits(Ty));
  if (Bits == 0)
    return 1;
  return std::max(1, static_cast<int>((Bits + 31) / 32));
}

static bool extractConst32bWords(const Value *V, int Slots,
                                 SmallVectorImpl<uint32_t> &Words) {
  if (auto *CI = dyn_cast<ConstantInt>(V)) {
    if (CI->getBitWidth() <= 64) {
      uint64_t U = CI->getZExtValue();
      for (int K = 0; K < Slots; ++K)
        Words.push_back(static_cast<uint32_t>((U >> (32 * K)) & 0xFFFFFFFFu));
      return true;
    }
  } else if (auto *CFP = dyn_cast<ConstantFP>(V)) {
    APInt AI = CFP->getValueAPF().bitcastToAPInt();
    if (AI.getBitWidth() <= 64) {
      uint64_t U = AI.getZExtValue();
      for (int K = 0; K < Slots; ++K)
        Words.push_back(static_cast<uint32_t>((U >> (32 * K)) & 0xFFFFFFFFu));
      return true;
    }
  } else if (isa<ConstantPointerNull>(V)) {
    for (int K = 0; K < Slots; ++K)
      Words.push_back(0u);
    return true;
  }
  return false;
}

double DARMCostModel::getSelectCost(const Value *A, const Value *B,
                                    const DataLayout &DL) const {
  if (!A || !B)
    return 0.0;
  Type *Ty = A->getType();
  SelectSigmaTable Tbl = SelectSigmaTable::forGFX906();
  if (Mode == DARMCostMode::Cycles) {
    if (Profile == TargetProfile::GFX1100) {
      Tbl.I1VarVar = 7.67 / 1.47;
    } else {
      Tbl.I1VarVar = 13.8 / 4.0;
    }
  }

  if (Ty->isIntegerTy(1)) {
    bool CA = isa<Constant>(A);
    bool CB = isa<Constant>(B);
    if (CA && CB)
      return Tbl.I1ConstConst * CostSelectUnit; // 0.0
    if (CA || CB)
      return Tbl.I1VarConst * CostSelectUnit;   // 1.0
    // 5.0 when feeding br/select (2x v_cndmask(0,1) + v_cndmask + v_and +
    // v_cmp_eq); note: 3.0 if sole consumer is zext.
    return Tbl.I1VarVar * CostSelectUnit;
  }

  int Slots = std::max(1, getTypeVGPRSlots(Ty, DL));

  bool CA = isa<Constant>(A);
  bool CB = isa<Constant>(B);
  SmallVector<uint32_t, 4> WA, WB;
  bool HasA = CA && extractConst32bWords(A, Slots, WA);
  bool HasB = CB && extractConst32bWords(B, Slots, WB);

  if (HasA && HasB) {
    int DiffWords = 0;
    int NonInlWords = 0;
    for (int K = 0; K < Slots; ++K) {
      if (WA[K] != WB[K]) {
        ++DiffWords;
        if (!isAMDGPUInline32bWord(WA[K]))
          ++NonInlWords;
        if (!isAMDGPUInline32bWord(WB[K]))
          ++NonInlWords;
      }
    }
    return (DiffWords * Tbl.PerDiffering32bWord +
            NonInlWords * Tbl.PerNonInline32bConstWord) *
           CostSelectUnit;
  }

  if (HasA || HasB) {
    const auto &W = HasA ? WA : WB;
    int NonInlWords = 0;
    for (int K = 0; K < Slots; ++K)
      if (!isAMDGPUInline32bWord(W[K]))
        ++NonInlWords;
    return (Slots * Tbl.PerDiffering32bWord +
            NonInlWords * Tbl.PerNonInline32bConstWord) *
           CostSelectUnit;
  }

  // Non-null pointer ConstantExpr (e.g. static LDS GEP):
  //   - (var, const_ptr): v_mov_b32 + v_cndmask_b32 (measured +2 on gfx906)
  //   - (const_ptr, const_ptr): ds_read2 + v_cndmask_b32 (measured +1 on gfx906)
  if (Ty->isPointerTy() && (CA ^ CB))
    return (Slots * Tbl.PerDiffering32bWord + Tbl.PtrVarConstExtra) *
           CostSelectUnit;

  return Slots * Tbl.PerDiffering32bWord * CostSelectUnit;
}

double DARMCostModel::getSafeRMWLoadCost(Type *ValTy,
                                         const DataLayout &DL,
                                         unsigned AS) const {
  int Slots = std::max(1, getTypeVGPRSlots(ValTy, DL));
  if (AS == 3) {
    if (Mode == DARMCostMode::Cycles) {
      double Lds32 = (Profile == TargetProfile::GFX1100)
                         ? interpOcc(ActiveOccupancy, kLoadLDS32Cycles_1100)
                         : interpOcc(ActiveOccupancy, kLoadLDS32Cycles);
      return Lds32 * static_cast<double>(Slots);
    }
    return static_cast<double>(Slots);
  }
  return SafeRMWLoadPer32bWord * static_cast<double>(Slots);
}

double DARMCostModel::getSafeRMWSelectCost(const Value *NewVal,
                                           const DataLayout &DL) const {
  if (!NewVal)
    return 0.0;
  Type *Ty = NewVal->getType();
  SelectSigmaTable Tbl = SelectSigmaTable::forGFX906();
  if (Mode == DARMCostMode::Cycles) {
    if (Profile == TargetProfile::GFX1100) {
      Tbl.I1VarVar = 7.67 / 1.47;
    } else {
      Tbl.I1VarVar = 13.8 / 4.0;
    }
  }
  if (Ty->isIntegerTy(1)) {
    return (isa<Constant>(NewVal) ? Tbl.I1VarConst : Tbl.I1VarVar) *
           CostSelectUnit;
  }
  int Slots = std::max(1, getTypeVGPRSlots(Ty, DL));
  if (isa<Constant>(NewVal)) {
    SmallVector<uint32_t, 4> W;
    if (extractConst32bWords(NewVal, Slots, W)) {
      int NonInl = 0;
      for (int K = 0; K < Slots; ++K)
        if (!isAMDGPUInline32bWord(W[K]))
          ++NonInl;
      return (Slots * Tbl.PerDiffering32bWord +
              NonInl * Tbl.PerNonInline32bConstWord) *
             CostSelectUnit;
    }
    if (Ty->isPointerTy())
      return (Slots * Tbl.PerDiffering32bWord + Tbl.PtrVarConstExtra) *
             CostSelectUnit;
  }
  return Slots * Tbl.PerDiffering32bWord * CostSelectUnit;
}

static bool stripNotConst(const Value *&V) {
  auto *BO = dyn_cast_or_null<BinaryOperator>(V);
  if (!BO || BO->getOpcode() != Instruction::Xor ||
      !BO->getType()->isIntegerTy(1))
    return false;
  if (auto *C = dyn_cast<ConstantInt>(BO->getOperand(1))) {
    if (C->isOne()) {
      V = BO->getOperand(0);
      return true;
    }
  }
  if (auto *C = dyn_cast<ConstantInt>(BO->getOperand(0))) {
    if (C->isOne()) {
      V = BO->getOperand(1);
      return true;
    }
  }
  return false;
}

void DARMCostModel::addR2RBranchCondCost(const Value *LeftCond,
                                         const Value *RightCond, bool IsFlipped,
                                         bool CondsMerged, const DataLayout &DL,
                                         double &OutSelectCost,
                                         double &OutFlipXorCost) const {
  if (!LeftCond || !RightCond)
    return;
  bool SameCond = CondsMerged || (LeftCond == RightCond);
  if (IsFlipped) {
    const Value *StrippedR = RightCond;
    if (stripNotConst(StrippedR)) {
      if (LeftCond == StrippedR)
        return; // unwrapping NOT made both conditions identical -> 0 cost
      OutSelectCost += getSelectCost(LeftCond, StrippedR, DL);
      return;
    }
    if (SameCond) {
      // select i1 %div, %c, !%c folds to s_xor_b64 (measured +1 on gfx906)
      OutFlipXorCost += NonFoldableFlipXorCost;
      return;
    }
    // Empirically verified on gfx906: xor i1 (CmpInst), true folds into
    // inverted v_cmp opcode at +0 ISA; non-CmpInst / non-Constant costs +1
    // (s_xor_b64).
    if (!isa<CmpInst>(RightCond) && !isa<Constant>(RightCond))
      OutFlipXorCost += NonFoldableFlipXorCost;
    OutSelectCost += getSelectCost(LeftCond, RightCond, DL);
    return;
  }
  if (SameCond)
    return; // select i1 %div, %c, %c folds to %c -> 0 cost
  OutSelectCost += getSelectCost(LeftCond, RightCond, DL);
}

static unsigned getNumVecElements(Type *Ty) {
  if (auto *VT = dyn_cast_or_null<FixedVectorType>(Ty))
    return VT->getNumElements();
  return 1;
}

static bool isAMDGPUFPModifierUser(const User *U) {
  auto *UI = dyn_cast<Instruction>(U);
  if (!UI)
    return false;
  switch (UI->getOpcode()) {
  case Instruction::FAdd:
  case Instruction::FSub:
  case Instruction::FMul:
  case Instruction::FDiv:
  case Instruction::FCmp:
    return true;
  default:
    break;
  }
  if (auto *II = dyn_cast<IntrinsicInst>(UI)) {
    switch (II->getIntrinsicID()) {
    case Intrinsic::fma:
    case Intrinsic::fmuladd:
    case Intrinsic::minnum:
    case Intrinsic::maxnum:
      return true;
    default:
      break;
    }
  }
  return false;
}

static bool isConstGepFoldedIntoMemUsers(const GetElementPtrInst *GEP) {
  if (!GEP->hasAllConstantIndices() || GEP->use_empty())
    return false;
  for (const Use &U : GEP->uses()) {
    const Instruction *UI = dyn_cast<Instruction>(U.getUser());
    if (!UI)
      return false;
    if (auto *LI = dyn_cast<LoadInst>(UI)) {
      if (U.getOperandNo() != LI->getPointerOperandIndex())
        return false;
    } else if (auto *SI = dyn_cast<StoreInst>(UI)) {
      if (U.getOperandNo() != SI->getPointerOperandIndex())
        return false;
    } else if (auto *RMW = dyn_cast<AtomicRMWInst>(UI)) {
      if (U.getOperandNo() != RMW->getPointerOperandIndex())
        return false;
    } else if (auto *CX = dyn_cast<AtomicCmpXchgInst>(UI)) {
      if (U.getOperandNo() != CX->getPointerOperandIndex())
        return false;
    } else {
      return false;
    }
  }
  return true;
}

static double getGFX906CycleWeight(const Instruction *I, const DataLayout &DL,
                                   const DARMCostModel &CM) {
  const double Occ = CM.ActiveOccupancy;
  const GlobalLoadTier Tier = CM.LoadTier;

  auto getGlobalLoadCycle = [&](int Slots) -> double {
    if (Slots <= 1) {
      if (Tier == GlobalLoadTier::L1)
        return interpOcc(Occ, kLoadGL1_32Cycles);
      if (Tier == GlobalLoadTier::HBM)
        return interpOcc(Occ, kLoadGHBM_32Cycles);
      return interpOcc(Occ, kLoadGL2_32Cycles);
    }
    int Units64 = std::max(1, (Slots + 1) / 2);
    double C64 = (Tier == GlobalLoadTier::L1)
                     ? interpOcc(Occ, kLoadGL1_64Cycles)
                     : (Tier == GlobalLoadTier::HBM
                            ? interpOcc(Occ, kLoadGHBM_64Cycles)
                            : interpOcc(Occ, kLoadGL2_64Cycles));
    return C64 * static_cast<double>(Units64);
  };

  auto getGlobalAtomicCycle = [&](bool Is64) -> double {
    if (Tier == GlobalLoadTier::L1)
      return Is64 ? interpOcc(Occ, kLoadGL1_64Cycles)
                  : interpOcc(Occ, kLoadGL1_32Cycles);
    if (Tier == GlobalLoadTier::HBM)
      return Is64 ? interpOcc(Occ, kLoadGHBM_64Cycles)
                  : interpOcc(Occ, kAtomicGHBM_32Cycles);
    return Is64 ? interpOcc(Occ, kAtomicGL2_64Cycles)
                : interpOcc(Occ, kAtomicGL2_32Cycles);
  };

  // 1. Load / Store
  if (auto *LI = dyn_cast<LoadInst>(I)) {
    unsigned AS = LI->getPointerAddressSpace();
    int Slots = std::max(1, getTypeVGPRSlots(LI->getType(), DL));
    if (AS == 5)
      return interpOcc(Occ, kLoadScratch32Cycles) * static_cast<double>(Slots);
    if (AS == 3) {
      if (Slots <= 1)
        return interpOcc(Occ, kLoadLDS32Cycles);
      int Units64 = std::max(1, (Slots + 1) / 2);
      return interpOcc(Occ, kLoadLDS64Cycles) * static_cast<double>(Units64);
    }
    if (AS == 4) {
      if (Slots <= 1)
        return interpOcc(Occ, kLoadGL1_32Cycles);
      int Units64 = std::max(1, (Slots + 1) / 2);
      return interpOcc(Occ, kLoadGL1_64Cycles) * static_cast<double>(Units64);
    }
    return getGlobalLoadCycle(Slots);
  }
  if (auto *SI = dyn_cast<StoreInst>(I)) {
    unsigned AS = SI->getPointerAddressSpace();
    int Slots =
        std::max(1, getTypeVGPRSlots(SI->getValueOperand()->getType(), DL));
    if (AS == 5)
      return 129.1 * static_cast<double>(Slots); // store_scratch_32 @ O=4
    if (AS == 3) {
      if (Slots <= 1)
        return 15.8; // store_lds_32 @ O=4
      int Units64 = std::max(1, (Slots + 1) / 2);
      return 23.4 * static_cast<double>(Units64); // store_lds_64 @ O=4
    }
    if (Slots <= 1)
      return 72.1; // store_global_32 @ O=4
    int Units64 = std::max(1, (Slots + 1) / 2);
    return 146.3 * static_cast<double>(Units64); // store_global_64 @ O=4
  }

  // 2. AtomicRMW / AtomicCmpXchg
  if (auto *RMW = dyn_cast<AtomicRMWInst>(I)) {
    unsigned AS = RMW->getPointerAddressSpace();
    bool Is64 = RMW->getType()->getPrimitiveSizeInBits() > 32;
    if (AS == 3)
      return Is64 ? interpOcc(Occ, kAtomicLDS64Cycles)
                  : interpOcc(Occ, kAtomicLDS32Cycles);
    double BaseC = getGlobalAtomicCycle(Is64);
    if (RMW->getSyncScopeID() == SyncScope::System) {
      auto Op = RMW->getOperation();
      if (Op == AtomicRMWInst::Max || Op == AtomicRMWInst::Min ||
          Op == AtomicRMWInst::UMax || Op == AtomicRMWInst::UMin) {
        return BaseC + (Is64 ? 52.0 : 40.0); // CAS loop VALU overhead
      }
    }
    return BaseC;
  }
  if (auto *CX = dyn_cast<AtomicCmpXchgInst>(I)) {
    unsigned AS = CX->getPointerAddressSpace();
    bool Is64 = CX->getCompareOperand()->getType()->getPrimitiveSizeInBits() > 32;
    if (AS == 3)
      return Is64 ? interpOcc(Occ, kAtomicLDS64Cycles)
                  : interpOcc(Occ, kAtomicLDS32Cycles);
    return getGlobalAtomicCycle(Is64);
  }

  // 3. Select
  if (auto *Sel = dyn_cast<SelectInst>(I))
    return CM.getSelectCost(Sel->getTrueValue(), Sel->getFalseValue(), DL);

  // 4. GEP (1-issue 32-bit VALU = 4.0, 2-issue 64-bit VALU = 8.0)
  if (auto *GEP = dyn_cast<GetElementPtrInst>(I)) {
    unsigned AS = GEP->getPointerAddressSpace();
    bool Is32BitAS = (AS == 3 || AS == 5);
    if (GEP->hasAllConstantIndices()) {
      if (isConstGepFoldedIntoMemUsers(GEP))
        return 0.0;
      return Is32BitAS ? 4.0 : 8.0;
    }
    if (Is32BitAS)
      return 4.0;
    if (AS == 4)
      return 16.0;
    return 8.0;
  }

  // 5. Calls / Intrinsics / OCML device math
  if (auto *CI = dyn_cast<CallInst>(I)) {
    Type *RetTy = CI->getType();
    double NumElems = static_cast<double>(getNumVecElements(RetTy));
    bool IsF64 = RetTy->getScalarType()->isDoubleTy();

    if (auto *II = dyn_cast<IntrinsicInst>(CI)) {
      switch (II->getIntrinsicID()) {
      case Intrinsic::fma:
      case Intrinsic::fmuladd:
        return (IsF64 ? 16.0 : 4.0) * NumElems;
      case Intrinsic::fabs:
        if (!II->use_empty() &&
            llvm::all_of(II->users(), isAMDGPUFPModifierUser))
          return 0.0;
        return 4.0 * NumElems;
      case Intrinsic::copysign:
        return 8.0 * NumElems;
      case Intrinsic::minnum:
      case Intrinsic::maxnum:
        return (II->hasNoNaNs() ? 4.0 : 8.0) * NumElems;
      case Intrinsic::sqrt:
        return (IsF64 ? 243.8 : 80.5) * NumElems;
      case Intrinsic::exp2:
        return (IsF64 ? 293.7 : 39.8) * NumElems;
      case Intrinsic::log2:
        return (IsF64 ? 1169.4 : 39.8) * NumElems;
      case Intrinsic::exp:
        return (IsF64 ? 293.7 : 68.2) * NumElems;
      case Intrinsic::log:
        return (IsF64 ? 1169.4 : 64.3) * NumElems;
      case Intrinsic::sin:
        return (IsF64 ? 717.2 : 128.9) * NumElems;
      case Intrinsic::cos:
        return (IsF64 ? 717.0 : 116.4) * NumElems;
      case Intrinsic::powi:
      case Intrinsic::pow:
        return (IsF64 ? 1463.1 : 639.4) * NumElems;
      default:
        return 4.0;
      }
    }

    if (const Function *Callee = CI->getCalledFunction()) {
      StringRef Name = Callee->getName();
      if (Name.starts_with("__ocml_")) {
        if (Name == "__ocml_sin_f32") return 128.9;
        if (Name == "__ocml_sin_f64") return 717.2;
        if (Name == "__ocml_cos_f32") return 116.4;
        if (Name == "__ocml_cos_f64") return 717.0;
        if (Name == "__ocml_exp_f32") return 68.2;
        if (Name == "__ocml_exp_f64") return 293.7;
        if (Name == "__ocml_exp2_f32") return 39.8;
        if (Name == "__ocml_exp2_f64") return 293.7;
        if (Name == "__ocml_log_f32") return 64.3;
        if (Name == "__ocml_log_f64") return 1169.4;
        if (Name == "__ocml_log2_f32") return 39.8;
        if (Name == "__ocml_log2_f64") return 1169.4;
        if (Name == "__ocml_sqrt_f32") return 80.5;
        if (Name == "__ocml_sqrt_f64") return 243.8;
        if (Name == "__ocml_pown_f32" || Name == "__ocml_pow_f32") return 639.4;
        if (Name == "__ocml_pown_f64" || Name == "__ocml_pow_f64") return 1463.1;
        if (Name == "__ocml_fmod_f32") return 118.0;
        if (Name == "__ocml_fmod_f64") return 216.2;
        if (Name == "__ocml_fma_f32") return 4.0;
        if (Name == "__ocml_fma_f64") return 16.0;
        if (Name == "__ocml_fabs_f32" || Name == "__ocml_fabs_f64") {
          if (!CI->use_empty() &&
              llvm::all_of(CI->users(), isAMDGPUFPModifierUser))
            return 0.0;
          return 4.0;
        }
        if (Name == "__ocml_copysign_f32" || Name == "__ocml_copysign_f64")
          return 8.0;
        if (Name == "__ocml_fmin_f32" || Name == "__ocml_fmin_f64" ||
            Name == "__ocml_fmax_f32" || Name == "__ocml_fmax_f64")
          return 8.0;
      }
    }
    return 40.0;
  }

  Type *Ty = I->getType();
  double NumElems = static_cast<double>(getNumVecElements(Ty));
  Type *ScalarTy = Ty->getScalarType();
  unsigned ElemBits =
      ScalarTy->isIntegerTy() ? ScalarTy->getIntegerBitWidth() : 32;

  switch (I->getOpcode()) {
  // 6. Integer ALU & Div/Rem (1-issue=4, 2-issue=8)
  case Instruction::Add:
  case Instruction::Sub:
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor:
    if (ElemBits <= 32)
      return 4.0 * NumElems;
    if (ElemBits <= 64)
      return 8.0 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * 4.0 * NumElems;
  case Instruction::Shl:
  case Instruction::LShr:
  case Instruction::AShr:
    if (ElemBits <= 32)
      return 4.0 * NumElems;
    if (ElemBits <= 64)
      return 8.0 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * 4.0 * NumElems;
  case Instruction::Mul:
    return (ElemBits <= 32 ? 8.0 : 27.6) * NumElems;
  case Instruction::UDiv:
    return (ElemBits > 32 ? 139.8 : 55.8) * NumElems;
  case Instruction::SDiv:
    return (ElemBits > 32 ? 139.6 : 79.9) * NumElems;
  case Instruction::URem:
    return (ElemBits > 32 ? 139.8 : 47.9) * NumElems;
  case Instruction::SRem:
    return (ElemBits > 32 ? 139.6 : 68.0) * NumElems;

  // 7. Floating-Point ALU & Div/Rem (1/4-rate FP64 = 16.0 vs FP32/16 = 4.0)
  case Instruction::FAdd:
  case Instruction::FSub:
  case Instruction::FMul:
    return (ScalarTy->isDoubleTy() ? 16.0 : 4.0) * NumElems;
  case Instruction::FNeg:
    if (!I->use_empty() && llvm::all_of(I->users(), isAMDGPUFPModifierUser))
      return 0.0;
    return 4.0 * NumElems;
  case Instruction::FDiv:
    if (ScalarTy->isHalfTy())
      return 16.0 * NumElems;
    if (ScalarTy->isDoubleTy())
      return 209.6 * NumElems;
    return 60.9 * NumElems;
  case Instruction::FRem:
    return (ScalarTy->isDoubleTy() ? 216.2 : 118.0) * NumElems;

  // 8. Compare
  case Instruction::ICmp:
    return 4.0 * NumElems;
  case Instruction::FCmp: {
    Type *OpScalar = I->getOperand(0)->getType()->getScalarType();
    return (OpScalar->isDoubleTy() ? 8.0 : 4.0) * NumElems;
  }

  // 9. Casts
  case Instruction::ZExt:
  case Instruction::SExt:
    return 4.0 * NumElems;
  case Instruction::Trunc:
    return (ScalarTy->isIntegerTy(1) ? 8.0 : 0.0) * NumElems;
  case Instruction::FPToSI:
  case Instruction::FPToUI:
    return (ElemBits <= 32 ? 4.0 : 55.0) * NumElems;
  case Instruction::SIToFP:
  case Instruction::UIToFP: {
    Type *SrcScalar = I->getOperand(0)->getType()->getScalarType();
    unsigned SrcBits =
        SrcScalar->isIntegerTy() ? SrcScalar->getIntegerBitWidth() : 32;
    if (SrcBits <= 32)
      return 4.0 * NumElems;
    return (ScalarTy->isDoubleTy() ? 39.0 : 48.0) * NumElems;
  }
  case Instruction::FPExt:
  case Instruction::FPTrunc:
    return 8.0 * NumElems;
  case Instruction::BitCast:
  case Instruction::PtrToInt:
  case Instruction::IntToPtr:
    return 0.0;
  case Instruction::AddrSpaceCast: {
    auto *SrcPT = dyn_cast<PointerType>(I->getOperand(0)->getType());
    auto *DstPT = dyn_cast<PointerType>(I->getType());
    if (SrcPT && DstPT) {
      unsigned SrcAS = SrcPT->getAddressSpace();
      unsigned DstAS = DstPT->getAddressSpace();
      if ((SrcAS == 1 && DstAS == 0) || (SrcAS == 0 && DstAS == 1) ||
          (SrcAS == 3 && DstAS == 0))
        return 0.0;
      if (SrcAS == 5 && DstAS == 0)
        return 4.0;
      if (SrcAS == 0 && (DstAS == 3 || DstAS == 5))
        return 8.0;
    }
    return 4.0;
  }

  // 10. Sub-register / aggregate ops
  case Instruction::ExtractValue:
  case Instruction::InsertValue:
  case Instruction::Freeze:
    return 0.0;
  case Instruction::ExtractElement:
    return isa<ConstantInt>(I->getOperand(1)) ? 0.0 : 4.0;
  case Instruction::InsertElement:
    return isa<ConstantInt>(I->getOperand(2)) ? 0.0 : 4.0;
  default:
    return std::max(1.0, static_cast<double>(getTypeVGPRSlots(Ty, DL))) * 4.0;
  }
}


static double getGFX1100CycleWeight(const Instruction *I, const DataLayout &DL,
                                    const DARMCostModel &CM) {
  const double Occ = CM.ActiveOccupancy;
  const GlobalLoadTier Tier = CM.LoadTier;

  auto getGlobalLoadCycle = [&](int Slots) -> double {
    if (Slots <= 1) {
      if (Tier == GlobalLoadTier::L1)
        return interpOcc(Occ, kLoadGL1_32Cycles_1100);
      if (Tier == GlobalLoadTier::HBM)
        return interpOcc(Occ, kLoadGHBM_32Cycles_1100);
      return interpOcc(Occ, kLoadGL2_32Cycles_1100);
    }
    int Units64 = std::max(1, (Slots + 1) / 2);
    double C64 = (Tier == GlobalLoadTier::L1)
                     ? interpOcc(Occ, kLoadGL1_64Cycles_1100)
                     : (Tier == GlobalLoadTier::HBM
                            ? interpOcc(Occ, kLoadGHBM_64Cycles_1100)
                            : interpOcc(Occ, kLoadGL2_64Cycles_1100));
    return C64 * static_cast<double>(Units64);
  };

  auto getGlobalAtomicCycle = [&](bool Is64) -> double {
    if (Tier == GlobalLoadTier::L1)
      return Is64 ? interpOcc(Occ, kLoadGL1_64Cycles_1100)
                  : interpOcc(Occ, kLoadGL1_32Cycles_1100);
    if (Tier == GlobalLoadTier::HBM)
      return Is64 ? interpOcc(Occ, kLoadGHBM_64Cycles_1100)
                  : interpOcc(Occ, kAtomicGHBM_32Cycles_1100);
    return Is64 ? interpOcc(Occ, kAtomicGL2_64Cycles_1100)
                : interpOcc(Occ, kAtomicGL2_32Cycles_1100);
  };

  // 1. Load / Store
  if (auto *LI = dyn_cast<LoadInst>(I)) {
    unsigned AS = LI->getPointerAddressSpace();
    int Slots = std::max(1, getTypeVGPRSlots(LI->getType(), DL));
    if (AS == 5)
      return interpOcc(Occ, kLoadScratch32Cycles_1100) * static_cast<double>(Slots);
    if (AS == 3) {
      if (Slots <= 1)
        return interpOcc(Occ, kLoadLDS32Cycles_1100);
      int Units64 = std::max(1, (Slots + 1) / 2);
      return interpOcc(Occ, kLoadLDS64Cycles_1100) * static_cast<double>(Units64);
    }
    if (AS == 4) {
      if (Slots <= 1)
        return interpOcc(Occ, kLoadGL1_32Cycles_1100);
      int Units64 = std::max(1, (Slots + 1) / 2);
      return interpOcc(Occ, kLoadGL1_64Cycles_1100) * static_cast<double>(Units64);
    }
    return getGlobalLoadCycle(Slots);
  }
  if (auto *SI = dyn_cast<StoreInst>(I)) {
    unsigned AS = SI->getPointerAddressSpace();
    int Slots =
        std::max(1, getTypeVGPRSlots(SI->getValueOperand()->getType(), DL));
    if (AS == 5)
      return 29.2 * static_cast<double>(Slots);
    if (AS == 3) {
      if (Slots <= 1)
        return 8.1; // store_lds_32 @ O=4
      int Units64 = std::max(1, (Slots + 1) / 2);
      return 12.3 * static_cast<double>(Units64); // store_lds_64 @ O=4
    }
    if (Slots <= 1)
      return 75.2; // store_global_32 @ O=4
    int Units64 = std::max(1, (Slots + 1) / 2);
    return 81.5 * static_cast<double>(Units64); // store_global_64 @ O=4
  }

  // 2. AtomicRMW / AtomicCmpXchg
  if (auto *RMW = dyn_cast<AtomicRMWInst>(I)) {
    unsigned AS = RMW->getPointerAddressSpace();
    bool Is64 = RMW->getType()->getPrimitiveSizeInBits() > 32;
    if (AS == 3)
      return Is64 ? interpOcc(Occ, kAtomicLDS64Cycles_1100)
                  : interpOcc(Occ, kAtomicLDS32Cycles_1100);
    double BaseC = getGlobalAtomicCycle(Is64);
    if (RMW->getSyncScopeID() == SyncScope::System) {
      auto Op = RMW->getOperation();
      if (Op == AtomicRMWInst::Max || Op == AtomicRMWInst::Min ||
          Op == AtomicRMWInst::UMax || Op == AtomicRMWInst::UMin) {
        return BaseC + (Is64 ? 30.0 : 22.0);
      }
    }
    return BaseC;
  }
  if (auto *CX = dyn_cast<AtomicCmpXchgInst>(I)) {
    unsigned AS = CX->getPointerAddressSpace();
    bool Is64 = CX->getCompareOperand()->getType()->getPrimitiveSizeInBits() > 32;
    if (AS == 3)
      return Is64 ? interpOcc(Occ, kAtomicLDS64Cycles_1100)
                  : interpOcc(Occ, kAtomicLDS32Cycles_1100);
    return getGlobalAtomicCycle(Is64);
  }

  // 3. Select
  if (auto *Sel = dyn_cast<SelectInst>(I))
    return CM.getSelectCost(Sel->getTrueValue(), Sel->getFalseValue(), DL);

  // 4. GEP
  if (auto *GEP = dyn_cast<GetElementPtrInst>(I)) {
    unsigned AS = GEP->getPointerAddressSpace();
    bool Is32BitAS = (AS == 3 || AS == 5);
    if (GEP->hasAllConstantIndices()) {
      if (isConstGepFoldedIntoMemUsers(GEP))
        return 0.0;
      return Is32BitAS ? 2.04 : 7.79;
    }
    if (Is32BitAS)
      return 2.04;
    if (AS == 4)
      return 10.0;
    return 7.79;
  }

  // 5. Calls / Intrinsics / OCML device math (W7900D gfx1100 C1 measurements)
  if (auto *CI = dyn_cast<CallInst>(I)) {
    Type *RetTy = CI->getType();
    double NumElems = static_cast<double>(getNumVecElements(RetTy));
    bool IsF64 = RetTy->getScalarType()->isDoubleTy();

    if (auto *II = dyn_cast<IntrinsicInst>(CI)) {
      switch (II->getIntrinsicID()) {
      case Intrinsic::fma:
      case Intrinsic::fmuladd:
        return (IsF64 ? 62.0 : 1.36) * NumElems;
      case Intrinsic::fabs:
        if (!II->use_empty() &&
            llvm::all_of(II->users(), isAMDGPUFPModifierUser))
          return 0.0;
        return 2.04 * NumElems;
      case Intrinsic::copysign:
        return 4.08 * NumElems;
      case Intrinsic::minnum:
      case Intrinsic::maxnum:
        return (II->hasNoNaNs() ? 1.36 : 2.52) * NumElems;
      case Intrinsic::sqrt:
        return (IsF64 ? 811.3 : 30.3) * NumElems;
      case Intrinsic::exp2:
        return (IsF64 ? 1121.2 : 14.0) * NumElems;
      case Intrinsic::log2:
        return (IsF64 ? 4430.1 : 14.6) * NumElems;
      case Intrinsic::exp:
        return (IsF64 ? 1121.2 : 24.0) * NumElems;
      case Intrinsic::log:
        return (IsF64 ? 4430.1 : 22.6) * NumElems;
      case Intrinsic::sin:
        return (IsF64 ? 2560.6 : 57.6) * NumElems;
      case Intrinsic::cos:
        return (IsF64 ? 2562.8 : 50.6) * NumElems;
      case Intrinsic::powi:
      case Intrinsic::pow:
        return (IsF64 ? 5500.0 : 373.6) * NumElems;
      default:
        return 2.04;
      }
    }

    if (const Function *Callee = CI->getCalledFunction()) {
      StringRef Name = Callee->getName();
      if (Name.starts_with("__ocml_")) {
        if (Name == "__ocml_sin_f32") return 57.6;
        if (Name == "__ocml_sin_f64") return 2560.6;
        if (Name == "__ocml_cos_f32") return 50.6;
        if (Name == "__ocml_cos_f64") return 2562.8;
        if (Name == "__ocml_exp_f32") return 24.0;
        if (Name == "__ocml_exp_f64") return 1121.2;
        if (Name == "__ocml_exp2_f32") return 14.0;
        if (Name == "__ocml_exp2_f64") return 1121.2;
        if (Name == "__ocml_log_f32") return 22.6;
        if (Name == "__ocml_log_f64") return 4430.1;
        if (Name == "__ocml_log2_f32") return 14.6;
        if (Name == "__ocml_log2_f64") return 4430.1;
        if (Name == "__ocml_sqrt_f32") return 30.3;
        if (Name == "__ocml_sqrt_f64") return 811.3;
        if (Name == "__ocml_pown_f32" || Name == "__ocml_pow_f32") return 373.6;
        if (Name == "__ocml_pown_f64" || Name == "__ocml_pow_f64") return 5500.0;
        if (Name == "__ocml_fmod_f32") return 193.4;
        if (Name == "__ocml_fmod_f64") return 670.3;
        if (Name == "__ocml_fma_f32") return 1.36;
        if (Name == "__ocml_fma_f64") return 62.0;
        if (Name == "__ocml_fabs_f32" || Name == "__ocml_fabs_f64") {
          if (!CI->use_empty() &&
              llvm::all_of(CI->users(), isAMDGPUFPModifierUser))
            return 0.0;
          return 2.04;
        }
        if (Name == "__ocml_copysign_f32" || Name == "__ocml_copysign_f64")
          return 4.08;
        if (Name == "__ocml_fmin_f32" || Name == "__ocml_fmin_f64" ||
            Name == "__ocml_fmax_f32" || Name == "__ocml_fmax_f64")
          return 2.52;
      }
    }
    return 25.0;
  }

  Type *Ty = I->getType();
  double NumElems = static_cast<double>(getNumVecElements(Ty));
  Type *ScalarTy = Ty->getScalarType();
  unsigned ElemBits =
      ScalarTy->isIntegerTy() ? ScalarTy->getIntegerBitWidth() : 32;

  switch (I->getOpcode()) {
  // 6. Integer ALU & Div/Rem (W7900D gfx1100 C1)
  case Instruction::Add:
  case Instruction::Sub:
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor:
    if (ElemBits <= 32)
      return 2.04 * NumElems;
    if (ElemBits <= 64)
      return 7.79 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * 2.04 * NumElems;
  case Instruction::Shl:
  case Instruction::LShr:
  case Instruction::AShr:
    if (ElemBits <= 32)
      return 2.04 * NumElems;
    if (ElemBits <= 64)
      return 4.33 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * 2.04 * NumElems;
  case Instruction::Mul:
    return (ElemBits <= 32 ? 7.92 : 26.26) * NumElems;
  case Instruction::UDiv:
    return (ElemBits > 32 ? 111.5 : 34.8) * NumElems;
  case Instruction::SDiv:
    return (ElemBits > 32 ? 99.3 : 49.2) * NumElems;
  case Instruction::URem:
    return (ElemBits > 32 ? 111.5 : 31.5) * NumElems;
  case Instruction::SRem:
    return (ElemBits > 32 ? 99.3 : 43.4) * NumElems;

  // 7. Floating-Point ALU & Div/Rem (W7900D 1/32-rate FP64 = 62.0 vs FP32 = 1.32)
  case Instruction::FAdd:
  case Instruction::FSub:
  case Instruction::FMul:
    return (ScalarTy->isDoubleTy() ? 61.3 : 1.32) * NumElems;
  case Instruction::FNeg:
    if (!I->use_empty() && llvm::all_of(I->users(), isAMDGPUFPModifierUser))
      return 0.0;
    return 2.04 * NumElems;
  case Instruction::FDiv:
    if (ScalarTy->isHalfTy())
      return 14.0 * NumElems;
    if (ScalarTy->isDoubleTy())
      return 738.4 * NumElems;
    return 27.1 * NumElems;
  case Instruction::FRem:
    return (ScalarTy->isDoubleTy() ? 670.3 : 193.4) * NumElems;

  // 8. Compare
  case Instruction::ICmp:
    return 7.0 * NumElems;
  case Instruction::FCmp: {
    Type *OpScalar = I->getOperand(0)->getType()->getScalarType();
    return (OpScalar->isDoubleTy() ? 8.0 : 3.9) * NumElems;
  }

  // 9. Casts
  case Instruction::ZExt:
  case Instruction::SExt:
    return 2.04 * NumElems;
  case Instruction::Trunc:
    return (ScalarTy->isIntegerTy(1) ? 4.08 : 0.0) * NumElems;
  case Instruction::FPToSI:
  case Instruction::FPToUI:
    return (ElemBits <= 32 ? 2.02 : 367.3) * NumElems;
  case Instruction::SIToFP:
  case Instruction::UIToFP: {
    Type *SrcScalar = I->getOperand(0)->getType()->getScalarType();
    unsigned SrcBits =
        SrcScalar->isIntegerTy() ? SrcScalar->getIntegerBitWidth() : 32;
    if (SrcBits <= 32)
      return 2.16 * NumElems;
    return (ScalarTy->isDoubleTy() ? 245.6 : 120.0) * NumElems;
  }
  case Instruction::FPExt:
  case Instruction::FPTrunc:
    return 4.0 * NumElems;
  case Instruction::BitCast:
  case Instruction::PtrToInt:
  case Instruction::IntToPtr:
    return 0.0;
  case Instruction::AddrSpaceCast: {
    auto *SrcPT = dyn_cast<PointerType>(I->getOperand(0)->getType());
    auto *DstPT = dyn_cast<PointerType>(I->getType());
    if (SrcPT && DstPT) {
      unsigned SrcAS = SrcPT->getAddressSpace();
      unsigned DstAS = DstPT->getAddressSpace();
      if ((SrcAS == 1 && DstAS == 0) || (SrcAS == 0 && DstAS == 1) ||
          (SrcAS == 3 && DstAS == 0))
        return 0.0;
      if (SrcAS == 5 && DstAS == 0)
        return 2.04;
      if (SrcAS == 0 && (DstAS == 3 || DstAS == 5))
        return 4.08;
    }
    return 2.04;
  }

  // 10. Sub-register / aggregate ops
  case Instruction::ExtractValue:
  case Instruction::InsertValue:
  case Instruction::Freeze:
    return 0.0;
  case Instruction::ExtractElement:
    return isa<ConstantInt>(I->getOperand(1)) ? 0.0 : 2.04;
  case Instruction::InsertElement:
    return isa<ConstantInt>(I->getOperand(2)) ? 0.0 : 2.04;
  default:
    return std::max(1.0, static_cast<double>(getTypeVGPRSlots(Ty, DL))) * 2.04;
  }
}

double DARMCostModel::getInstructionWeight(const Instruction *I,
                                           const DataLayout &DL) const {
  if (!I || isa<PHINode>(I) || I->isTerminator() ||
      I->isDebugOrPseudoInst() || I->isLifetimeStartOrEnd())
    return 0.0;

  if (Mode == DARMCostMode::Cycles) {
    if (Profile == TargetProfile::GFX1100)
      return getGFX1100CycleWeight(I, DL, *this);
    return getGFX906CycleWeight(I, DL, *this);
  }

  const InstWeightTable Tbl = InstWeightTable::forGFX906();

  // 1. Load / Store
  if (auto *LI = dyn_cast<LoadInst>(I)) {
    unsigned AS = LI->getPointerAddressSpace();
    int Slots = std::max(1, getTypeVGPRSlots(LI->getType(), DL));
    if (AS == 5)
      return Tbl.MemOpScratchPer32b * static_cast<double>(Slots);
    int Ops = std::max(1, (Slots + 3) / 4); // <=128-bit single hw op
    return Tbl.MemOpGlobalFlatLDSConst * static_cast<double>(Ops);
  }
  if (auto *SI = dyn_cast<StoreInst>(I)) {
    unsigned AS = SI->getPointerAddressSpace();
    int Slots =
        std::max(1, getTypeVGPRSlots(SI->getValueOperand()->getType(), DL));
    if (AS == 5)
      return Tbl.MemOpScratchPer32b * static_cast<double>(Slots);
    int Ops = std::max(1, (Slots + 3) / 4);
    return Tbl.MemOpGlobalFlatLDSConst * static_cast<double>(Ops);
  }

  // 2. AtomicRMW / AtomicCmpXchg
  if (auto *RMW = dyn_cast<AtomicRMWInst>(I)) {
    unsigned AS = RMW->getPointerAddressSpace();
    if (AS != 3 && RMW->getSyncScopeID() == SyncScope::System) {
      auto Op = RMW->getOperation();
      if (Op == AtomicRMWInst::Max || Op == AtomicRMWInst::Min ||
          Op == AtomicRMWInst::UMax || Op == AtomicRMWInst::UMin) {
        unsigned Bits = RMW->getType()->getPrimitiveSizeInBits();
        return (Bits > 32) ? Tbl.AtomicGlobalSysMax64
                           : Tbl.AtomicGlobalSysMax32;
      }
    }
    return Tbl.AtomicNative;
  }
  if (isa<AtomicCmpXchgInst>(I))
    return Tbl.AtomicNative;

  // 3. Select
  if (auto *Sel = dyn_cast<SelectInst>(I))
    return getSelectCost(Sel->getTrueValue(), Sel->getFalseValue(), DL);

  // 4. GEP (context-sensitive folding for constant offset feeding mem ops)
  if (auto *GEP = dyn_cast<GetElementPtrInst>(I)) {
    unsigned AS = GEP->getPointerAddressSpace();
    bool Is32BitAS = (AS == 3 || AS == 5);
    if (GEP->hasAllConstantIndices()) {
      if (isConstGepFoldedIntoMemUsers(GEP))
        return Tbl.GepConstFolded;
      return Is32BitAS ? Tbl.GepConst32 : Tbl.GepConst64;
    }
    if (Is32BitAS)
      return Tbl.GepVar32;
    if (AS == 4)
      return Tbl.GepVarConstAS;
    return Tbl.GepVar64;
  }

  // 5. Calls / Intrinsics / OCML device math
  if (auto *CI = dyn_cast<CallInst>(I)) {
    Type *RetTy = CI->getType();
    double NumElems = static_cast<double>(getNumVecElements(RetTy));
    bool IsF64 = RetTy->getScalarType()->isDoubleTy();

    if (auto *II = dyn_cast<IntrinsicInst>(CI)) {
      switch (II->getIntrinsicID()) {
      case Intrinsic::fma:
      case Intrinsic::fmuladd:
        return Tbl.Fma * NumElems;
      case Intrinsic::fabs:
        if (!II->use_empty() &&
            llvm::all_of(II->users(), isAMDGPUFPModifierUser))
          return 0.0;
        return Tbl.FabsStandalone * NumElems;
      case Intrinsic::copysign:
        return Tbl.Copysign * NumElems;
      case Intrinsic::minnum:
      case Intrinsic::maxnum:
        return (II->hasNoNaNs() ? Tbl.MinMaxNNan : Tbl.MinMaxIEEE) * NumElems;
      case Intrinsic::sqrt:
        return (IsF64 ? Tbl.Sqrt64 : Tbl.SqrtIntr32) * NumElems;
      case Intrinsic::exp2:
        return (IsF64 ? Tbl.Exp2F64 : Tbl.Exp2F32) * NumElems;
      case Intrinsic::log2:
        return (IsF64 ? Tbl.Log2F64 : Tbl.Log2F32) * NumElems;
      case Intrinsic::exp:
        return (IsF64 ? Tbl.ExpF64 : Tbl.ExpF32) * NumElems;
      case Intrinsic::log:
        return (IsF64 ? Tbl.LogF64 : Tbl.LogF32) * NumElems;
      case Intrinsic::sin:
        return (IsF64 ? Tbl.SinF64 : Tbl.SinF32) * NumElems;
      case Intrinsic::cos:
        return (IsF64 ? Tbl.CosF64 : Tbl.CosF32) * NumElems;
      case Intrinsic::powi:
        return (IsF64 ? Tbl.PownF64 : Tbl.PownF32) * NumElems;
      case Intrinsic::pow:
        return (IsF64 ? Tbl.PowF64 : Tbl.PowF32) * NumElems;
      default:
        return Tbl.GenericIntrinsic;
      }
    }

    if (const Function *Callee = CI->getCalledFunction()) {
      StringRef Name = Callee->getName();
      if (Name.starts_with("__ocml_")) {
        if (Name == "__ocml_sin_f32") return Tbl.SinF32;
        if (Name == "__ocml_sin_f64") return Tbl.SinF64;
        if (Name == "__ocml_cos_f32") return Tbl.CosF32;
        if (Name == "__ocml_cos_f64") return Tbl.CosF64;
        if (Name == "__ocml_exp_f32") return Tbl.ExpF32;
        if (Name == "__ocml_exp_f64") return Tbl.ExpF64;
        if (Name == "__ocml_exp2_f32") return Tbl.Exp2F32;
        if (Name == "__ocml_exp2_f64") return Tbl.Exp2F64;
        if (Name == "__ocml_log_f32") return Tbl.LogF32;
        if (Name == "__ocml_log_f64") return Tbl.LogF64;
        if (Name == "__ocml_log2_f32") return Tbl.Log2F32;
        if (Name == "__ocml_log2_f64") return Tbl.Log2F64;
        if (Name == "__ocml_sqrt_f32") return Tbl.SqrtOCML32;
        if (Name == "__ocml_sqrt_f64") return Tbl.Sqrt64;
        if (Name == "__ocml_pown_f32") return Tbl.PownF32;
        if (Name == "__ocml_pown_f64") return Tbl.PownF64;
        if (Name == "__ocml_pow_f32") return Tbl.PowF32;
        if (Name == "__ocml_pow_f64") return Tbl.PowF64;
        if (Name == "__ocml_fmod_f32") return Tbl.FPRem32;
        if (Name == "__ocml_fmod_f64") return Tbl.FPRem64;
        if (Name == "__ocml_fma_f32" || Name == "__ocml_fma_f64")
          return Tbl.Fma;
        if (Name == "__ocml_fabs_f32" || Name == "__ocml_fabs_f64") {
          if (!CI->use_empty() &&
              llvm::all_of(CI->users(), isAMDGPUFPModifierUser))
            return 0.0;
          return Tbl.FabsStandalone;
        }
        if (Name == "__ocml_copysign_f32" || Name == "__ocml_copysign_f64")
          return Tbl.Copysign;
        if (Name == "__ocml_fmin_f32" || Name == "__ocml_fmin_f64" ||
            Name == "__ocml_fmax_f32" || Name == "__ocml_fmax_f64")
          return Tbl.MinMaxIEEE;
      }
    }
    return Tbl.GenericCall;
  }

  Type *Ty = I->getType();
  double NumElems = static_cast<double>(getNumVecElements(Ty));
  Type *ScalarTy = Ty->getScalarType();
  unsigned ElemBits =
      ScalarTy->isIntegerTy() ? ScalarTy->getIntegerBitWidth() : 32;

  switch (I->getOpcode()) {
  // 6. Integer ALU & Div/Rem
  case Instruction::Add:
  case Instruction::Sub:
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor:
    if (ElemBits <= 32)
      return Tbl.IntAlu32 * NumElems;
    if (ElemBits <= 64)
      return Tbl.IntAlu64 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * NumElems;
  case Instruction::Shl:
  case Instruction::LShr:
  case Instruction::AShr:
    if (ElemBits <= 64)
      return Tbl.IntShift64 * NumElems;
    return static_cast<double>((ElemBits + 31) / 32) * NumElems;
  case Instruction::Mul:
    if (ElemBits <= 32)
      return Tbl.IntMul32 * NumElems;
    return Tbl.IntMul64 * NumElems;
  case Instruction::UDiv:
    return ((ElemBits > 32) ? Tbl.IntUDiv64 : Tbl.IntUDiv32) * NumElems;
  case Instruction::SDiv:
    return ((ElemBits > 32) ? Tbl.IntSDiv64 : Tbl.IntSDiv32) * NumElems;
  case Instruction::URem:
    return ((ElemBits > 32) ? Tbl.IntURem64 : Tbl.IntURem32) * NumElems;
  case Instruction::SRem:
    return ((ElemBits > 32) ? Tbl.IntSRem64 : Tbl.IntSRem32) * NumElems;

  // 7. Floating-Point ALU & Div/Rem
  case Instruction::FAdd:
  case Instruction::FSub:
  case Instruction::FMul:
    return Tbl.FPAlu * NumElems;
  case Instruction::FNeg:
    if (!I->use_empty() && llvm::all_of(I->users(), isAMDGPUFPModifierUser))
      return 0.0;
    return Tbl.FPAlu * NumElems;
  case Instruction::FDiv:
    if (ScalarTy->isHalfTy())
      return Tbl.FPDiv16 * NumElems;
    if (ScalarTy->isDoubleTy())
      return Tbl.FPDiv64 * NumElems;
    return Tbl.FPDiv32 * NumElems;
  case Instruction::FRem:
    return (ScalarTy->isDoubleTy() ? Tbl.FPRem64 : Tbl.FPRem32) * NumElems;

  // 8. Compare
  case Instruction::ICmp:
  case Instruction::FCmp:
    return Tbl.Cmp * NumElems;

  // 9. Casts
  case Instruction::ZExt:
  case Instruction::SExt:
    return Tbl.ZExtSExt * NumElems;
  case Instruction::Trunc:
    return (ScalarTy->isIntegerTy(1) ? Tbl.TruncToI1 : Tbl.TruncOther) *
           NumElems;
  case Instruction::FPToSI:
  case Instruction::FPToUI: {
    if (ElemBits <= 32)
      return Tbl.FPToInt32 * NumElems;
    Type *SrcScalar = I->getOperand(0)->getType()->getScalarType();
    return (SrcScalar->isDoubleTy() ? Tbl.FP64ToInt64 : Tbl.FP32ToInt64) *
           NumElems;
  }
  case Instruction::SIToFP:
  case Instruction::UIToFP: {
    Type *SrcScalar = I->getOperand(0)->getType()->getScalarType();
    unsigned SrcBits =
        SrcScalar->isIntegerTy() ? SrcScalar->getIntegerBitWidth() : 32;
    if (SrcBits <= 32)
      return Tbl.Int32ToFP * NumElems;
    return (ScalarTy->isDoubleTy() ? Tbl.Int64ToFP64 : Tbl.Int64ToFP32) *
           NumElems;
  }
  case Instruction::FPExt:
  case Instruction::FPTrunc:
    return Tbl.FPExtTrunc * NumElems;
  case Instruction::BitCast:
  case Instruction::PtrToInt:
  case Instruction::IntToPtr:
    return Tbl.ZeroCostCast;
  case Instruction::AddrSpaceCast: {
    auto *SrcPT = dyn_cast<PointerType>(I->getOperand(0)->getType());
    auto *DstPT = dyn_cast<PointerType>(I->getType());
    if (SrcPT && DstPT) {
      unsigned SrcAS = SrcPT->getAddressSpace();
      unsigned DstAS = DstPT->getAddressSpace();
      if ((SrcAS == 1 && DstAS == 0) || (SrcAS == 0 && DstAS == 1) ||
          (SrcAS == 3 && DstAS == 0))
        return 0.0;
      if (SrcAS == 5 && DstAS == 0)
        return Tbl.AscScratchToFlat;
      if (SrcAS == 0 && (DstAS == 3 || DstAS == 5))
        return Tbl.AscFlatToLDSOrScratch;
    }
    return 1.0;
  }

  // 10. Sub-register / aggregate ops
  case Instruction::ExtractValue:
  case Instruction::InsertValue:
  case Instruction::Freeze:
    return 0.0;
  case Instruction::ExtractElement:
    return isa<ConstantInt>(I->getOperand(1)) ? 0.0 : 1.0;
  case Instruction::InsertElement:
    return isa<ConstantInt>(I->getOperand(2)) ? 0.0 : 1.0;
  default:
    return std::max(1.0, static_cast<double>(getTypeVGPRSlots(Ty, DL)));
  }
}
