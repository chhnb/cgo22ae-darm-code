//===- FullILPSolver.cpp - Built-in HiGHS 2-Way Guard-Segment ILP -*- C++ -*-=//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FullILPSolver.h"
#include "DARMCostModel.h"
#include "llvm/Support/ErrorHandling.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#ifdef DARM_HAVE_HIGHS
#include "Highs.h"
#endif

namespace darm_stage1 {

bool isBuiltinHiGHSAvailable() {
#ifdef DARM_HAVE_HIGHS
  return true;
#else
  return false;
#endif
}

namespace {

using Clock = std::chrono::steady_clock;

static double elapsedMs(Clock::time_point T0) {
  return std::chrono::duration<double, std::milli>(Clock::now() - T0).count();
}

static std::vector<std::string>
computeSegKinds(unsigned NL, unsigned NR, const std::vector<uint8_t> &GL,
                const std::vector<uint8_t> &GR, const std::vector<unsigned> &HL,
                const std::vector<unsigned> &HR, unsigned HVal) {
  std::vector<std::string> Kinds;
  Kinds.reserve(HVal);
  for (unsigned K = 0; K < HVal; ++K) {
    bool HasL = false, HasR = false;
    for (unsigned U = 0; U < NL; ++U)
      if (GL[U] && HL[U] == K) {
        HasL = true;
        break;
      }
    for (unsigned V = 0; V < NR; ++V)
      if (GR[V] && HR[V] == K) {
        HasR = true;
        break;
      }
    if (HasL && HasR)
      Kinds.push_back("2way");
    else if (HasL)
      Kinds.push_back("1way-L");
    else if (HasR)
      Kinds.push_back("1way-R");
    else
      Kinds.push_back("empty");
  }
  return Kinds;
}

static std::vector<unsigned>
computeGuardScores(const Stage1Instance &Inst, const std::vector<uint8_t> &GL,
                   const std::vector<uint8_t> &GR,
                   const std::vector<unsigned> &HL,
                   const std::vector<unsigned> &HR, unsigned Layers) {
  std::vector<unsigned> Scores(Layers);
  for (unsigned U = 0; U < Inst.GuardScoresL.size(); ++U)
    if (GL[U])
      Scores[HL[U]] += Inst.GuardScoresL[U];
  for (unsigned V = 0; V < Inst.GuardScoresR.size(); ++V)
    if (GR[V])
      Scores[HR[V]] += Inst.GuardScoresR[V];
  return Scores;
}

static double guardSplitCost(const Stage1Instance &Inst,
                             const FullILPConfig &Cfg,
                             const std::vector<uint8_t> &GL,
                             const std::vector<uint8_t> &GR,
                             const std::vector<unsigned> &HL,
                             const std::vector<unsigned> &HR,
                             const std::vector<std::string> &Kinds,
                             unsigned Num1Way, unsigned Num2Way) {
  double Cost = Cfg.CostSplit1Way * Num1Way + Cfg.CostSplit2Way * Num2Way;
  if (Cfg.RetainedExtra1Way == 0.0 && Cfg.RetainedExtra2Way == 0.0)
    return Cost;
  auto Scores = computeGuardScores(Inst, GL, GR, HL, HR, Kinds.size());
  for (unsigned K = 0; K < Kinds.size(); ++K)
    if (Scores[K] >= llvm::DARMCostModel::GuardSkipThreshold)
      Cost += Kinds[K] == "2way" ? Cfg.RetainedExtra2Way
                                : Cfg.RetainedExtra1Way;
  return Cost;
}

/// Find a minimal cycle of matched pairs (u, v) in the contracted graph
/// (G_L U G_R) / M via shortest-path BFS from each matched supernode back to
/// itself. Returns empty vector iff contracted graph is acyclic.
static std::vector<std::pair<unsigned, unsigned>>
findMinimalCyclePairs(unsigned NL, unsigned NR,
                      const std::vector<std::pair<unsigned, unsigned>> &EdgesL,
                      const std::vector<std::pair<unsigned, unsigned>> &EdgesR,
                      const std::vector<std::pair<unsigned, unsigned>> &Pairs) {
  if (Pairs.empty())
    return {};
  const unsigned M = Pairs.size();
  std::vector<int> PairOfL(NL, -1), PairOfR(NR, -1);
  for (unsigned I = 0; I < M; ++I) {
    PairOfL[Pairs[I].first] = static_cast<int>(I);
    PairOfR[Pairs[I].second] = static_cast<int>(I);
  }
  const unsigned NumNodes = M + NL + NR;
  auto nodeL = [&](unsigned U) -> unsigned {
    return (PairOfL[U] >= 0) ? static_cast<unsigned>(PairOfL[U]) : (M + U);
  };
  auto nodeR = [&](unsigned V) -> unsigned {
    return (PairOfR[V] >= 0) ? static_cast<unsigned>(PairOfR[V]) : (M + NL + V);
  };

  std::vector<std::vector<unsigned>> Adj(NumNodes);
  std::vector<unsigned> Indeg(NumNodes, 0);
  for (const auto &E : EdgesL) {
    unsigned A = nodeL(E.first), B = nodeL(E.second);
    if (A == B)
      return {Pairs[A]};
    Adj[A].push_back(B);
    Indeg[B]++;
  }
  for (const auto &E : EdgesR) {
    unsigned A = nodeR(E.first), B = nodeR(E.second);
    if (A == B)
      return {Pairs[A]};
    Adj[A].push_back(B);
    Indeg[B]++;
  }

  // Fast Kahn check for acyclicity
  std::queue<unsigned> Q;
  for (unsigned I = 0; I < NumNodes; ++I)
    if (Indeg[I] == 0)
      Q.push(I);
  unsigned Visited = 0;
  while (!Q.empty()) {
    unsigned U = Q.front();
    Q.pop();
    Visited++;
    for (unsigned W : Adj[U])
      if (--Indeg[W] == 0)
        Q.push(W);
  }
  if (Visited == NumNodes)
    return {};

  // Find shortest cycle passing through a remaining cyclic matched supernode
  std::vector<std::pair<unsigned, unsigned>> BestCycle;
  std::vector<int> Parent(NumNodes, -1);
  for (unsigned Start = 0; Start < M; ++Start) {
    if (Indeg[Start] == 0)
      continue;
    std::fill(Parent.begin(), Parent.end(), -1);
    std::queue<unsigned> BfsQ;
    for (unsigned W : Adj[Start]) {
      if (W == Start)
        return {Pairs[Start]};
      if (Indeg[W] > 0 && Parent[W] == -1) {
        Parent[W] = static_cast<int>(Start);
        BfsQ.push(W);
      }
    }
    bool Found = false;
    while (!BfsQ.empty() && !Found) {
      unsigned Cur = BfsQ.front();
      BfsQ.pop();
      for (unsigned W : Adj[Cur]) {
        if (W == Start) {
          std::vector<std::pair<unsigned, unsigned>> Cyc;
          Cyc.push_back(Pairs[Start]);
          unsigned X = Cur;
          while (X != Start) {
            if (X < M)
              Cyc.push_back(Pairs[X]);
            X = static_cast<unsigned>(Parent[X]);
          }
          if (BestCycle.empty() || Cyc.size() < BestCycle.size())
            BestCycle = std::move(Cyc);
          Found = true;
          break;
        }
        if (Indeg[W] > 0 && Parent[W] == -1) {
          Parent[W] = static_cast<int>(Cur);
          BfsQ.push(W);
        }
      }
    }
    if (!BestCycle.empty() && BestCycle.size() <= 2)
      break;
  }
  return BestCycle;
}

struct DerivedSolution {
  bool Valid = false;
  bool FeasibleHmax = false;
  std::vector<unsigned> ChosenCands;
  std::vector<uint8_t> Y;
  std::vector<uint8_t> GL, GR;
  std::vector<unsigned> HL, HR;
  unsigned H = 0;
  unsigned Num1Way = 0;
  unsigned Num2Way = 0;
  std::vector<std::string> SegKinds;
  double ObjStage1 = 0.0;
  double SplitCost2Way = 0.0;
  double ObjFull2Way = 0.0;
  std::vector<double> TL, TR;
};

static DerivedSolution deriveFullSolution(const Stage1Instance &Inst,
                                          const std::vector<unsigned> &Chosen,
                                          const FullILPConfig &Cfg) {
  DerivedSolution D;
  const unsigned NL = Inst.NL, NR = Inst.NR;
  const unsigned NumC = Inst.Cands.size(), NumS = Inst.Selects.size();
  const double Kappa2 = Cfg.CostSplit2Way;
  const double Kappa0 = (Cfg.OuterBranchCredit >= 0.0)
                            ? Cfg.OuterBranchCredit
                            : (Cfg.IsCanonicalDiamond ? Kappa2 : 0.0);

  std::vector<uint8_t> MatchedL(NL, 0), MatchedR(NR, 0);
  std::vector<std::pair<unsigned, unsigned>> Pairs;
  Pairs.reserve(Chosen.size());
  std::set<std::pair<unsigned, unsigned>> PairSet;
  for (unsigned CIdx : Chosen) {
    if (CIdx >= NumC)
      return D;
    unsigned U = Inst.Cands[CIdx].U, V = Inst.Cands[CIdx].V;
    if (MatchedL[U] || MatchedR[V])
      return D; // C1 violation
    MatchedL[U] = 1;
    MatchedR[V] = 1;
    Pairs.push_back({U, V});
    PairSet.insert({U, V});
  }

  // Build contracted graph for topological sort (C2 + exact h_L/h_R + t_L/t_R)
  const unsigned M = Pairs.size();
  std::vector<int> PairOfL(NL, -1), PairOfR(NR, -1);
  for (unsigned I = 0; I < M; ++I) {
    PairOfL[Pairs[I].first] = static_cast<int>(I);
    PairOfR[Pairs[I].second] = static_cast<int>(I);
  }
  const unsigned NumNodes = M + NL + NR;
  auto nodeL = [&](unsigned U) -> unsigned {
    return (PairOfL[U] >= 0) ? static_cast<unsigned>(PairOfL[U]) : (M + U);
  };
  auto nodeR = [&](unsigned V) -> unsigned {
    return (PairOfR[V] >= 0) ? static_cast<unsigned>(PairOfR[V]) : (M + NL + V);
  };

  std::vector<std::vector<unsigned>> Adj(NumNodes);
  std::vector<unsigned> Indeg(NumNodes, 0);
  for (const auto &E : Inst.EdgesL) {
    unsigned A = nodeL(E.first), B = nodeL(E.second);
    if (A == B)
      return D; // self-loop cycle
    Adj[A].push_back(B);
    Indeg[B]++;
  }
  for (const auto &E : Inst.EdgesR) {
    unsigned A = nodeR(E.first), B = nodeR(E.second);
    if (A == B)
      return D;
    Adj[A].push_back(B);
    Indeg[B]++;
  }

  std::vector<unsigned> TopoOrder;
  TopoOrder.reserve(NumNodes);
  std::queue<unsigned> Q;
  for (unsigned I = 0; I < NumNodes; ++I)
    if (Indeg[I] == 0)
      Q.push(I);
  while (!Q.empty()) {
    unsigned U = Q.front();
    Q.pop();
    TopoOrder.push_back(U);
    for (unsigned W : Adj[U])
      if (--Indeg[W] == 0)
        Q.push(W);
  }
  if (TopoOrder.size() != NumNodes)
    return D; // C2 cycle violation

  // Exact minimal y_s
  D.Y.assign(NumS, 0);
  for (unsigned CIdx : Chosen) {
    for (unsigned SIdx : Inst.Cands[CIdx].Reqs) {
      const auto &Sel = Inst.Selects[SIdx];
      bool ProdMatched =
          (Sel.ProdU >= 0 &&
           PairSet.count({static_cast<unsigned>(Sel.ProdU),
                          static_cast<unsigned>(Sel.ProdV)}));
      if (!ProdMatched)
        D.Y[SIdx] = 1;
    }
  }
  double ExitConst = 0.0;
  for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
    const auto &Sel = Inst.Selects[SIdx];
    if (Sel.IsExit) {
      ExitConst += Sel.Sigma;
      bool ProdMatched =
          (Sel.ProdU >= 0 &&
           PairSet.count({static_cast<unsigned>(Sel.ProdU),
                          static_cast<unsigned>(Sel.ProdV)}));
      if (!ProdMatched)
        D.Y[SIdx] = 1;
    }
  }

