//===- FullILPSolver.h - Built-in HiGHS 2-Way Guard-Segment ILP -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// In-compiler exact 2-way guard-segment MILP solver for Stage-1 B2B melding
// using the HiGHS C++ API (compiled with DARM_WITH_HIGHS=ON).
//
// Formulation (Two-Path Exact MILP + Polynomial Guard Layering):
//   - Small/Medium blocks (|P| <= ChunkCandThresh and max(NL, NR) <= ChunkMaxN):
//       Compact global acyclic matching MILP (x_m, y_s) with lazy cycle cuts,
//       order-preserving symmetry breaking, and on-demand 2-cycle cliques.
//   - Large blocks (|P| > ChunkCandThresh or max(NL, NR) > ChunkMaxN):
//       Anchor-aligned topological micro-tile DP alignment coalesced into
//       monotone convex windows (W <= ChunkWinMaxInsts, |C| <= ChunkWinMaxCands)
//       with asymmetric gap expansion, solved sequentially by the exact same
//       MILP solver with cross-window producer & select propagation.
//       Monotone disjoint convex windows guarantee global 1-to-1 & acyclicity.
//   - Post-solve: Exact polynomial-time guard-segment layering with ALAP
//       sinking of unguarded shared nodes to minimize VGPR live ranges.
//   - Deterministic execution: single-threaded (threads=1, random_seed=0),
//       LP simplex iteration limit & MIP node limit, hard wall-clock safety cap.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H
#define LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace darm_stage1 {

/// IR-independent Stage-1 matching instance.
struct Stage1Cand {
  unsigned U = 0;
  unsigned V = 0;
  unsigned O = 0;
  double B = 0.0;
  std::vector<unsigned> Reqs;
};

struct Stage1Select {
  double Sigma = 0.0;
  int ProdU = -1;
  int ProdV = -1;
  bool IsExit = false;
};

struct Stage1Instance {
  std::string Fn, L, R;
  unsigned NL = 0, NR = 0;
  std::vector<uint8_t> NonSpecL; // 1 iff !canSafelySpeculate (exact Stage-2 set)
  std::vector<uint8_t> NonSpecR;
  // IR retention score for an instruction assigned to a guarded layer.
  std::vector<unsigned> GuardScoresL, GuardScoresR;
  std::vector<std::pair<unsigned, unsigned>> EdgesL;
  std::vector<std::pair<unsigned, unsigned>> EdgesR;
  std::vector<Stage1Cand> Cands;
  std::vector<Stage1Select> Selects;
  // Constant select cost for canonical-diamond exit PHIs whose incoming values
  // are not both internal matched-candidate instructions (included directly in
  // the unified objective so Stage-1 ObjFull === Stage-2 NetGain).
  double UnmodeledExitSel = 0.0;
  // Normalized baseline speculation cost when no speculable instructions are
  // merged: sum_{u in SpecL} SpecLMult * W_u + sum_{v in SpecR} SpecRMult * W_v.
  // Merging (u, v) avoids speculating u and v, so Cand.B includes
  // SpecLMult * W_u + SpecRMult * W_v; subtracting BaseSpecCost yields the exact
  // net objective MergedBenefit - SpecCost with zero new ILP vars/constraints.
  double BaseSpecCost = 0.0;
  // Dynamic wavefront execution count n_merged of the merged block (used to
  // rescale the normalized ILP objective back to wavefront-count units).
  double NMergedScale = 1.0;
};

inline uint64_t packPair(unsigned U, unsigned V) {
  return (static_cast<uint64_t>(U) << 32) | static_cast<uint64_t>(V);
}