  // Exact minimal g_L / g_R (G1 + G2 fixed point)
  D.GL.assign(NL, 0);
  D.GR.assign(NR, 0);
  for (unsigned U = 0; U < NL; ++U)
    if (U < Inst.NonSpecL.size() && Inst.NonSpecL[U] && !MatchedL[U])
      D.GL[U] = 1;
  for (unsigned V = 0; V < NR; ++V)
    if (V < Inst.NonSpecR.size() && Inst.NonSpecR[V] && !MatchedR[V])
      D.GR[V] = 1;
  bool Changed = true;
  while (Changed) {
    Changed = false;
    for (const auto &E : Inst.EdgesL) {
      if (D.GL[E.first] && !MatchedL[E.second] && !D.GL[E.second]) {
        D.GL[E.second] = 1;
        Changed = true;
      }
    }
    for (const auto &E : Inst.EdgesR) {
      if (D.GR[E.first] && !MatchedR[E.second] && !D.GR[E.second]) {
        D.GR[E.second] = 1;
        Changed = true;
      }
    }
  }

  // Exact longest-path h_L / h_R (L1 + L2 + L3) over contracted DAG
  // Node guard flag: 0 for matched supernodes (g=0), gL[u] / gR[v] for unmatched
  auto nodeGuard = [&](unsigned N) -> uint8_t {
    if (N < M)
      return 0;
    if (N < M + NL)
      return D.GL[N - M];
    return D.GR[N - M - NL];
  };
  std::vector<unsigned> HNode(NumNodes, 0);
  std::vector<double> TNode(NumNodes, 0.0);
  for (unsigned N : TopoOrder) {
    uint8_t GN = nodeGuard(N);
    for (unsigned W : Adj[N]) {
      uint8_t GW = nodeGuard(W);
      unsigned Inc = (GN == 1 && GW == 0) ? 1u : 0u;
      if (HNode[N] + Inc > HNode[W])
        HNode[W] = HNode[N] + Inc;
      if (TNode[N] + 1.0 > TNode[W])
        TNode[W] = TNode[N] + 1.0;
    }
  }
  D.HL.assign(NL, 0);
  D.HR.assign(NR, 0);
  D.TL.assign(NL, 0.0);
  D.TR.assign(NR, 0.0);
  D.H = 0;
  for (unsigned U = 0; U < NL; ++U) {
    unsigned N = nodeL(U);
    D.HL[U] = HNode[N];
    D.TL[U] = TNode[N];
    if (D.GL[U])
      D.H = std::max(D.H, D.HL[U] + 1);
  }
  for (unsigned V = 0; V < NR; ++V) {
    unsigned N = nodeR(V);
    D.HR[V] = HNode[N];
    D.TR[V] = TNode[N];
    if (D.GR[V])
      D.H = std::max(D.H, D.HR[V] + 1);
  }

  D.SegKinds = computeSegKinds(NL, NR, D.GL, D.GR, D.HL, D.HR, D.H);
  D.Num1Way = D.Num2Way = 0;
  for (const auto &SK : D.SegKinds) {
    if (SK == "2way")
      D.Num2Way++;
    else if (SK == "1way-L" || SK == "1way-R")
      D.Num1Way++;
  }

  double MatchBen = 0.0;
  for (unsigned CIdx : Chosen)
    MatchBen += Inst.Cands[CIdx].B;
  double SelCost = 0.0;
  for (unsigned SIdx = 0; SIdx < NumS; ++SIdx)
    if (D.Y[SIdx])
      SelCost += Inst.Selects[SIdx].Sigma;

  D.ObjStage1 = MatchBen - SelCost + ExitConst;
  D.SplitCost2Way = guardSplitCost(Inst, Cfg, D.GL, D.GR, D.HL, D.HR,
                                   D.SegKinds, D.Num1Way, D.Num2Way);
  // Canonical unified objective (without ExitConst, subtracting UnmodeledExitSel)
  // via DARMCostModel::evaluate(), plus shifted ObjFull2Way for internal A1/A2
  // primal-dual arithmetic (which differs only by constant ExitConst + UnmodeledExitSel).
  llvm::DARMCostTerms CanonicalTerms;
  CanonicalTerms.MergedBenefit = MatchBen;
  CanonicalTerms.SpecCost = Inst.BaseSpecCost;
  CanonicalTerms.SelectCost = SelCost + Inst.UnmodeledExitSel;
  CanonicalTerms.GuardSegmentCost = D.SplitCost2Way;
  CanonicalTerms.EliminatedBranchCredit = Kappa0;
  const double CanonicalObj = llvm::getDARMCostModel().evaluate(CanonicalTerms);
  D.ObjFull2Way = CanonicalObj + ExitConst + Inst.UnmodeledExitSel + Inst.BaseSpecCost;
  D.ChosenCands = Chosen;
  D.FeasibleHmax = (D.H <= Cfg.MaxBranchSplits);
  D.Valid = true;
  return D;
}

static bool verifyLayerAssignment(const Stage1Instance &Inst,
                                  const std::vector<unsigned> &Chosen,
                                  const std::vector<uint8_t> &GL,
                                  const std::vector<uint8_t> &GR,
                                  const std::vector<unsigned> &HL,
                                  const std::vector<unsigned> &HR,
                                  unsigned HVal, unsigned HMax) {
  if (HVal > HMax)
    return false;
  for (unsigned CIdx : Chosen) {
    unsigned U = Inst.Cands[CIdx].U, V = Inst.Cands[CIdx].V;
    if (GL[U] || GR[V] || HL[U] != HR[V])
      return false;
  }
  for (const auto &E : Inst.EdgesL) {
    unsigned A = E.first, B = E.second;
    if (HL[B] < HL[A])
      return false;
    if (GL[A] && !GL[B] && HL[B] < HL[A] + 1)
      return false;
  }
  for (const auto &E : Inst.EdgesR) {
    unsigned A = E.first, B = E.second;
    if (HR[B] < HR[A])
      return false;
    if (GR[A] && !GR[B] && HR[B] < HR[A] + 1)
      return false;
  }
  for (unsigned U = 0; U < Inst.NL; ++U)
    if (GL[U] && HL[U] + 1 > HVal)
      return false;
  for (unsigned V = 0; V < Inst.NR; ++V)
    if (GR[V] && HR[V] + 1 > HVal)
      return false;
  return true;
}

struct AccelBounds {
  std::vector<uint8_t> FixedGL;
  std::vector<uint8_t> FixedGR;
  bool ForcedL = false;
  bool ForcedR = false;
  double CMin2Way = 0.0;
};

static AccelBounds
computeExactAccelBounds(const Stage1Instance &Inst,
                        const std::vector<std::vector<unsigned>> &UToCands,
                        const std::vector<std::vector<unsigned>> &VToCands,
                        double Kappa1, double Kappa2) {
  AccelBounds B;
  B.FixedGL.assign(Inst.NL, 0);
  B.FixedGR.assign(Inst.NR, 0);
  for (unsigned U = 0; U < Inst.NL; ++U) {
    if (U < Inst.NonSpecL.size() && Inst.NonSpecL[U] && UToCands[U].empty()) {
      B.FixedGL[U] = 1;
      B.ForcedL = true;
    }
  }
  for (unsigned V = 0; V < Inst.NR; ++V) {
    if (V < Inst.NonSpecR.size() && Inst.NonSpecR[V] && VToCands[V].empty()) {
      B.FixedGR[V] = 1;
      B.ForcedR = true;
    }
  }
  bool Changed = true;
  while (Changed) {
    Changed = false;
    for (const auto &E : Inst.EdgesL) {
      if (B.FixedGL[E.first] && UToCands[E.second].empty() &&
          !B.FixedGL[E.second]) {
        B.FixedGL[E.second] = 1;
        Changed = true;
      }
    }
    for (const auto &E : Inst.EdgesR) {
      if (B.FixedGR[E.first] && VToCands[E.second].empty() &&
          !B.FixedGR[E.second]) {
        B.FixedGR[E.second] = 1;
        Changed = true;
      }
    }
  }
  if (!B.ForcedL && !B.ForcedR)
    B.CMin2Way = 0.0;
  else if (B.ForcedL && B.ForcedR)
    B.CMin2Way = std::min(Kappa2, 2.0 * Kappa1);
  else
    B.CMin2Way = Kappa1;
  return B;
}

static FullILPResult makeResultFromDerived(const Stage1Instance &Inst,
                                           const DerivedSolution &D,
                                           const std::string &Status,
                                           bool Certified, bool FallbackLag,
                                           const std::string &LimitHit,
                                           double DualBound, int64_t MipNodes,
                                           int64_t LpIters,
                                           Clock::time_point T0) {
  FullILPResult R;
  R.Valid = D.Valid;
  R.Certified = Certified;
  R.FallbackLag = FallbackLag;
  R.Status = Status;
  R.LimitHit = LimitHit;
  // Report exact canonical DARMCostModel::evaluate() objective (including
  // external exit-PHI selects Inst.UnmodeledExitSel, without ExitConst offset)
  // so Stage-1 ObjFull matches Stage-2 NetGain directly to PosPen precision.
  double ExitConst = 0.0;
  for (const auto &S : Inst.Selects)
    if (S.IsExit)
      ExitConst += S.Sigma;
  const double CanonicalShift =
      ExitConst + Inst.UnmodeledExitSel + Inst.BaseSpecCost;
  const double Scale = Inst.NMergedScale;
  R.ObjFull = Scale * (D.ObjFull2Way - CanonicalShift);
  R.DualBound = Scale * (std::max(DualBound, D.ObjFull2Way) - CanonicalShift);
  const double GapDenom = std::max(1.0, std::abs(R.DualBound));
  R.GapPct = (R.DualBound > R.ObjFull)
                 ? 100.0 * (R.DualBound - R.ObjFull) / GapDenom
                 : 0.0;
  if (Certified)
    R.GapPct = 0.0;
  R.MipNodes = MipNodes;
  R.LpIters = LpIters;
  R.SolveMs = elapsedMs(T0);
  R.ChosenCands = D.ChosenCands;
  R.Pairs.reserve(D.ChosenCands.size());
  R.PairSwap.reserve(D.ChosenCands.size());
  for (unsigned CIdx : D.ChosenCands) {
    R.Pairs.push_back({Inst.Cands[CIdx].U, Inst.Cands[CIdx].V});
    R.PairSwap.push_back(Inst.Cands[CIdx].O == 1 ? 1 : 0);
  }
  R.GL = D.GL;
  R.GR = D.GR;
  R.HL = D.HL;
  R.HR = D.HR;
  R.PlanH = D.H;
  R.Num1Way = D.Num1Way;
  R.Num2Way = D.Num2Way;
  R.SegKinds = D.SegKinds;
  return R;
}

#ifdef DARM_HAVE_HIGHS

static void configureDeterministicHiGHS(Highs &H, int64_t MaxNodes) {
  H.setOptionValue("output_flag", false);
  H.setOptionValue("threads", 1);
  H.setOptionValue("random_seed", 0);
  H.setOptionValue("mip_rel_gap", 1e-6);
  H.setOptionValue("mip_abs_gap", 1e-6);
  if (MaxNodes > 0)
    H.setOptionValue("mip_max_nodes", static_cast<HighsInt>(MaxNodes));
  H.changeObjectiveSense(ObjSense::kMaximize);
}

/// Run HiGHS under purely deterministic budgets:
///   - LP  (!IsMIP): bounded by `simplex_iteration_limit`.
///   - MIP (IsMIP):  bounded by `mip_max_nodes` (configured by caller).
/// HiGHS' default unlimited time budget leaves the deterministic iteration
/// and node budgets as the only stopping criteria. Any unexpected time-limit
/// status is fatal rather than returning a timing-dependent solution.
static HighsModelStatus runHiGHSWithDeterministicBudget(
    Highs &H, int64_t MaxLpIters, bool IsMIP, double SafetyTimeoutSec,
    int64_t &ConsumedIters, bool &HitIterLimit) {
  HitIterLimit = false;
  ConsumedIters = 0;
  (void)SafetyTimeoutSec;
  if (MaxLpIters > 0) {
    H.setOptionValue(
        "simplex_iteration_limit",
        static_cast<HighsInt>(std::min<int64_t>(MaxLpIters, 2000000000LL)));
    if (IsMIP) {
      bool Triggered = false;
      int64_t CumSimplex = 0;
      int64_t PrevSimplex = 0;
      HighsCallbackFunctionType CB =
          [MaxLpIters, &Triggered, &CumSimplex, &PrevSimplex](
              int CbType, const std::string &,
              const auto *DataOut, auto *DataIn,
              void *) {
            if (!DataOut || !DataIn)
              return;
            if (CbType == kCallbackMipInterrupt) {
              if (DataOut->mip_total_lp_iterations >= MaxLpIters ||
                  CumSimplex >= MaxLpIters) {
                Triggered = true;
                DataIn->user_interrupt = true;
              }
            } else if (CbType == kCallbackSimplexInterrupt) {
              int64_t Cur =
                  std::max<int64_t>(0, DataOut->simplex_iteration_count);
              if (Cur >= PrevSimplex)
                CumSimplex += (Cur - PrevSimplex);
              else
                CumSimplex += Cur;
              PrevSimplex = Cur;
              if (CumSimplex >= MaxLpIters) {
                Triggered = true;
                DataIn->user_interrupt = true;
              }
            }
          };
      H.setCallback(CB, nullptr);
      H.startCallback(kCallbackSimplexInterrupt);
      H.startCallback(kCallbackMipInterrupt);
      H.run();
      H.stopCallback(kCallbackSimplexInterrupt);
      H.stopCallback(kCallbackMipInterrupt);
      HitIterLimit =
          Triggered || (H.getModelStatus() == HighsModelStatus::kInterrupt);
    } else {
      H.run();
      if (H.getModelStatus() == HighsModelStatus::kIterationLimit)
        HitIterLimit = true;
    }
  } else {
    H.run();
  }
  HighsModelStatus St = H.getModelStatus();
  if (St == HighsModelStatus::kTimeLimit) {
    llvm::report_fatal_error(
        "FullILPSolver: unexpected HiGHS time-limit termination");
  }
  const HighsInfo &Info = H.getInfo();
  ConsumedIters = std::max<int64_t>(0, Info.simplex_iteration_count);
  return St;
}

static void addCliqueAggregatedSelectRows(
    Highs &H, const Stage1Instance &Inst,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
        &PairToCands) {
  const unsigned NumC = Inst.Cands.size();
  const unsigned NumS = Inst.Selects.size();
  std::map<std::pair<unsigned, unsigned>, std::vector<HighsInt>> USGroups,
      VSGroups;
  for (unsigned M = 0; M < NumC; ++M) {
    for (unsigned S : Inst.Cands[M].Reqs) {
      USGroups[{Inst.Cands[M].U, S}].push_back(static_cast<HighsInt>(M));
      VSGroups[{Inst.Cands[M].V, S}].push_back(static_cast<HighsInt>(M));
    }
  }
  std::set<std::pair<unsigned, std::vector<HighsInt>>> SeenC3;
  auto emitGroups = [&](const auto &GMap) {
    for (const auto &KV : GMap) {
      unsigned SIdx = KV.first.second;
      const auto &MList = KV.second;
      if (!SeenC3.insert({SIdx, MList}).second)
        continue;
      const auto &Sel = Inst.Selects[SIdx];
      std::vector<HighsInt> Cols = MList;
      std::vector<double> Vals(MList.size(), 1.0);
      if (Sel.ProdU >= 0) {
        auto It = PairToCands.find({static_cast<unsigned>(Sel.ProdU),
                                    static_cast<unsigned>(Sel.ProdV)});
        if (It != PairToCands.end()) {
          for (unsigned PIdx : It->second) {
            Cols.push_back(static_cast<HighsInt>(PIdx));
            Vals.push_back(-1.0);
          }
        }
      }
      Cols.push_back(static_cast<HighsInt>(NumC + SIdx));
      Vals.push_back(-1.0);
      H.addRow(-kHighsInf, 0.0, static_cast<HighsInt>(Cols.size()), Cols.data(),
               Vals.data());
    }
  };
  emitGroups(USGroups);
  emitGroups(VSGroups);

  // (Exit)
  for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
    const auto &Sel = Inst.Selects[SIdx];
    if (!Sel.IsExit)
      continue;
    std::vector<HighsInt> Cols;
    if (Sel.ProdU >= 0) {
      auto It = PairToCands.find({static_cast<unsigned>(Sel.ProdU),
                                  static_cast<unsigned>(Sel.ProdV)});
      if (It != PairToCands.end())
        for (unsigned PIdx : It->second)
          Cols.push_back(static_cast<HighsInt>(PIdx));
    }
    Cols.push_back(static_cast<HighsInt>(NumC + SIdx));
    std::vector<double> Vals(Cols.size(), 1.0);
    H.addRow(1.0, kHighsInf, static_cast<HighsInt>(Cols.size()), Cols.data(),
             Vals.data());
  }
}