/// Compute the canonical 64-bit FNV-1a structural hash of a Stage1Instance
/// for the per-function solver cache.
inline std::string
computeStage1StructuralHash(const Stage1Instance &Inst,
                            bool IsCanonicalDiamond) {
  uint64_t H64 = 0xCBF29CE484222325ULL;
  auto fnvBytes = [&](const void *Ptr, size_t Len) {
    const auto *P = static_cast<const uint8_t *>(Ptr);
    for (size_t I = 0; I < Len; ++I) {
      H64 ^= P[I];
      H64 *= 0x100000001B3ULL;
    }
  };
  auto fnvStr = [&](const std::string &S) {
    fnvBytes(S.data(), S.size());
    uint8_t Z = 0;
    fnvBytes(&Z, 1);
  };
  auto fnvU32 = [&](uint32_t X) {
    uint8_t B[4] = {uint8_t(X & 0xFF), uint8_t((X >> 8) & 0xFF),
                    uint8_t((X >> 16) & 0xFF), uint8_t((X >> 24) & 0xFF)};
    fnvBytes(B, 4);
  };
  fnvStr(Inst.Fn);
  fnvStr(Inst.L);
  fnvStr(Inst.R);
  fnvU32(Inst.NL);
  fnvU32(Inst.NR);
  fnvU32(IsCanonicalDiamond ? 1u : 0u);
  for (unsigned U = 0; U < Inst.NL; ++U)
    fnvU32(U < Inst.NonSpecL.size() ? static_cast<uint32_t>(Inst.NonSpecL[U])
                                    : 0u);
  for (unsigned V = 0; V < Inst.NR; ++V)
    fnvU32(V < Inst.NonSpecR.size() ? static_cast<uint32_t>(Inst.NonSpecR[V])
                                    : 0u);
  for (unsigned Score : Inst.GuardScoresL)
    fnvU32(Score);
  for (unsigned Score : Inst.GuardScoresR)
    fnvU32(Score);
  fnvU32(static_cast<uint32_t>(Inst.EdgesL.size()));
  for (const auto &E : Inst.EdgesL) {
    fnvU32(E.first);
    fnvU32(E.second);
  }
  fnvU32(static_cast<uint32_t>(Inst.EdgesR.size()));
  for (const auto &E : Inst.EdgesR) {
    fnvU32(E.first);
    fnvU32(E.second);
  }
  fnvU32(static_cast<uint32_t>(Inst.Cands.size()));
  for (const auto &C : Inst.Cands) {
    fnvU32(C.U);
    fnvU32(C.V);
    fnvU32(C.O);
    fnvU32(static_cast<uint32_t>(std::llround(C.B * 10000.0)));
    fnvU32(static_cast<uint32_t>(C.Reqs.size()));
    for (unsigned RIdx : C.Reqs)
      fnvU32(RIdx);
  }
  fnvU32(static_cast<uint32_t>(std::llround(Inst.BaseSpecCost * 10000.0)));
  fnvU32(static_cast<uint32_t>(Inst.Selects.size()));
  for (const auto &S : Inst.Selects) {
    fnvU32(static_cast<uint32_t>(std::llround(S.Sigma * 100.0)));
    fnvU32(static_cast<uint32_t>(S.ProdU + 1));
    fnvU32(static_cast<uint32_t>(S.ProdV + 1));
    fnvU32(S.IsExit ? 1u : 0u);
  }
  char HexBuf[20];
  std::snprintf(HexBuf, sizeof(HexBuf), "%016llx",
                static_cast<unsigned long long>(H64));
  return std::string(HexBuf);
}

struct FullILPConfig {
  bool IsCanonicalDiamond = true;
  double CostSplit1Way = 4.0;
  double CostSplit2Way = 7.0;
  double RetainedExtra1Way = 0.0;
  double RetainedExtra2Way = 0.0;
  /// Optional normalized eliminated outer-branch credit (>= 0 overrides
  /// IsCanonicalDiamond ? CostSplit2Way : 0.0) in per-merged-wavefront units.
  double OuterBranchCredit = -1.0;
  unsigned MaxBranchSplits = 16;
  /// Deterministic per-block LP simplex iteration limit (0 = unlimited).
  int64_t MaxLpIters = 120000;
  /// Deterministic MIP node limit per block (0 = unlimited).
  int64_t MaxMipNodes = 2000;
  /// Hard wall-clock safety cap in seconds (aborts via report_fatal_error).
  double SafetyTimeoutSec = 600.0;
  /// Large-block segmented sequential MILP thresholds and window parameters.
  unsigned ChunkCandThresh = 2500;
  unsigned ChunkMaxN = 200;
  unsigned ChunkTileSize = 16;
  unsigned ChunkWinMaxInsts = 96;
  unsigned ChunkWinMaxCands = 2400;
  int64_t ChunkWinMaxLpIters = 25000;
  int64_t ChunkWinMaxMipNodes = 500;
  bool AuditStats = false;
  bool CaptureAuditOnly = false;
};