static void addTopoVarsAndRows(
    Highs &H, const Stage1Instance &Inst, unsigned BaseVarCount,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
        &PairToCands) {
  const unsigned NL = Inst.NL, NR = Inst.NR;
  const double MBig = static_cast<double>(NL + NR);
  std::vector<double> Lo(NL + NR, 0.0), Hi(NL + NR, MBig);
  H.addVars(static_cast<HighsInt>(NL + NR), Lo.data(), Hi.data());
  HighsInt TLBase = static_cast<HighsInt>(BaseVarCount);
  HighsInt TRBase = static_cast<HighsInt>(BaseVarCount + NL);
  for (const auto &E : Inst.EdgesL) {
    HighsInt Cols[2] = {TLBase + static_cast<HighsInt>(E.first),
                        TLBase + static_cast<HighsInt>(E.second)};
    double Vals[2] = {1.0, -1.0};
    H.addRow(-kHighsInf, -1.0, 2, Cols, Vals);
  }
  for (const auto &E : Inst.EdgesR) {
    HighsInt Cols[2] = {TRBase + static_cast<HighsInt>(E.first),
                        TRBase + static_cast<HighsInt>(E.second)};
    double Vals[2] = {1.0, -1.0};
    H.addRow(-kHighsInf, -1.0, 2, Cols, Vals);
  }
  for (const auto &KV : PairToCands) {
    unsigned U = KV.first.first, V = KV.first.second;
    const auto &PIdxs = KV.second;
    std::vector<HighsInt> C1 = {TLBase + static_cast<HighsInt>(U),
                                TRBase + static_cast<HighsInt>(V)};
    std::vector<double> V1 = {1.0, -1.0};
    std::vector<HighsInt> C2 = {TRBase + static_cast<HighsInt>(V),
                                TLBase + static_cast<HighsInt>(U)};
    std::vector<double> V2 = {1.0, -1.0};
    for (unsigned PIdx : PIdxs) {
      C1.push_back(static_cast<HighsInt>(PIdx));
      V1.push_back(MBig);
      C2.push_back(static_cast<HighsInt>(PIdx));
      V2.push_back(MBig);
    }
    H.addRow(-kHighsInf, MBig, static_cast<HighsInt>(C1.size()), C1.data(),
             V1.data());
    H.addRow(-kHighsInf, MBig, static_cast<HighsInt>(C2.size()), C2.data(),
             V2.data());
  }
}

struct Stage1OldRes {
  bool Optimal = false;
  bool Infeasible = false;
  bool UsedTopo = false;
  std::string LimitHit = "none";
  int64_t MipNodes = 0;
  int64_t LpIters = 0;
  double DualBound = 0.0;
  DerivedSolution Sol;
};