struct FullILPResult {
  bool Valid = false;       // True iff a direct (u,v,o,g,h) plan is populated
  bool Certified = false;   // True iff proven globally optimal (within 1e-6)
  bool UsedChunking = false;// True iff solved via segmented sequential MILP
  std::string Status;       // e.g. Optimal, Optimal+TOPO, ChunkMILP(k/m), Limit(lp_iters)
  std::string LimitHit = "none";
  std::string AuditLine;    // none | lp_iters | node_limit | time_limit | cut_limit | fn_budget | no_highs
  double ObjFull = 0.0;     // Exact 2-way full objective
  double DualBound = 0.0;   // Global upper bound (or primal obj when chunked)
  double GapPct = 0.0;      // Optimality gap (%)
  int64_t MipNodes = 0;     // Total HiGHS MIP nodes explored
  int64_t LpIters = 0;      // Cumulative HiGHS LP simplex iterations
  double SolveMs = 0.0;     // Wall-clock solve time (ms)

  std::vector<unsigned> ChosenCands;
  std::vector<std::pair<unsigned, unsigned>> Pairs;
  std::vector<uint8_t> PairSwap;
  std::vector<uint8_t> GL, GR;
  std::vector<unsigned> HL, HR;
  unsigned PlanH = 0;
  unsigned Num1Way = 0;
  unsigned Num2Way = 0;
  std::vector<std::string> SegKinds;
};

/// Returns true iff opt was compiled with HiGHS C++ API support.
bool isBuiltinHiGHSAvailable();

/// Solve the full 2-way guard-segment B2B problem on a pre-built Stage1Instance
/// via global exact MILP (small/medium blocks) or anchor-aligned segmented
/// sequential exact MILP (large blocks).
FullILPResult solveFullILP2Way(const Stage1Instance &Inst,
                               unsigned CompatPairCount,
                               const FullILPConfig &Cfg);

/// Unified Stage-1 solver interface: takes a canonical Stage1Instance and
/// returns a Stage-1 matching and direct 2-way guard/layer schedule.
class Stage1Solver {
public:
  virtual ~Stage1Solver() = default;
  virtual FullILPResult solve(const Stage1Instance &Inst,
                              unsigned CompatPairCount,
                              const FullILPConfig &Cfg) const = 0;
};

/// Exact 2-way guard-segment MILP solver (HiGHS) with anchor-aligned segmented
/// sequential MILP for large blocks.
class FullILPStage1Solver final : public Stage1Solver {
public:
  FullILPResult solve(const Stage1Instance &Inst, unsigned CompatPairCount,
                      const FullILPConfig &Cfg) const override;
};

struct DARMPhaseProfile {
  double RecognizeMs = 0.0;
  double PrepareMs = 0.0;
  double RegAnalyzerMs = 0.0;
  double EvalB2BMs = 0.0;
  double EvalR2RMs = 0.0;
  double EvalB2RMs = 0.0;
  double BuildInstMs = 0.0;
  double Stage1SolveMs = 0.0;
  double Stage1CacheHitMs = 0.0;
  double Stage2SchedMs = 0.0;
  double CommitMs = 0.0;
  double RecomputeMs = 0.0;
  double CacheSnapMs = 0.0;
  uint64_t EvalCalls = 0;
  uint64_t PrepareCalls = 0;
  uint64_t Stage1SolveCalls = 0;
  uint64_t Stage1CacheHits = 0;
  uint64_t CacheErased = 0;
  uint64_t CacheKept = 0;
  void reset() { *this = DARMPhaseProfile{}; }
};
extern DARMPhaseProfile gDARMProf;

} // namespace darm_stage1

#ifndef DARM_STAGE1_STANDALONE
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"

namespace llvm {
namespace darm_qap {

using PairKey = std::pair<unsigned, unsigned>;
using ValPair = std::pair<const Value *, const Value *>;

struct Stage1MatchResult {
  SmallVector<PairKey, 64> Matching;
  unsigned AcyclicComponents = 0;
  double QAPObjective = 0.0;
};
using AcyclicQAPResult = Stage1MatchResult;

/// Canonical Stage-1 instance builder for the built-in MILP solver.
template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename IsSpecFn,
          typename SelectCostFn>
darm_stage1::Stage1Instance buildStage1Instance(
    const BasicBlock *LeftBB, const BasicBlock *RightBB, const BlockDDGT &DDGL,
    const BlockDDGT &DDGR, const DenseSet<PairKey> &MergePhiSeedSet,
    const DenseSet<ValPair> &FreeExtSelects, double MergeMult,
    double SpecLMult, double SpecRMult, CanMatchFn &&canMatch,
    IsCommFn &&isComm2Op, InstBenFn &&getInstBen, CoalesceFn &&getCoalesce,
    IsSpecFn &&canSpec, SelectCostFn &&getSelectCost,
    unsigned *OutCompatPairCount = nullptr) {
  darm_stage1::Stage1Instance Inst;
  const unsigned NL = DDGL.Insts.size();
  const unsigned NR = DDGR.Insts.size();
  if (OutCompatPairCount)
    *OutCompatPairCount = 0;
  if (NL == 0 || NR == 0)
    return Inst;

  auto sigmaCost = [&](const Value *A, const Value *B) -> double {
    return getSelectCost(A, B);
  };
  auto isBadExtSel = [&](Instruction *U, Instruction *V) -> bool {
    if (!isa<SelectInst>(U) || !isa<SelectInst>(V))
      return false;
    if (U->getOperand(0) == V->getOperand(0))
      return false;
    auto *CL = dyn_cast<Instruction>(U->getOperand(0));
    auto *CR = dyn_cast<Instruction>(V->getOperand(0));
    return !(CL && CR && CL->getParent() == LeftBB &&
             CR->getParent() == RightBB && canMatch(CL, CR));
  };

  Inst.Fn = LeftBB->getParent()->getName().str();
  Inst.L = LeftBB->getName().str();
  Inst.R = RightBB->getName().str();
  Inst.NL = NL;
  Inst.NR = NR;
  Inst.NonSpecL.resize(NL, 0);
  Inst.NonSpecR.resize(NR, 0);
  double BaseSpec = 0.0;
  for (unsigned U = 0; U < NL; ++U) {
    bool S = canSpec(DDGL.Insts[U]);
    Inst.NonSpecL[U] = S ? 0 : 1;
    if (S && SpecLMult > 0.0)
      BaseSpec += SpecLMult * getInstBen(DDGL.Insts[U]);
  }
  for (unsigned V = 0; V < NR; ++V) {
    bool S = canSpec(DDGR.Insts[V]);
    Inst.NonSpecR[V] = S ? 0 : 1;
    if (S && SpecRMult > 0.0)
      BaseSpec += SpecRMult * getInstBen(DDGR.Insts[V]);
  }
  Inst.BaseSpecCost = BaseSpec;

  for (unsigned U = 0; U < NL; ++U)
    for (unsigned S : DDGL.Succs[U])
      Inst.EdgesL.push_back({U, S});
  for (unsigned V = 0; V < NR; ++V)
    for (unsigned S : DDGR.Succs[V])
      Inst.EdgesR.push_back({V, S});

  DenseSet<PairKey> PairSetP;
  SmallVector<PairKey, 128> CompatPairs;
  for (unsigned U = 0; U < NL; ++U) {
    for (unsigned V = 0; V < NR; ++V) {
      if (canMatch(DDGL.Insts[U], DDGR.Insts[V]) &&
          !isBadExtSel(DDGL.Insts[U], DDGR.Insts[V])) {
        PairSetP.insert({U, V});
        CompatPairs.push_back({U, V});
      }
    }
  }
  if (OutCompatPairCount)
    *OutCompatPairCount = CompatPairs.size();
  if (CompatPairs.empty())
    return Inst;

  DenseMap<ValPair, unsigned> SelToIdx;
  auto getOrAddSel = [&](const Value *A, const Value *B,
                         bool IsExit) -> unsigned {
    auto It = SelToIdx.find({A, B});
    if (It != SelToIdx.end()) {
      if (IsExit)
        Inst.Selects[It->second].IsExit = true;
      return It->second;
    }
    int PU = -1, PV = -1;
    auto *IA = dyn_cast<Instruction>(A);
    auto *IB = dyn_cast<Instruction>(B);
    if (IA && IB && IA->getParent() == LeftBB && IB->getParent() == RightBB) {
      auto ItA = DDGL.InstToIdx.find(IA);
      auto ItB = DDGR.InstToIdx.find(IB);
      if (ItA != DDGL.InstToIdx.end() && ItB != DDGR.InstToIdx.end()) {
        unsigned IU = ItA->second;
        unsigned IV = ItB->second;
        if (PairSetP.count({IU, IV})) {
          PU = static_cast<int>(IU);
          PV = static_cast<int>(IV);
        }
      }
    }
    unsigned Id = Inst.Selects.size();
    SelToIdx[{A, B}] = Id;
    Inst.Selects.push_back({sigmaCost(A, B), PU, PV, IsExit});
    return Id;
  };

  for (const auto &EP : MergePhiSeedSet)
    getOrAddSel(DDGL.Insts[EP.first], DDGR.Insts[EP.second], /*IsExit=*/true);

  for (const auto &PK : CompatPairs) {
    unsigned U = PK.first, V = PK.second;
    Instruction *IU = DDGL.Insts[U], *IV = DDGR.Insts[V];
    double Wu = getInstBen(IU), Wv = getInstBen(IV);
    bool SpecU = canSpec(IU), SpecV = canSpec(IV);
    double PosPen =
        1e-4 * std::abs(double(U) / double(NL) - double(V) / double(NR));
    double BaseB = MergeMult * (std::min(Wu, Wv) + getCoalesce(IU, IV)) +
                   (SpecU ? SpecLMult * Wu : 0.0) +
                   (SpecV ? SpecRMult * Wv : 0.0) - PosPen;
    unsigned MaxO = (isComm2Op(IU) && IU->getNumOperands() == 2) ? 2 : 1;
    for (unsigned O = 0; O < MaxO; ++O) {
      darm_stage1::Stage1Cand C;
      C.U = U;
      C.V = V;
      C.O = O;
      C.B = BaseB;
      DenseSet<ValPair> Seen;
      unsigned NumOps = IU->getNumOperands();
      for (unsigned K = 0; K < NumOps; ++K) {
        Value *OpL = IU->getOperand(K);
        Value *OpR = IV->getOperand((O == 1 && NumOps == 2) ? (1 - K) : K);
        if (OpL == OpR || isa<UndefValue>(OpL) || isa<UndefValue>(OpR) ||
            FreeExtSelects.count({OpL, OpR}))
          continue;
        if (!Seen.insert({OpL, OpR}).second)
          continue;
        C.Reqs.push_back(getOrAddSel(OpL, OpR, /*IsExit=*/false));
      }
      Inst.Cands.push_back(std::move(C));
    }
  }
  return Inst;
}

} // namespace darm_qap
} // namespace llvm
#endif // DARM_STAGE1_STANDALONE

#endif // LLVM_TRANSFORMS_CFMELDER_FULLILPSOLVER_H