/// Solve Stage-1 Old ILP (x, y only; optionally ForceBranchless where every
/// NonSpec instruction must be matched).
static Stage1OldRes solveStage1OldILP(
    const Stage1Instance &Inst,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::vector<std::vector<unsigned>> &VToCands,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
        &PairToCands,
    const DerivedSolution *WarmStart, const FullILPConfig &Cfg,
    bool ForceBranchless, int64_t MaxLpIters, Clock::time_point T0) {
  Stage1OldRes Out;
  const unsigned NL = Inst.NL, NR = Inst.NR;
  const unsigned NumC = Inst.Cands.size(), NumS = Inst.Selects.size();
  const unsigned TotalVars = NumC + NumS;

  double ExitConst = 0.0;
  for (const auto &S : Inst.Selects)
    if (S.IsExit)
      ExitConst += S.Sigma;

  auto buildModel = [&](bool WithTopo,
                        int64_t RemNodes) -> std::unique_ptr<Highs> {
    auto HP = std::make_unique<Highs>();
    Highs &H = *HP;
    configureDeterministicHiGHS(H, RemNodes);
    std::vector<double> Lo(TotalVars, 0.0), Hi(TotalVars, 1.0);
    H.addVars(static_cast<HighsInt>(TotalVars), Lo.data(), Hi.data());
    for (unsigned M = 0; M < NumC; ++M) {
      if (Inst.Cands[M].B != 0.0)
        H.changeColCost(static_cast<HighsInt>(M), Inst.Cands[M].B);
      H.changeColIntegrality(static_cast<HighsInt>(M), HighsVarType::kInteger);
    }
    // y_s is exact in [0,1] when continuous on compact models (NumC+NumS<=2000);
    // on huge sparse models keep y_s integer so HiGHS presolve/clique probing
    // stays fast.
    const bool RelaxY = (NumC + NumS <= 2000);
    for (unsigned S = 0; S < NumS; ++S) {
      if (Inst.Selects[S].Sigma != 0.0)
        H.changeColCost(static_cast<HighsInt>(NumC + S),
                        -Inst.Selects[S].Sigma);
      if (!RelaxY)
        H.changeColIntegrality(static_cast<HighsInt>(NumC + S),
                               HighsVarType::kInteger);
    }

    // (C1) One-to-one (and equality == 1 on NonSpec if ForceBranchless)
    for (unsigned U = 0; U < NL; ++U) {
      bool NonSpec = (U < Inst.NonSpecL.size() && Inst.NonSpecL[U] != 0);
      if (ForceBranchless && NonSpec) {
        std::vector<HighsInt> Cols(UToCands[U].begin(), UToCands[U].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(1.0, 1.0, static_cast<HighsInt>(Cols.size()), Cols.data(),
                 Vals.data());
      } else if (UToCands[U].size() > 1) {
        std::vector<HighsInt> Cols(UToCands[U].begin(), UToCands[U].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(-kHighsInf, 1.0, static_cast<HighsInt>(Cols.size()),
                 Cols.data(), Vals.data());
      }
    }
    for (unsigned V = 0; V < NR; ++V) {
      bool NonSpec = (V < Inst.NonSpecR.size() && Inst.NonSpecR[V] != 0);
      if (ForceBranchless && NonSpec) {
        std::vector<HighsInt> Cols(VToCands[V].begin(), VToCands[V].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(1.0, 1.0, static_cast<HighsInt>(Cols.size()), Cols.data(),
                 Vals.data());
      } else if (VToCands[V].size() > 1) {
        std::vector<HighsInt> Cols(VToCands[V].begin(), VToCands[V].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(-kHighsInf, 1.0, static_cast<HighsInt>(Cols.size()),
                 Cols.data(), Vals.data());
      }
    }

    addCliqueAggregatedSelectRows(H, Inst, PairToCands);
    if (WithTopo)
      addTopoVarsAndRows(H, Inst, TotalVars, PairToCands);

    if (WarmStart && WarmStart->Valid &&
        (!ForceBranchless || WarmStart->H == 0)) {
      HighsSolution SolObj;
      SolObj.col_value.assign(TotalVars + (WithTopo ? (NL + NR) : 0), 0.0);
      for (unsigned CIdx : WarmStart->ChosenCands)
        SolObj.col_value[CIdx] = 1.0;
      for (unsigned S = 0; S < NumS; ++S)
        SolObj.col_value[NumC + S] = static_cast<double>(WarmStart->Y[S]);
      if (WithTopo) {
        for (unsigned U = 0; U < NL; ++U)
          SolObj.col_value[TotalVars + U] = WarmStart->TL[U];
        for (unsigned V = 0; V < NR; ++V)
          SolObj.col_value[TotalVars + NL + V] = WarmStart->TR[V];
      }
      H.setSolution(SolObj);
    }
    return HP;
  };

  int64_t RemNodes = Cfg.MaxMipNodes;
  int64_t RemIters = MaxLpIters;
  auto HP = buildModel(/*WithTopo=*/false, RemNodes);
  bool UsedTopo = false;
  unsigned Cuts = 0;
  std::vector<unsigned> Chosen;

  for (unsigned Iter = 0; Iter < 32; ++Iter) {
    Highs &H = *HP;
    if (MaxLpIters > 0 && RemIters <= 0 && Iter > 0) {
      Out.LimitHit = "lp_iters";
      break;
    }
    if (Cfg.MaxMipNodes > 0 && RemNodes <= 0 && Iter > 0) {
      Out.LimitHit = "node_limit";
      break;
    }
    if (Cfg.MaxMipNodes > 0)
      H.setOptionValue("mip_max_nodes",
                       static_cast<HighsInt>(std::max<int64_t>(1, RemNodes)));
    int64_t CallIters = 0;
    bool HitIter = false;
    HighsModelStatus St = runHiGHSWithDeterministicBudget(
        H, MaxLpIters > 0 ? std::max<int64_t>(1, RemIters) : 0, /*IsMIP=*/true,
        Cfg.SafetyTimeoutSec, CallIters, HitIter);
    const HighsInfo &Info = H.getInfo();
    int64_t Nodes = std::max<int64_t>(0, Info.mip_node_count);
    Out.MipNodes += Nodes;
    Out.LpIters += CallIters;
    if (Cfg.MaxMipNodes > 0)
      RemNodes = std::max<int64_t>(0, RemNodes - Nodes);
    if (MaxLpIters > 0)
      RemIters = std::max<int64_t>(0, RemIters - CallIters);

    if (St == HighsModelStatus::kInfeasible) {
      Out.Infeasible = true;
      Out.UsedTopo = UsedTopo;
      return Out;
    }
    if (Info.mip_dual_bound < 1e20)
      Out.DualBound = Info.mip_dual_bound + ExitConst;
    else
      Out.DualBound = H.getObjectiveValue() + ExitConst;

    const auto &ColVal = H.getSolution().col_value;
    if (ColVal.size() < TotalVars) {
      if (HitIter)
        Out.LimitHit = "lp_iters";
      else if (St != HighsModelStatus::kOptimal)
        Out.LimitHit = "node_limit";
      break;
    }

    Chosen.clear();
    std::vector<std::pair<unsigned, unsigned>> Pairs;
    for (unsigned M = 0; M < NumC; ++M) {
      if (ColVal[M] > 0.5) {
        Chosen.push_back(M);
        Pairs.push_back({Inst.Cands[M].U, Inst.Cands[M].V});
      }
    }

    auto Cyc = findMinimalCyclePairs(NL, NR, Inst.EdgesL, Inst.EdgesR, Pairs);
    if (Cyc.empty()) {
      if (St == HighsModelStatus::kOptimal)
        Out.Optimal = true;
      else if (HitIter)
        Out.LimitHit = "lp_iters";
      else
        Out.LimitHit = "node_limit";
      break;
    }
    if (HitIter) {
      Out.LimitHit = "lp_iters";
      break;
    }
    if (St != HighsModelStatus::kOptimal) {
      Out.LimitHit = "node_limit";
      break;
    }

    Cuts++;
    if (Cuts >= 3 && !UsedTopo && (NL + NR) <= 120) {
      HP = buildModel(/*WithTopo=*/true,
                      Cfg.MaxMipNodes > 0 ? std::max<int64_t>(1, RemNodes) : 0);
      UsedTopo = true;
      continue;
    }
    std::vector<HighsInt> CutCols;
    for (const auto &PK : Cyc) {
      auto It = PairToCands.find(PK);
      if (It != PairToCands.end())
        for (unsigned PIdx : It->second)
          CutCols.push_back(static_cast<HighsInt>(PIdx));
    }
    std::vector<double> CutVals(CutCols.size(), 1.0);
    H.addRow(-kHighsInf, static_cast<double>(Cyc.size() - 1),
             static_cast<HighsInt>(CutCols.size()), CutCols.data(),
             CutVals.data());
  }

  // Deterministic cycle repair if limit hit mid-cycle
  if (!Chosen.empty()) {
    while (true) {
      std::vector<std::pair<unsigned, unsigned>> Pairs;
      Pairs.reserve(Chosen.size());
      for (unsigned CIdx : Chosen)
        Pairs.push_back({Inst.Cands[CIdx].U, Inst.Cands[CIdx].V});
      auto Cyc = findMinimalCyclePairs(NL, NR, Inst.EdgesL, Inst.EdgesR, Pairs);
      if (Cyc.empty())
        break;
      Out.Optimal = false;
      std::pair<unsigned, unsigned> Drop = Cyc[0];
      double BestDropB = 1e30;
      for (const auto &PK : Cyc) {
        double MaxB = -1e30;
        auto It = PairToCands.find(PK);
        if (It != PairToCands.end())
          for (unsigned PIdx : It->second)
            MaxB = std::max(MaxB, Inst.Cands[PIdx].B);
        if (MaxB < BestDropB) {
          BestDropB = MaxB;
          Drop = PK;
        }
      }
      Chosen.erase(std::remove_if(Chosen.begin(), Chosen.end(),
                                  [&](unsigned CIdx) {
                                    return Inst.Cands[CIdx].U == Drop.first &&
                                           Inst.Cands[CIdx].V == Drop.second;
                                  }),
                   Chosen.end());
    }
    Out.Sol = deriveFullSolution(Inst, Chosen, Cfg);
  }
  Out.UsedTopo = UsedTopo;
  return Out;
}

#endif // DARM_HAVE_HIGHS

} // namespace

FullILPResult solveFullILP2Way(const Stage1Instance &Inst,
                               unsigned CompatPairCount,
                               const FullILPConfig &Cfg) {
  const auto T0 = Clock::now();
  const unsigned NumC = Inst.Cands.size();
  const double Kappa2 = Cfg.CostSplit2Way;
  const double Kappa0 = (Cfg.OuterBranchCredit >= 0.0)
                            ? Cfg.OuterBranchCredit
                            : (Cfg.IsCanonicalDiamond ? Kappa2 : 0.0);

  // Step 0: Run built-in LagFlow for warm start + fast exact A2 closure + fallback
  Stage1LagConfig LagCfg;
  LagCfg.MaxIters = Cfg.LagMaxIters;
  LagCfg.AuditCert = Cfg.AuditLagCert;
  Stage1LagResult LagRes = solveStage1Lagrangian(Inst, LagCfg);
  DerivedSolution LagDer = deriveFullSolution(Inst, LagRes.ChosenCands, Cfg);

  if (NumC == 0 || !LagDer.Valid) {
    DerivedSolution EmptyDer = deriveFullSolution(Inst, {}, Cfg);
    return makeResultFromDerived(Inst, EmptyDer, "EMPTY", /*Certified=*/true,
                                 /*FallbackLag=*/false, "none",
                                 EmptyDer.ObjFull2Way, 0, 0, T0);
  }

#ifndef DARM_HAVE_HIGHS
  (void)CompatPairCount;
  return makeResultFromDerived(Inst, LagDer, "FallbackLag(no_highs)",
                               /*Certified=*/false, /*FallbackLag=*/true,
                               "no_highs", LagRes.DualUB + Kappa0, 0, 0, T0);
#else
  const unsigned NL = Inst.NL, NR = Inst.NR;
  const unsigned NumS = Inst.Selects.size();
  const double Kappa1 = Cfg.CostSplit1Way;

  if (CompatPairCount > Cfg.MaxCompatPairs || NumC > Cfg.MaxCompatPairs) {
    return makeResultFromDerived(Inst, LagDer, "FallbackLag(max_cands)",
                                 /*Certified=*/false, /*FallbackLag=*/true,
                                 "max_cands", LagRes.DualUB + Kappa0, 0, 0, T0);
  }

  std::vector<std::vector<unsigned>> UToCands(NL), VToCands(NR);
  std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>> PairToCands;
  for (unsigned M = 0; M < NumC; ++M) {
    unsigned U = Inst.Cands[M].U, V = Inst.Cands[M].V;
    UToCands[U].push_back(M);
    VToCands[V].push_back(M);
    PairToCands[{U, V}].push_back(M);
  }

  AccelBounds Accel =
      computeExactAccelBounds(Inst, UToCands, VToCands, Kappa1, Kappa2);

  // Exact A2 fast closure: if LagFlow already proved Stage-1 optimality AND
  // its derived 2-way split cost hits the strict lower bound CMin2Way, then
  // LagFlow is mathematically proven globally optimal for the full 2-way ILP!
  if (LagRes.Certified && LagDer.FeasibleHmax &&
      LagDer.SplitCost2Way <= Accel.CMin2Way + 1e-9) {
    return makeResultFromDerived(Inst, LagDer, "Optimal(lag+bound)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", LagDer.ObjFull2Way, 0, 0, T0);
  }

  unsigned TotalNonSpec = 0;
  for (unsigned U = 0; U < NL; ++U)
    if (U < Inst.NonSpecL.size() && Inst.NonSpecL[U])
      TotalNonSpec++;
  for (unsigned V = 0; V < NR; ++V)
    if (V < Inst.NonSpecR.size() && Inst.NonSpecR[V])
      TotalNonSpec++;
  const unsigned KEffFull = std::min(Cfg.MaxBranchSplits, TotalNonSpec);

  // Step 1: Solve Stage-1 Old ILP (exact for K_eff_full == 0, and gives A1/A2
  // cutoff + strong warm start when K_eff_full > 0).
  // Scale per-block LP simplex-iteration budget inversely with block size
  // (NL+NR) so simplex pivot work stays bounded and deterministic before the
  // wall-clock safety net on both small cyclic blocks and huge sparse blocks.
  const int64_t EffMaxLpIters = [&]() -> int64_t {
    if (Cfg.MaxLpIters <= 0)
      return 0;
    const int64_t Size = std::max<int64_t>(100, static_cast<int64_t>(NL + NR));
    int64_t Scaled = (Cfg.MaxLpIters * 100) / Size;
    return std::max<int64_t>(8000, std::min(Cfg.MaxLpIters, Scaled));
  }();
  int64_t TotalNodes = 0;
  int64_t TotalLpIters = 0;
  auto remLpIters = [&]() -> int64_t {
    if (EffMaxLpIters <= 0)
      return 0;
    return std::max<int64_t>(0, EffMaxLpIters - TotalLpIters);
  };

  Stage1OldRes OldR = solveStage1OldILP(
      Inst, UToCands, VToCands, PairToCands, &LagDer, Cfg,
      /*ForceBranchless=*/false, remLpIters(), T0);
  TotalNodes += OldR.MipNodes;
  TotalLpIters += OldR.LpIters;

  if (KEffFull == 0) {
    if (OldR.Sol.Valid &&
        (OldR.Optimal || OldR.Sol.ObjFull2Way > LagDer.ObjFull2Way + 1e-7)) {
      return makeResultFromDerived(
          Inst, OldR.Sol,
          OldR.Optimal ? "Optimal(bound)" : ("Limit(" + OldR.LimitHit + ")"),
          OldR.Optimal, /*FallbackLag=*/false, OldR.LimitHit,
          OldR.DualBound + Kappa0, TotalNodes, TotalLpIters, T0);
    }
    return makeResultFromDerived(
        Inst, LagDer, "FallbackLag(" + OldR.LimitHit + ")",
        /*Certified=*/false, /*FallbackLag=*/true, OldR.LimitHit,
        OldR.DualBound + Kappa0, TotalNodes, TotalLpIters, T0);
  }

  // A1 / Z1* soundness invariant: ONLY activate A1 split-cost truncation and
  // the Stage-1 objective-ceiling valid inequality when Step-1 is strictly
  // certified optimal (OldR.Optimal == true, acyclic, no cycle repair).
  // Use Z1Upper = max(OldEval->ObjStage1, OldR.DualBound) so HiGHS's
  // mip_rel_gap=1e-6 tolerance can never cut off a valid optimum.
  const DerivedSolution *OldEval =
      (OldR.Optimal && OldR.Sol.Valid && OldR.Sol.FeasibleHmax) ? &OldR.Sol
                                                                : nullptr;
  const DerivedSolution *A1Inc = OldEval;
  if (OldEval && LagDer.Valid && LagDer.FeasibleHmax &&
      LagDer.ObjFull2Way > OldEval->ObjFull2Way + 1e-9) {
    A1Inc = &LagDer;
  }

  const double Z1Upper =
      OldEval ? std::max(OldEval->ObjStage1, OldR.DualBound) : 0.0;

  // Exact A2 (2-way): if best incumbent already hits the theoretical ceiling
  // Z1Upper - CMin2Way + Kappa0, it is globally optimal!
  const double Delta = 1e-6;
  const double CCapRaw =
      OldEval ? ((Z1Upper + Kappa0) - A1Inc->ObjFull2Way - Delta) : 0.0;
  if (OldEval && CCapRaw < Accel.CMin2Way - 1e-9) {
    return makeResultFromDerived(Inst, *A1Inc, "Optimal(bound)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", std::max(A1Inc->ObjFull2Way, Z1Upper - Accel.CMin2Way + Kappa0),
                                 TotalNodes, TotalLpIters, T0);
  }

  // A1 (2-way): any strictly better solution must have
  //   SplitCost <= (Z1Upper + Kappa0) - Z(A1Inc) - delta, H <= floor(CCap / k1)
  const bool A1Active = (OldR.Optimal && OldEval != nullptr);
  assert((!A1Active || OldR.Optimal) &&
         "A1 truncation requires certified Step-1 optimum");
  const double CCap = A1Active ? std::max(0.0, CCapRaw) : 0.0;
  const unsigned KEff =
      A1Active
          ? std::min(KEffFull,
                     static_cast<unsigned>(std::floor(CCap / Kappa1)))
          : KEffFull;

  // Exact special case: A1 tightened K_eff == 0 (only H == 0 can beat A1Inc)
  if (A1Active && KEff == 0) {
    Stage1OldRes BLR = solveStage1OldILP(
        Inst, UToCands, VToCands, PairToCands,
        (LagDer.H == 0 ? &LagDer : nullptr), Cfg, /*ForceBranchless=*/true,
        Cfg.MaxLpIters > 0 ? std::max<int64_t>(1, remLpIters()) : 0, T0);
    TotalNodes += BLR.MipNodes;
    TotalLpIters += BLR.LpIters;
    if (!BLR.Infeasible && BLR.Optimal && BLR.Sol.Valid &&
        BLR.Sol.ObjFull2Way > A1Inc->ObjFull2Way + 1e-7) {
      return makeResultFromDerived(Inst, BLR.Sol, "Optimal", /*Certified=*/true,
                                   /*FallbackLag=*/false, "none",
                                   BLR.Sol.ObjFull2Way, TotalNodes,
                                   TotalLpIters, T0);
    }
    bool Cert = (BLR.Infeasible || BLR.Optimal);
    return makeResultFromDerived(
        Inst, *A1Inc,
        Cert ? "Optimal(cutoff)" : ("Limit(" + BLR.LimitHit + ")"), Cert,
        /*FallbackLag=*/false, Cert ? "none" : BLR.LimitHit,
        Cert ? A1Inc->ObjFull2Way : (BLR.DualBound + Kappa0), TotalNodes,
        TotalLpIters, T0);
  }

  // Step 2: Full 2-way guard-segment MILP with tightened K_eff >= 1
  double ExitConst = 0.0;
  for (const auto &S : Inst.Selects)
    if (S.IsExit)
      ExitConst += S.Sigma;
  const double ObjOffset = ExitConst + Kappa0;

  const unsigned GLBase = NumC + NumS;
  const unsigned GRBase = GLBase + NL;
  const unsigned HLBase = GRBase + NR;
  const unsigned HRBase = HLBase + NL;
  const unsigned HVar = HRBase + NR;
  const unsigned Vars1Way = HVar + 1;
  const unsigned LamLBase = Vars1Way;
  const unsigned LamRBase = LamLBase + NL * KEff;
  const unsigned ALBase = LamRBase + NR * KEff;
  const unsigned ARBase = ALBase + KEff;
  const unsigned BBase = ARBase + KEff;
  const unsigned SkipThreshold = llvm::DARMCostModel::GuardSkipThreshold;
  unsigned MaxScore = 0;
  for (unsigned Score : Inst.GuardScoresL)
    MaxScore += Score;
  for (unsigned Score : Inst.GuardScoresR)
    MaxScore += Score;
  const double Extra1 = Cfg.RetainedExtra1Way;
  const double ExtraBoth = Cfg.RetainedExtra2Way - Extra1;
  const bool UseGuardScores = MaxScore >= SkipThreshold &&
                              (Extra1 != 0.0 || ExtraBoth != 0.0);
  const unsigned RetainBase = BBase + KEff;
  const unsigned RetainBothBase = RetainBase + (UseGuardScores ? KEff : 0);
  const unsigned TotalVars = RetainBothBase + (UseGuardScores ? KEff : 0);

  // Best feasible warm start overall (BestWS) and subproblem-feasible (SubWS)
  const DerivedSolution *BestWS = nullptr;
  const DerivedSolution *SubWS = nullptr;
  DerivedSolution EmptyDer = deriveFullSolution(Inst, {}, Cfg);
  auto considerWS = [&](const DerivedSolution *Cand) {
    if (!Cand || !Cand->Valid || !Cand->FeasibleHmax)
      return;
    if (!BestWS || Cand->ObjFull2Way > BestWS->ObjFull2Way + 1e-9)
      BestWS = Cand;
    unsigned MaxH = 0;
    for (unsigned U = 0; U < NL; ++U)
      MaxH = std::max(MaxH, Cand->HL[U]);
    for (unsigned V = 0; V < NR; ++V)
      MaxH = std::max(MaxH, Cand->HR[V]);
    if (Cand->H <= KEff && MaxH <= KEff &&
        (!A1Active || Cand->SplitCost2Way <= CCap + 1e-9)) {
      if (!SubWS || Cand->ObjFull2Way > SubWS->ObjFull2Way + 1e-9)
        SubWS = Cand;
    }
  };
  considerWS(OldEval);
  considerWS(&LagDer);
  if (!BestWS)
    considerWS(&EmptyDer);

  auto build2WayModel = [&](bool IsMIP, bool WithTopo,
                            int64_t RemNodes) -> std::unique_ptr<Highs> {
    auto HP = std::make_unique<Highs>();
    Highs &H = *HP;
    configureDeterministicHiGHS(H, IsMIP ? RemNodes : 0);

    std::vector<double> Lo(TotalVars, 0.0), Hi(TotalVars, 1.0);
    for (unsigned U = 0; U < NL; ++U) {
      if (Accel.FixedGL[U])
        Lo[GLBase + U] = 1.0;
      Hi[HLBase + U] = static_cast<double>(KEff);
    }
    for (unsigned V = 0; V < NR; ++V) {
      if (Accel.FixedGR[V])
        Lo[GRBase + V] = 1.0;
      Hi[HRBase + V] = static_cast<double>(KEff);
    }
    Hi[HVar] = static_cast<double>(KEff);

    H.addVars(static_cast<HighsInt>(TotalVars), Lo.data(), Hi.data());
    for (unsigned M = 0; M < NumC; ++M)
      if (Inst.Cands[M].B != 0.0)
        H.changeColCost(static_cast<HighsInt>(M), Inst.Cands[M].B);
    for (unsigned S = 0; S < NumS; ++S)
      if (Inst.Selects[S].Sigma != 0.0)
        H.changeColCost(static_cast<HighsInt>(NumC + S),
                        -Inst.Selects[S].Sigma);
    for (unsigned K = 0; K < KEff; ++K) {
      H.changeColCost(static_cast<HighsInt>(ALBase + K), -Kappa1);
      H.changeColCost(static_cast<HighsInt>(ARBase + K), -Kappa1);
      H.changeColCost(static_cast<HighsInt>(BBase + K), 2.0 * Kappa1 - Kappa2);
      if (UseGuardScores) {
        H.changeColCost(static_cast<HighsInt>(RetainBase + K), -Extra1);
        H.changeColCost(static_cast<HighsInt>(RetainBothBase + K), -ExtraBoth);
      }
    }
    if (IsMIP) {
      // On compact models (NumC+NumS <= 2000), keep y_s continuous in [0,1]
      // (exact at every optimal vertex for binary x) to avoid branching on y_s
      // while keeping h/H integer for MIR/Gomory cuts. On huge sparse models,
      // keep y_s integer so HiGHS binary clique probing stays fast.
      const bool RelaxY = (NumC + NumS <= 2000);
      for (unsigned I = 0; I < TotalVars; ++I) {
        if (RelaxY && I >= NumC && I < NumC + NumS)
          continue;
        H.changeColIntegrality(static_cast<HighsInt>(I),
                               HighsVarType::kInteger);
      }
    }

    // (C1)
    for (unsigned U = 0; U < NL; ++U) {
      if (UToCands[U].size() > 1) {
        std::vector<HighsInt> Cols(UToCands[U].begin(), UToCands[U].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(-kHighsInf, 1.0, static_cast<HighsInt>(Cols.size()),
                 Cols.data(), Vals.data());
      }
    }
    for (unsigned V = 0; V < NR; ++V) {
      if (VToCands[V].size() > 1) {
        std::vector<HighsInt> Cols(VToCands[V].begin(), VToCands[V].end());
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(-kHighsInf, 1.0, static_cast<HighsInt>(Cols.size()),
                 Cols.data(), Vals.data());
      }
    }

    // (C3) & (Exit)
    addCliqueAggregatedSelectRows(H, Inst, PairToCands);

    // (G1) & (G3)
    for (unsigned U = 0; U < NL; ++U) {
      bool NonSpec = (U < Inst.NonSpecL.size() && Inst.NonSpecL[U] != 0);
      if (NonSpec || !UToCands[U].empty()) {
        std::vector<HighsInt> Cols = {static_cast<HighsInt>(GLBase + U)};
        for (unsigned CIdx : UToCands[U])
          Cols.push_back(static_cast<HighsInt>(CIdx));
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(NonSpec ? 1.0 : -kHighsInf, 1.0,
                 static_cast<HighsInt>(Cols.size()), Cols.data(), Vals.data());
      }
    }
    for (unsigned V = 0; V < NR; ++V) {
      bool NonSpec = (V < Inst.NonSpecR.size() && Inst.NonSpecR[V] != 0);
      if (NonSpec || !VToCands[V].empty()) {
        std::vector<HighsInt> Cols = {static_cast<HighsInt>(GRBase + V)};
        for (unsigned CIdx : VToCands[V])
          Cols.push_back(static_cast<HighsInt>(CIdx));
        std::vector<double> Vals(Cols.size(), 1.0);
        H.addRow(NonSpec ? 1.0 : -kHighsInf, 1.0,
                 static_cast<HighsInt>(Cols.size()), Cols.data(), Vals.data());
      }
    }

    // (G2), (L1), (L3)
    const double MH = static_cast<double>(KEff);
    for (const auto &E : Inst.EdgesL) {
      unsigned A = E.first, B = E.second;
      std::vector<HighsInt> G2Cols = {static_cast<HighsInt>(GLBase + B),
                                      static_cast<HighsInt>(GLBase + A)};
      std::vector<double> G2Vals = {1.0, -1.0};
      for (unsigned CIdx : UToCands[B]) {
        G2Cols.push_back(static_cast<HighsInt>(CIdx));
        G2Vals.push_back(1.0);
      }
      H.addRow(0.0, kHighsInf, static_cast<HighsInt>(G2Cols.size()),
               G2Cols.data(), G2Vals.data());
      HighsInt L1Cols[2] = {static_cast<HighsInt>(HLBase + B),
                            static_cast<HighsInt>(HLBase + A)};
      double L1Vals[2] = {1.0, -1.0};
      H.addRow(0.0, kHighsInf, 2, L1Cols, L1Vals);
      HighsInt L3Cols[4] = {
          static_cast<HighsInt>(HLBase + B), static_cast<HighsInt>(HLBase + A),
          static_cast<HighsInt>(GLBase + A), static_cast<HighsInt>(GLBase + B)};
      double L3Vals[4] = {1.0, -1.0, -MH, MH};
      H.addRow(1.0 - MH, kHighsInf, 4, L3Cols, L3Vals);
    }
    for (const auto &E : Inst.EdgesR) {
      unsigned A = E.first, B = E.second;
      std::vector<HighsInt> G2Cols = {static_cast<HighsInt>(GRBase + B),
                                      static_cast<HighsInt>(GRBase + A)};
      std::vector<double> G2Vals = {1.0, -1.0};
      for (unsigned CIdx : VToCands[B]) {
        G2Cols.push_back(static_cast<HighsInt>(CIdx));
        G2Vals.push_back(1.0);
      }
      H.addRow(0.0, kHighsInf, static_cast<HighsInt>(G2Cols.size()),
               G2Cols.data(), G2Vals.data());
      HighsInt L1Cols[2] = {static_cast<HighsInt>(HRBase + B),
                            static_cast<HighsInt>(HRBase + A)};
      double L1Vals[2] = {1.0, -1.0};
      H.addRow(0.0, kHighsInf, 2, L1Cols, L1Vals);
      HighsInt L3Cols[4] = {
          static_cast<HighsInt>(HRBase + B), static_cast<HighsInt>(HRBase + A),
          static_cast<HighsInt>(GRBase + A), static_cast<HighsInt>(GRBase + B)};
      double L3Vals[4] = {1.0, -1.0, -MH, MH};
      H.addRow(1.0 - MH, kHighsInf, 4, L3Cols, L3Vals);
    }

    // (L2) Matched pairs share identical layer index
    for (const auto &KV : PairToCands) {
      unsigned U = KV.first.first, V = KV.first.second;
      const auto &PIdxs = KV.second;
      std::vector<HighsInt> C1 = {static_cast<HighsInt>(HLBase + U),
                                  static_cast<HighsInt>(HRBase + V)};
      std::vector<double> V1 = {1.0, -1.0};
      std::vector<HighsInt> C2 = {static_cast<HighsInt>(HRBase + V),
                                  static_cast<HighsInt>(HLBase + U)};
      std::vector<double> V2 = {1.0, -1.0};
      for (unsigned PIdx : PIdxs) {
        C1.push_back(static_cast<HighsInt>(PIdx));
        V1.push_back(MH);
        C2.push_back(static_cast<HighsInt>(PIdx));
        V2.push_back(MH);
      }
      H.addRow(-kHighsInf, MH, static_cast<HighsInt>(C1.size()), C1.data(),
               V1.data());
      H.addRow(-kHighsInf, MH, static_cast<HighsInt>(C2.size()), C2.data(),
               V2.data());
    }

    // (L4)
    const double MH1 = static_cast<double>(KEff + 1);
    for (unsigned U = 0; U < NL; ++U) {
      HighsInt Cols[3] = {static_cast<HighsInt>(HVar),
                          static_cast<HighsInt>(HLBase + U),
                          static_cast<HighsInt>(GLBase + U)};
      double Vals[3] = {1.0, -1.0, -MH1};
      H.addRow(-MH, kHighsInf, 3, Cols, Vals);
    }
    for (unsigned V = 0; V < NR; ++V) {
      HighsInt Cols[3] = {static_cast<HighsInt>(HVar),
                          static_cast<HighsInt>(HRBase + V),
                          static_cast<HighsInt>(GRBase + V)};
      double Vals[3] = {1.0, -1.0, -MH1};
      H.addRow(-MH, kHighsInf, 3, Cols, Vals);
    }

    // 2-way layer indicators lambda_{w,k} <-> (g_w, h_w) and aL_k, aR_k
    auto addSideLayers = [&](unsigned Count, unsigned GBase, unsigned HBase,
                             unsigned LamBase, unsigned ABase) {
      for (unsigned W = 0; W < Count; ++W) {
        std::vector<HighsInt> SumCols;
        SumCols.reserve(KEff + 1);
        std::vector<double> SumVals(KEff + 1, 1.0);
        for (unsigned K = 0; K < KEff; ++K)
          SumCols.push_back(static_cast<HighsInt>(LamBase + W * KEff + K));
        SumCols.push_back(static_cast<HighsInt>(GBase + W));
        SumVals[KEff] = -1.0;
        H.addRow(0.0, 0.0, static_cast<HighsInt>(SumCols.size()),
                 SumCols.data(), SumVals.data());

        if (KEff > 1) {
          std::vector<HighsInt> LBCols = {static_cast<HighsInt>(HBase + W)};
          std::vector<double> LBVals = {1.0};
          for (unsigned K = 1; K < KEff; ++K) {
            LBCols.push_back(static_cast<HighsInt>(LamBase + W * KEff + K));
            LBVals.push_back(-static_cast<double>(K));
          }
          H.addRow(0.0, kHighsInf, static_cast<HighsInt>(LBCols.size()),
                   LBCols.data(), LBVals.data());
          LBCols.push_back(static_cast<HighsInt>(GBase + W));
          LBVals.push_back(MH);
          H.addRow(-kHighsInf, MH, static_cast<HighsInt>(LBCols.size()),
                   LBCols.data(), LBVals.data());
        } else {
          HighsInt Cols[2] = {static_cast<HighsInt>(HBase + W),
                              static_cast<HighsInt>(GBase + W)};
          double Vals[2] = {1.0, MH};
          H.addRow(-kHighsInf, MH, 2, Cols, Vals);
        }
        for (unsigned K = 0; K < KEff; ++K) {
          HighsInt Cols[2] = {static_cast<HighsInt>(ABase + K),
                              static_cast<HighsInt>(LamBase + W * KEff + K)};
          double Vals[2] = {1.0, -1.0};
          H.addRow(0.0, kHighsInf, 2, Cols, Vals);
        }
      }
    };
    addSideLayers(NL, GLBase, HLBase, LamLBase, ALBase);
    addSideLayers(NR, GRBase, HRBase, LamRBase, ARBase);

    // b_k <= aL_k, b_k <= aR_k + symmetry breaking (no empty gap layers)
    for (unsigned K = 0; K < KEff; ++K) {
      HighsInt C1[2] = {static_cast<HighsInt>(BBase + K),
                        static_cast<HighsInt>(ALBase + K)};
      HighsInt C2[2] = {static_cast<HighsInt>(BBase + K),
                        static_cast<HighsInt>(ARBase + K)};
      double V12[2] = {1.0, -1.0};
      H.addRow(-kHighsInf, 0.0, 2, C1, V12);
      H.addRow(-kHighsInf, 0.0, 2, C2, V12);
      if (K + 1 < KEff) {
        HighsInt S1[3] = {static_cast<HighsInt>(ALBase + K),
                          static_cast<HighsInt>(ARBase + K),
                          static_cast<HighsInt>(ALBase + K + 1)};
        HighsInt S2[3] = {static_cast<HighsInt>(ALBase + K),
                          static_cast<HighsInt>(ARBase + K),
                          static_cast<HighsInt>(ARBase + K + 1)};
        double SV[3] = {1.0, 1.0, -1.0};
        H.addRow(0.0, kHighsInf, 3, S1, SV);
        H.addRow(0.0, kHighsInf, 3, S2, SV);
      }
    }

    if (UseGuardScores) {
      for (unsigned K = 0; K < KEff; ++K) {
        const auto ActiveL = static_cast<HighsInt>(ALBase + K);
        const auto ActiveR = static_cast<HighsInt>(ARBase + K);
        const auto Both = static_cast<HighsInt>(BBase + K);
        const auto Retain = static_cast<HighsInt>(RetainBase + K);
        const auto RetainBoth = static_cast<HighsInt>(RetainBothBase + K);

        // With content costs, the objective alone need not force a and b
        // to describe the actual number of populated sides.
        auto requirePopulatedSide = [&](HighsInt Active, unsigned LamBase,
                                        unsigned Count) {
          std::vector<HighsInt> Cols{Active};
          std::vector<double> Vals(Count + 1, -1.0);
          Vals[0] = 1.0;
          for (unsigned I = 0; I < Count; ++I)
            Cols.push_back(static_cast<HighsInt>(LamBase + I * KEff + K));
          H.addRow(-kHighsInf, 0.0, static_cast<HighsInt>(Cols.size()),
                   Cols.data(), Vals.data());
        };
        requirePopulatedSide(ActiveL, LamLBase, NL);
        requirePopulatedSide(ActiveR, LamRBase, NR);
        const HighsInt BothCols[] = {ActiveL, ActiveR, Both};
        const double BothVals[] = {1.0, 1.0, -1.0};
        H.addRow(-kHighsInf, 1.0, 3, BothCols, BothVals);

        // Retain iff the sum of payload scores is at least the threshold.
        std::vector<HighsInt> Cols;
        std::vector<double> Vals;
        auto addScores = [&](const std::vector<unsigned> &Scores,
                             unsigned LamBase) {
          for (unsigned I = 0; I < Scores.size(); ++I) {
            if (!Scores[I])
              continue;
            Cols.push_back(static_cast<HighsInt>(LamBase + I * KEff + K));
            Vals.push_back(Scores[I]);
          }
        };
        addScores(Inst.GuardScoresL, LamLBase);
        addScores(Inst.GuardScoresR, LamRBase);
        Cols.push_back(Retain);
        Vals.push_back(-static_cast<double>(SkipThreshold));
        H.addRow(0.0, kHighsInf, static_cast<HighsInt>(Cols.size()),
                 Cols.data(), Vals.data());
        Vals.back() = -static_cast<double>(MaxScore - SkipThreshold + 1);
        H.addRow(-kHighsInf, SkipThreshold - 1,
                 static_cast<HighsInt>(Cols.size()), Cols.data(), Vals.data());

        // RetainBoth equals Retain AND Both.
        const HighsInt RetainCols[] = {RetainBoth, Retain};
        const HighsInt TwoWayCols[] = {RetainBoth, Both};
        const double UpperVals[] = {1.0, -1.0};
        H.addRow(-kHighsInf, 0.0, 2, RetainCols, UpperVals);
        H.addRow(-kHighsInf, 0.0, 2, TwoWayCols, UpperVals);
        const HighsInt LowerCols[] = {Retain, Both, RetainBoth};
        H.addRow(-kHighsInf, 1.0, 3, LowerCols, BothVals);
      }
    }

    // H == sum_k (aL_k + aR_k - b_k)
    std::vector<HighsInt> HCols = {static_cast<HighsInt>(HVar)};
    std::vector<double> HVals = {1.0};
    for (unsigned K = 0; K < KEff; ++K) {
      HCols.push_back(static_cast<HighsInt>(ALBase + K));
      HVals.push_back(-1.0);
      HCols.push_back(static_cast<HighsInt>(ARBase + K));
      HVals.push_back(-1.0);
      HCols.push_back(static_cast<HighsInt>(BBase + K));
      HVals.push_back(1.0);
    }
    H.addRow(0.0, 0.0, static_cast<HighsInt>(HCols.size()), HCols.data(),
             HVals.data());

    // A1 (2-way): exact split cost <= (Z1* + Kappa0) - Z(A1Inc) - delta
    // Plus exact Stage-1 valid inequality: sum b*x - sum sigma*y <= Z1* - ExitConst
    // (valid for every feasible 2-way integer solution since Step-1 proved Z1*).
    if (A1Active) {
      std::vector<HighsInt> SCCols;
      std::vector<double> SCVals;
      for (unsigned K = 0; K < KEff; ++K) {
        SCCols.push_back(static_cast<HighsInt>(ALBase + K));
        SCVals.push_back(Kappa1);
        SCCols.push_back(static_cast<HighsInt>(ARBase + K));
        SCVals.push_back(Kappa1);
        SCCols.push_back(static_cast<HighsInt>(BBase + K));
        SCVals.push_back(-(2.0 * Kappa1 - Kappa2));
        if (UseGuardScores) {
          SCCols.push_back(static_cast<HighsInt>(RetainBase + K));
          SCVals.push_back(Extra1);
          SCCols.push_back(static_cast<HighsInt>(RetainBothBase + K));
          SCVals.push_back(ExtraBoth);
        }
      }
      H.addRow(-kHighsInf, CCap, static_cast<HighsInt>(SCCols.size()),
               SCCols.data(), SCVals.data());

      // Only add the dense Z1* objective-ceiling row when Step-1 is strictly
      // certified optimal (OldR.Optimal) AND model is compact (NumC + NumS <= 2000)
      // to avoid destroying LU factorization sparsity on large sparse models.
      if (OldR.Optimal && NumC + NumS <= 2000) {
        std::vector<HighsInt> Z1Cols;
        std::vector<double> Z1Vals;
        Z1Cols.reserve(NumC + NumS);
        Z1Vals.reserve(NumC + NumS);
        for (unsigned M = 0; M < NumC; ++M) {
          if (std::abs(Inst.Cands[M].B) > 1e-12) {
            Z1Cols.push_back(static_cast<HighsInt>(M));
            Z1Vals.push_back(Inst.Cands[M].B);
          }
        }
        for (unsigned S = 0; S < NumS; ++S) {
          if (std::abs(Inst.Selects[S].Sigma) > 1e-12) {
            Z1Cols.push_back(static_cast<HighsInt>(NumC + S));
            Z1Vals.push_back(-Inst.Selects[S].Sigma);
          }
        }
        if (!Z1Cols.empty()) {
          H.addRow(-kHighsInf, (Z1Upper - ExitConst) + 1e-6,
                   static_cast<HighsInt>(Z1Cols.size()), Z1Cols.data(),
                   Z1Vals.data());
        }
      }
    }

    if (WithTopo)
      addTopoVarsAndRows(H, Inst, TotalVars, PairToCands);

    if (IsMIP && SubWS) {
      HighsSolution SolObj;
      SolObj.col_value.assign(TotalVars + (WithTopo ? (NL + NR) : 0), 0.0);
      for (unsigned CIdx : SubWS->ChosenCands)
        SolObj.col_value[CIdx] = 1.0;
      for (unsigned S = 0; S < NumS; ++S)
        SolObj.col_value[NumC + S] = static_cast<double>(SubWS->Y[S]);
      for (unsigned U = 0; U < NL; ++U) {
        SolObj.col_value[GLBase + U] = static_cast<double>(SubWS->GL[U]);
        SolObj.col_value[HLBase + U] = static_cast<double>(SubWS->HL[U]);
        if (SubWS->GL[U] && SubWS->HL[U] < KEff)
          SolObj.col_value[LamLBase + U * KEff + SubWS->HL[U]] = 1.0;
      }
      for (unsigned V = 0; V < NR; ++V) {
        SolObj.col_value[GRBase + V] = static_cast<double>(SubWS->GR[V]);
        SolObj.col_value[HRBase + V] = static_cast<double>(SubWS->HR[V]);
        if (SubWS->GR[V] && SubWS->HR[V] < KEff)
          SolObj.col_value[LamRBase + V * KEff + SubWS->HR[V]] = 1.0;
      }
      SolObj.col_value[HVar] = static_cast<double>(SubWS->H);
      auto Scores = UseGuardScores
                        ? computeGuardScores(Inst, SubWS->GL, SubWS->GR,
                                             SubWS->HL, SubWS->HR, KEff)
                        : std::vector<unsigned>();
      for (unsigned K = 0; K < KEff; ++K) {
        bool HasL = false, HasR = false;
        for (unsigned U = 0; U < NL; ++U)
          if (SubWS->GL[U] && SubWS->HL[U] == K)
            HasL = true;
        for (unsigned V = 0; V < NR; ++V)
          if (SubWS->GR[V] && SubWS->HR[V] == K)
            HasR = true;
        SolObj.col_value[ALBase + K] = HasL ? 1.0 : 0.0;
        SolObj.col_value[ARBase + K] = HasR ? 1.0 : 0.0;
        SolObj.col_value[BBase + K] = (HasL && HasR) ? 1.0 : 0.0;
        if (UseGuardScores && Scores[K] >= SkipThreshold) {
          SolObj.col_value[RetainBase + K] = 1.0;
          SolObj.col_value[RetainBothBase + K] = HasL && HasR ? 1.0 : 0.0;
        }
      }
      if (WithTopo) {
        for (unsigned U = 0; U < NL; ++U)
          SolObj.col_value[TotalVars + U] = SubWS->TL[U];
        for (unsigned V = 0; V < NR; ++V)
          SolObj.col_value[TotalVars + NL + V] = SubWS->TR[V];
      }
      H.setSolution(SolObj);
    }
    return HP;
  };

  // Early deterministic exit if Step-1 already exhausted the per-block LP budget
  if (Cfg.MaxLpIters > 0 && remLpIters() <= 0) {
    bool UseLag = (!OldEval || LagDer.ObjFull2Way >= OldEval->ObjFull2Way - 1e-7);
    const DerivedSolution &Pick = BestWS ? *BestWS : LagDer;
    std::string StStr =
        UseLag ? "FallbackLag(lp_iters)" : "Limit(lp_iters)+OldWS";
    return makeResultFromDerived(Inst, Pick, StStr, /*Certified=*/false,
                                 /*FallbackLag=*/UseLag, "lp_iters",
                                 OldR.DualBound + Kappa0, TotalNodes,
                                 TotalLpIters, T0);
  }

  // A4: LP relaxation fast cutoff (under deterministic LP-iter budget)
  auto HLP = build2WayModel(/*IsMIP=*/false, /*WithTopo=*/false, 0);
  int64_t LPIters = 0;
  bool HitLPIter = false;
  HighsModelStatus LPSt = runHiGHSWithDeterministicBudget(
      *HLP, Cfg.MaxLpIters > 0 ? std::max<int64_t>(1, remLpIters()) : 0,
      /*IsMIP=*/false, Cfg.SafetyTimeoutSec, LPIters, HitLPIter);
  TotalLpIters += LPIters;
  if (A1Active && LPSt == HighsModelStatus::kInfeasible) {
    return makeResultFromDerived(Inst, *A1Inc, "Optimal(cutoff)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", A1Inc->ObjFull2Way, TotalNodes,
                                 TotalLpIters, T0);
  }
  double LPUB = (LPSt == HighsModelStatus::kOptimal)
                    ? (HLP->getObjectiveValue() + ObjOffset)
                    : 1e30;
  if (A1Active && LPSt == HighsModelStatus::kOptimal &&
      LPUB <= A1Inc->ObjFull2Way + 1e-7) {
    return makeResultFromDerived(Inst, *A1Inc, "Optimal(cutoff)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", LPUB, TotalNodes, TotalLpIters, T0);
  }

  // Main 2-way MIP loop with lazy cycle cuts + TOPO carryover/fallback.
  // If Step-1 already required TOPO (and NL+NR <= 120), start Step-2 directly
  // with TOPO instead of wasting 3 cyclic 2-way MIP solves.
  const bool StartWithTopo = (OldR.UsedTopo && (NL + NR) <= 120);
  int64_t RemNodes =
      Cfg.MaxMipNodes > 0 ? std::max<int64_t>(1, Cfg.MaxMipNodes - TotalNodes)
                          : 0;
  auto HMIPP = build2WayModel(/*IsMIP=*/true, /*WithTopo=*/StartWithTopo,
                              RemNodes);
  bool UsedTopo = StartWithTopo;
  unsigned Cuts = 0;
  bool SubInfeasible = false;
  bool MipOptimal = false;
  std::string LimitHit = "none";
  double MipDual = LPUB;
  std::vector<double> BestColVal;
  std::vector<unsigned> Chosen;

  for (unsigned Iter = 0; Iter < 32; ++Iter) {
    Highs &HMIP = *HMIPP;
    if (Cfg.MaxLpIters > 0 && remLpIters() <= 0) {
      LimitHit = "lp_iters";
      break;
    }
    if (Cfg.MaxMipNodes > 0 && RemNodes <= 0 && Iter > 0) {
      LimitHit = "node_limit";
      break;
    }
    if (Cfg.MaxMipNodes > 0)
      HMIP.setOptionValue(
          "mip_max_nodes",
          static_cast<HighsInt>(std::max<int64_t>(1, RemNodes)));
    int64_t CallIters = 0;
    bool HitIter = false;
    HighsModelStatus St = runHiGHSWithDeterministicBudget(
        HMIP, Cfg.MaxLpIters > 0 ? std::max<int64_t>(1, remLpIters()) : 0,
        /*IsMIP=*/true, Cfg.SafetyTimeoutSec, CallIters, HitIter);
    const HighsInfo &Info = HMIP.getInfo();
    int64_t Nodes = std::max<int64_t>(0, Info.mip_node_count);
    TotalNodes += Nodes;
    TotalLpIters += CallIters;
    if (Cfg.MaxMipNodes > 0)
      RemNodes = std::max<int64_t>(0, RemNodes - Nodes);

    if (St == HighsModelStatus::kInfeasible) {
      SubInfeasible = true;
      break;
    }
    if (Info.mip_dual_bound < 1e20)
      MipDual = Info.mip_dual_bound + ObjOffset;
    const auto &ColVal = HMIP.getSolution().col_value;
    if (ColVal.size() < TotalVars) {
      if (HitIter)
        LimitHit = "lp_iters";
      else
        LimitHit = "node_limit";
      break;
    }
    BestColVal = ColVal;
    Chosen.clear();
    std::vector<std::pair<unsigned, unsigned>> Pairs;
    for (unsigned M = 0; M < NumC; ++M) {
      if (ColVal[M] > 0.5) {
        Chosen.push_back(M);
        Pairs.push_back({Inst.Cands[M].U, Inst.Cands[M].V});
      }
    }
    auto Cyc = findMinimalCyclePairs(NL, NR, Inst.EdgesL, Inst.EdgesR, Pairs);
    if (Cyc.empty()) {
      if (St == HighsModelStatus::kOptimal)
        MipOptimal = true;
      else if (HitIter)
        LimitHit = "lp_iters";
      else
        LimitHit = "node_limit";
      break;
    }
    if (HitIter) {
      LimitHit = "lp_iters";
      break;
    }
    if (St != HighsModelStatus::kOptimal) {
      LimitHit = "node_limit";
      break;
    }

    Cuts++;
    if (Cuts >= 3 && !UsedTopo && (NL + NR) <= 120) {
      HMIPP = build2WayModel(/*IsMIP=*/true, /*WithTopo=*/true,
                             Cfg.MaxMipNodes > 0 ? std::max<int64_t>(1, RemNodes)
                                                 : 0);
      UsedTopo = true;
      continue;
    }
    std::vector<HighsInt> CutCols;
    for (const auto &PK : Cyc) {
      auto It = PairToCands.find(PK);
      if (It != PairToCands.end())
        for (unsigned PIdx : It->second)
          CutCols.push_back(static_cast<HighsInt>(PIdx));
    }
    std::vector<double> CutVals(CutCols.size(), 1.0);
    HMIP.addRow(-kHighsInf, static_cast<double>(Cyc.size() - 1),
                static_cast<HighsInt>(CutCols.size()), CutCols.data(),
                CutVals.data());
  }

  if (A1Active && SubInfeasible) {
    return makeResultFromDerived(Inst, *A1Inc, "Optimal(cutoff)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", A1Inc->ObjFull2Way, TotalNodes,
                                 TotalLpIters, T0);
  }

  // Deterministic cycle repair if limit hit mid-cycle
  bool Repaired = false;
  if (!BestColVal.empty()) {
    while (true) {
      std::vector<std::pair<unsigned, unsigned>> Pairs;
      Pairs.reserve(Chosen.size());
      for (unsigned CIdx : Chosen)
        Pairs.push_back({Inst.Cands[CIdx].U, Inst.Cands[CIdx].V});
      auto Cyc = findMinimalCyclePairs(NL, NR, Inst.EdgesL, Inst.EdgesR, Pairs);
      if (Cyc.empty())
        break;
      Repaired = true;
      MipOptimal = false;
      std::pair<unsigned, unsigned> Drop = Cyc[0];
      double BestDropB = 1e30;
      for (const auto &PK : Cyc) {
        double MaxB = -1e30;
        auto It = PairToCands.find(PK);
        if (It != PairToCands.end())
          for (unsigned PIdx : It->second)
            MaxB = std::max(MaxB, Inst.Cands[PIdx].B);
        if (MaxB < BestDropB) {
          BestDropB = MaxB;
          Drop = PK;
        }
      }
      Chosen.erase(std::remove_if(Chosen.begin(), Chosen.end(),
                                  [&](unsigned CIdx) {
                                    return Inst.Cands[CIdx].U == Drop.first &&
                                           Inst.Cands[CIdx].V == Drop.second;
                                  }),
                   Chosen.end());
    }
  }

  DerivedSolution FinalDer;
  if (!BestColVal.empty()) {
    FinalDer = deriveFullSolution(Inst, Chosen, Cfg);
    // Preserve strictly cheaper valid 2-way layer packing from HiGHS if any
    if (!Repaired && FinalDer.Valid && BestColVal.size() >= TotalVars) {
      std::vector<unsigned> RawHL(NL, 0), RawHR(NR, 0);
      std::set<unsigned> ActiveLayers;
      for (unsigned U = 0; U < NL; ++U) {
        RawHL[U] = static_cast<unsigned>(
            std::max<long>(0, std::lround(BestColVal[HLBase + U])));
        if (FinalDer.GL[U])
          ActiveLayers.insert(RawHL[U]);
      }
      for (unsigned V = 0; V < NR; ++V) {
        RawHR[V] = static_cast<unsigned>(
            std::max<long>(0, std::lround(BestColVal[HRBase + V])));
        if (FinalDer.GR[V])
          ActiveLayers.insert(RawHR[V]);
      }
      if (!ActiveLayers.empty()) {
        std::vector<unsigned> SortedL(ActiveLayers.begin(), ActiveLayers.end());
        std::map<unsigned, unsigned> Remap;
        for (unsigned I = 0; I < SortedL.size(); ++I)
          Remap[SortedL[I]] = I;
        auto mapH = [&](unsigned Val) -> unsigned {
          unsigned Cnt = 0;
          for (unsigned AK : SortedL)
            if (AK < Val)
              Cnt++;
          return Cnt;
        };
        std::vector<unsigned> CandHL(NL, 0), CandHR(NR, 0);
        for (unsigned U = 0; U < NL; ++U)
          CandHL[U] = FinalDer.GL[U] ? Remap[RawHL[U]] : mapH(RawHL[U]);
        for (unsigned V = 0; V < NR; ++V)
          CandHR[V] = FinalDer.GR[V] ? Remap[RawHR[V]] : mapH(RawHR[V]);
        unsigned CandH = SortedL.size();
        auto CandKinds = computeSegKinds(NL, NR, FinalDer.GL, FinalDer.GR,
                                         CandHL, CandHR, CandH);
        bool HasEmpty = false;
        unsigned CN1 = 0, CN2 = 0;
        for (const auto &SK : CandKinds) {
          if (SK == "2way")
            CN2++;
          else if (SK == "1way-L" || SK == "1way-R")
            CN1++;
          else
            HasEmpty = true;
        }
        double RawCost =
            guardSplitCost(Inst, Cfg, FinalDer.GL, FinalDer.GR, CandHL, CandHR,
                           CandKinds, CN1, CN2);
        if (!HasEmpty && RawCost < FinalDer.SplitCost2Way - 1e-7 &&
            verifyLayerAssignment(Inst, Chosen, FinalDer.GL, FinalDer.GR,
                                  CandHL, CandHR, CandH, Cfg.MaxBranchSplits)) {
          FinalDer.HL = std::move(CandHL);
          FinalDer.HR = std::move(CandHR);
          FinalDer.H = CandH;
          FinalDer.Num1Way = CN1;
          FinalDer.Num2Way = CN2;
          FinalDer.SegKinds = std::move(CandKinds);
          FinalDer.SplitCost2Way = RawCost;
          FinalDer.ObjFull2Way = FinalDer.ObjStage1 - RawCost + Kappa0;
        }
      }
    }
  }

  // A1 optimality closure: if subproblem proved optimal and <= A1Inc, return A1Inc
  if (A1Active && MipOptimal &&
      (!FinalDer.Valid || FinalDer.ObjFull2Way <= A1Inc->ObjFull2Way + 1e-7)) {
    return makeResultFromDerived(Inst, *A1Inc, "Optimal(cutoff)",
                                 /*Certified=*/true, /*FallbackLag=*/false,
                                 "none", MipDual, TotalNodes, TotalLpIters, T0);
  }

  // Hard lower-bound invariant: never worse than best feasible warm start
  if (!FinalDer.Valid || !FinalDer.FeasibleHmax ||
      (BestWS && FinalDer.ObjFull2Way < BestWS->ObjFull2Way - 1e-7)) {
    bool UseLag = (!OldEval || LagDer.ObjFull2Way >= OldEval->ObjFull2Way - 1e-7);
    const DerivedSolution &Pick = BestWS ? *BestWS : LagDer;
    std::string StStr =
        UseLag ? ("FallbackLag(" + LimitHit + ")")
               : ("Limit(" + LimitHit + ")+OldWS");
    return makeResultFromDerived(Inst, Pick, StStr, /*Certified=*/false,
                                 /*FallbackLag=*/UseLag, LimitHit, MipDual,
                                 TotalNodes, TotalLpIters, T0);
  }
  assert(FinalDer.Valid && FinalDer.FeasibleHmax &&
         (!BestWS || FinalDer.ObjFull2Way >= BestWS->ObjFull2Way - 1e-7) &&
         "Final ILP solution violated warm-start lower bound");

  std::string StStr = MipOptimal
                          ? (UsedTopo ? "Optimal+TOPO" : "Optimal")
                          : ("Limit(" + LimitHit + ")" +
                             (Repaired ? "+CYC_REPAIR" : ""));
  bool FallbackLag =
      (!MipOptimal && FinalDer.ObjFull2Way <= LagDer.ObjFull2Way + 1e-7);
  if (FallbackLag)
    return makeResultFromDerived(Inst, LagDer, "FallbackLag(" + LimitHit + ")",
                                 /*Certified=*/false, /*FallbackLag=*/true,
                                 LimitHit, MipDual, TotalNodes, TotalLpIters,
                                 T0);

  return makeResultFromDerived(Inst, FinalDer, StStr, MipOptimal,
                               /*FallbackLag=*/false, LimitHit, MipDual,
                               TotalNodes, TotalLpIters, T0);
#endif
}

FullILPResult FullILPStage1Solver::solve(const Stage1Instance &Inst,
                                         unsigned CompatPairCount,
                                         const FullILPConfig &Cfg) const {
  return solveFullILP2Way(Inst, CompatPairCount, Cfg);
}

FullILPResult LagFlowStage1Solver::solve(const Stage1Instance &Inst,
                                         unsigned /*CompatPairCount*/,
                                         const FullILPConfig &Cfg) const {
  FullILPResult Out;
  if (Inst.Cands.empty())
    return Out;

  Stage1LagConfig SCfg;
  SCfg.MaxIters = Cfg.LagMaxIters;
  SCfg.AuditCert = Cfg.AuditLagCert;
  Stage1LagResult Res = solveStage1Lagrangian(Inst, SCfg);

  if (Cfg.AuditLagCert) {
    double GapPct = (Res.DualUB > Res.PrimalObj && Res.DualUB > 1e-6)
                        ? 100.0 * (Res.DualUB - Res.PrimalObj) / Res.DualUB
                        : 0.0;
    llvm::errs() << "LAG_CERT fn=" << Inst.Fn << " L=" << Inst.L
                 << " R=" << Inst.R << " NL=" << Inst.NL << " NR=" << Inst.NR
                 << " C=" << Inst.Cands.size() << " S=" << Inst.Selects.size()
                 << " iters=" << Res.Iters << " feas=" << (Res.Feasible ? 1 : 0)
                 << " cert=" << (Res.Certified ? 1 : 0) << " bl=0"
                 << " primal=" << llvm::format("%.4f", Res.PrimalObj)
                 << " dual=" << llvm::format("%.4f", Res.DualUB)
                 << " gap_pct=" << llvm::format("%.2f", GapPct)
                 << " cyc_cuts=" << Res.CycCuts
                 << " merged=" << Res.Matching.size() << "\n";
  }

  Out.Valid = Res.Feasible;
  Out.Certified = Res.Certified;
  Out.FallbackLag = true;
  Out.Status = "LagFlow";
  Out.ObjFull = Res.PrimalObj;
  Out.DualBound = Res.DualUB;
  if (Res.Feasible)
    Out.Pairs = std::move(Res.Matching);
  return Out;
}

} // namespace darm_stage1
