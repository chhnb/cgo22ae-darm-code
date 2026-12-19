//===- FullILPSolver.cpp - Built-in HiGHS 2-Way Guard-Segment ILP -*- C++ -*-=//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FullILPSolver.h"
#include "DARMCostModel.h"
#include "llvm/Support/CommandLine.h"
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
DARMPhaseProfile gDARMProf;


bool isBuiltinHiGHSAvailable() {
#ifdef DARM_HAVE_HIGHS
  return true;
#else
  return false;
#endif
}

namespace {

static llvm::cl::opt<unsigned> TopoMaxMatchableNodes(
    "darm-ilp-topo-max-nodes", llvm::cl::init(320), llvm::cl::Hidden,
    llvm::cl::desc("Max compressed matchable nodes (|V_L^M|+|V_R^M|) to enable explicit TOPO"));

static llvm::cl::opt<unsigned> TopoMaxPairs(
    "darm-ilp-topo-max-pairs", llvm::cl::init(6000), llvm::cl::Hidden,
    llvm::cl::desc("Max PairToCands size to enable explicit TOPO"));

static llvm::cl::opt<bool> RelaxYAsym(
    "darm-ilp-relax-y-asym", llvm::cl::init(true), llvm::cl::Hidden,
    llvm::cl::desc("Test relaxing y_s to continuous on highly asymmetric blocks (max>=4*min)"));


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
  // Sink unguarded (shared/merged/speculated) nodes to the earliest layer of
  // their consumers (ALAP) without moving any guarded node, preventing live
  // ranges of GEPs/loads from stretching across multiple guard layers.
  for (size_t Idx = TopoOrder.size(); Idx-- > 0;) {
    unsigned N = TopoOrder[Idx];
    if (nodeGuard(N) != 0 || Adj[N].empty())
      continue;
    unsigned MinSuccH = std::numeric_limits<unsigned>::max();
    for (unsigned W : Adj[N])
      MinSuccH = std::min(MinSuccH, HNode[W]);
    if (MinSuccH < std::numeric_limits<unsigned>::max() && MinSuccH > HNode[N])
      HNode[N] = MinSuccH;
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

static FullILPResult makeResultFromDerived(const Stage1Instance &Inst,
                                           const DerivedSolution &D,
                                           const std::string &Status,
                                           bool Certified, bool UsedChunking,
                                           const std::string &LimitHit,
                                           double DualBound, int64_t MipNodes,
                                           int64_t LpIters,
                                           Clock::time_point T0) {
  FullILPResult R;
  R.Valid = D.Valid;
  R.Certified = Certified;
  R.UsedChunking = UsedChunking;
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

struct Stage1OldRes {
  bool Optimal = false;
  bool Infeasible = false;
  bool UsedTopo = false;
  unsigned CutRounds = 0;
  unsigned TotalCyclesCut = 0;
  unsigned MatchableNodes = 0;
  std::string LimitHit = "none";
  int64_t MipNodes = 0;
  int64_t LpIters = 0;
  double DualBound = 0.0;
  DerivedSolution Sol;
};

/// Solve Stage-1 Old ILP (x, y only; optionally ForceBranchless where every
/// NonSpec instruction must be matched).

//===----------------------------------------------------------------------===//
// Part A: Strictly Optimality-Preserving MILP Space Tightening Helpers
//===----------------------------------------------------------------------===//

struct ReachBitsets {
  unsigned N = 0;
  unsigned Words = 0;
  std::vector<uint64_t> Bits; // row u at u*Words

  void build(unsigned NumNodes,
             const std::vector<std::pair<unsigned, unsigned>> &Edges) {
    N = NumNodes;
    Words = (N + 63) / 64;
    Bits.assign(static_cast<size_t>(N) * Words, 0ULL);
    std::vector<std::vector<unsigned>> Adj(N);
    std::vector<unsigned> InDeg(N, 0);
    for (const auto &E : Edges) {
      if (E.first < N && E.second < N && E.first != E.second) {
        Adj[E.first].push_back(E.second);
        InDeg[E.second]++;
      }
    }
    // Topological order (Kahn) then reverse DP for transitive closure
    std::vector<unsigned> Topo;
    Topo.reserve(N);
    std::queue<unsigned> Q;
    for (unsigned I = 0; I < N; ++I)
      if (InDeg[I] == 0)
        Q.push(I);
    while (!Q.empty()) {
      unsigned U = Q.front();
      Q.pop();
      Topo.push_back(U);
      for (unsigned V : Adj[U])
        if (--InDeg[V] == 0)
          Q.push(V);
    }
    for (int I = static_cast<int>(Topo.size()) - 1; I >= 0; --I) {
      unsigned U = Topo[I];
      uint64_t *RowU = Bits.data() + static_cast<size_t>(U) * Words;
      for (unsigned V : Adj[U]) {
        RowU[V >> 6] |= (1ULL << (V & 63));
        const uint64_t *RowV = Bits.data() + static_cast<size_t>(V) * Words;
        for (unsigned W = 0; W < Words; ++W)
          RowU[W] |= RowV[W];
      }
    }
  }

  bool reaches(unsigned A, unsigned B) const {
    if (A >= N || B >= N)
      return false;
    return (Bits[static_cast<size_t>(A) * Words + (B >> 6)] >> (B & 63)) & 1ULL;
  }
};

struct TighteningInfo {
  ReachBitsets ReachL, ReachR;
  // Symmetry-breaking adjacent pairs (u1 < u2) and (v1 < v2)
  std::vector<std::pair<unsigned, unsigned>> SymPairsL, SymPairsR;
};

static TighteningInfo computeTighteningInfo(
    const Stage1Instance &Inst,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::vector<std::vector<unsigned>> &VToCands) {
  TighteningInfo T;
  const unsigned NL = Inst.NL, NR = Inst.NR;
  T.ReachL.build(NL, Inst.EdgesL);
  T.ReachR.build(NR, Inst.EdgesR);

  // Order-preserving symmetry breaking on strictly automorphic independent nodes
  std::vector<uint8_t> IsProdL(NL, 0), IsProdR(NR, 0);
  for (const auto &Sel : Inst.Selects) {
    if (Sel.ProdU >= 0 && static_cast<unsigned>(Sel.ProdU) < NL)
      IsProdL[Sel.ProdU] = 1;
    if (Sel.ProdV >= 0 && static_cast<unsigned>(Sel.ProdV) < NR)
      IsProdR[Sel.ProdV] = 1;
  }

  auto buildSymPairs = [&](bool IsLeft, unsigned N,
                           const std::vector<uint8_t> &IsProd,
                           const std::vector<uint8_t> &NonSpec,
                           const std::vector<unsigned> &GScores,
                           const std::vector<std::pair<unsigned, unsigned>> &Edges,
                           const std::vector<std::vector<unsigned>> &ToCands,
                           std::vector<std::pair<unsigned, unsigned>> &OutPairs) {
    std::vector<std::vector<unsigned>> Preds(N), Succs(N);
    for (const auto &E : Edges) {
      if (E.first < N && E.second < N) {
        Succs[E.first].push_back(E.second);
        Preds[E.second].push_back(E.first);
      }
    }
    for (unsigned I = 0; I < N; ++I) {
      std::sort(Preds[I].begin(), Preds[I].end());
      Preds[I].erase(std::unique(Preds[I].begin(), Preds[I].end()), Preds[I].end());
      std::sort(Succs[I].begin(), Succs[I].end());
      Succs[I].erase(std::unique(Succs[I].begin(), Succs[I].end()), Succs[I].end());
    }
    using CandSig = std::tuple<unsigned, unsigned, int64_t, std::vector<unsigned>>;
    using NodeSig = std::tuple<uint8_t, unsigned, std::vector<unsigned>,
                               std::vector<unsigned>, std::vector<CandSig>>;
    std::map<NodeSig, std::vector<unsigned>> Groups;
    for (unsigned I = 0; I < N; ++I) {
      if (IsProd[I] || ToCands[I].empty())
        continue;
      std::vector<CandSig> CS;
      CS.reserve(ToCands[I].size());
      for (unsigned CIdx : ToCands[I]) {
        const auto &C = Inst.Cands[CIdx];
        unsigned Other = IsLeft ? C.V : C.U;
        std::vector<unsigned> Reqs = C.Reqs;
        std::sort(Reqs.begin(), Reqs.end());
        CS.emplace_back(Other, C.O, static_cast<int64_t>(std::llround(C.B * 1e6)),
                        std::move(Reqs));
      }
      std::sort(CS.begin(), CS.end());
      uint8_t NS = (I < NonSpec.size() && NonSpec[I]) ? 1 : 0;
      unsigned GS = (I < GScores.size()) ? GScores[I] : 0;
      NodeSig Sig(NS, GS, Preds[I], Succs[I], std::move(CS));
      Groups[Sig].push_back(I);
    }
    for (auto &KV : Groups) {
      auto &Nodes = KV.second;
      if (Nodes.size() < 2)
        continue;
      std::sort(Nodes.begin(), Nodes.end());
      for (size_t K = 0; K + 1 < Nodes.size(); ++K)
        OutPairs.push_back({Nodes[K], Nodes[K + 1]});
    }
  };
  buildSymPairs(true, NL, IsProdL, Inst.NonSpecL, Inst.GuardScoresL, Inst.EdgesL,
                UToCands, T.SymPairsL);
  buildSymPairs(false, NR, IsProdR, Inst.NonSpecR, Inst.GuardScoresR, Inst.EdgesR,
                VToCands, T.SymPairsR);
  return T;
}

static void addSymmetryBreakingRows(
    Highs &H, const Stage1Instance &Inst,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::vector<std::vector<unsigned>> &VToCands,
    const TighteningInfo &T) {
  const unsigned NL = Inst.NL, NR = Inst.NR;
  for (const auto &P : T.SymPairsL) {
    unsigned U1 = P.first, U2 = P.second;
    // Row 1: sum x_{U1} - sum x_{U2} >= 0
    std::vector<HighsInt> C1;
    std::vector<double> V1;
    for (unsigned M : UToCands[U1]) {
      C1.push_back(static_cast<HighsInt>(M));
      V1.push_back(1.0);
    }
    for (unsigned M : UToCands[U2]) {
      C1.push_back(static_cast<HighsInt>(M));
      V1.push_back(-1.0);
    }
    H.addRow(0.0, kHighsInf, static_cast<HighsInt>(C1.size()), C1.data(), V1.data());
    // Row 2: sum (V_m + 1) x_{U1,m} + sum (NR - V_m) x_{U2,m} <= NR
    std::vector<HighsInt> C2;
    std::vector<double> V2;
    for (unsigned M : UToCands[U1]) {
      C2.push_back(static_cast<HighsInt>(M));
      V2.push_back(static_cast<double>(Inst.Cands[M].V + 1));
    }
    for (unsigned M : UToCands[U2]) {
      C2.push_back(static_cast<HighsInt>(M));
      V2.push_back(static_cast<double>(NR - Inst.Cands[M].V));
    }
    H.addRow(-kHighsInf, static_cast<double>(NR),
             static_cast<HighsInt>(C2.size()), C2.data(), V2.data());
  }
  for (const auto &P : T.SymPairsR) {
    unsigned V1Idx = P.first, V2Idx = P.second;
    std::vector<HighsInt> C1;
    std::vector<double> V1;
    for (unsigned M : VToCands[V1Idx]) {
      C1.push_back(static_cast<HighsInt>(M));
      V1.push_back(1.0);
    }
    for (unsigned M : VToCands[V2Idx]) {
      C1.push_back(static_cast<HighsInt>(M));
      V1.push_back(-1.0);
    }
    H.addRow(0.0, kHighsInf, static_cast<HighsInt>(C1.size()), C1.data(), V1.data());
    std::vector<HighsInt> C2;
    std::vector<double> V2;
    for (unsigned M : VToCands[V1Idx]) {
      C2.push_back(static_cast<HighsInt>(M));
      V2.push_back(static_cast<double>(Inst.Cands[M].U + 1));
    }
    for (unsigned M : VToCands[V2Idx]) {
      C2.push_back(static_cast<HighsInt>(M));
      V2.push_back(static_cast<double>(NL - Inst.Cands[M].U));
    }
    H.addRow(-kHighsInf, static_cast<double>(NL),
             static_cast<HighsInt>(C2.size()), C2.data(), V2.data());
  }
}

/// Property 5a: Pre-add aggregated 2-cycle crossing conflict clique rows
/// (when u1 ->+ u2 in G_L, for fixed (u2, v2) in P, all (u1, v1) with v2 ->+ v1
/// form a mutually exclusive clique with (u2, v2)).
static void addPre2CycleCliqueRows(
    Highs &H, const Stage1Instance &Inst,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>> &PairToCands,
    const TighteningInfo &T, unsigned MaxRows = 1500) {
  const unsigned NL = Inst.NL, NR = Inst.NR;
  unsigned MatchL = 0, MatchR = 0;
  std::vector<uint8_t> HasR(NR, 0);
  for (unsigned U = 0; U < NL; ++U)
    if (!UToCands[U].empty())
      MatchL++;
  for (const auto &KV : PairToCands)
    HasR[KV.first.second] = 1;
  for (unsigned V = 0; V < NR; ++V)
    if (HasR[V])
      MatchR++;
  if (MatchL + MatchR > 400 || Inst.Cands.size() > 6000)
    return;
  // Map u -> unique partner v list
  std::vector<std::vector<unsigned>> UPartners(NL);
  for (const auto &KV : PairToCands)
    UPartners[KV.first.first].push_back(KV.first.second);

  struct CliqueCand {
    size_t Size;
    unsigned U1, U2, V2;
    std::vector<HighsInt> Cols;
  };
  std::vector<CliqueCand> Cliques;
  for (const auto &KV : PairToCands) {
    unsigned U2 = KV.first.first, V2 = KV.first.second;
    const auto &P2 = KV.second;
    for (unsigned U1 = 0; U1 < NL; ++U1) {
      if (U1 == U2 || UPartners[U1].empty() || !T.ReachL.reaches(U1, U2))
        continue;
      std::vector<HighsInt> Cols;
      for (unsigned V1 : UPartners[U1]) {
        if (V1 != V2 && T.ReachR.reaches(V2, V1)) {
          auto It = PairToCands.find({U1, V1});
          if (It != PairToCands.end())
            for (unsigned M : It->second)
              Cols.push_back(static_cast<HighsInt>(M));
        }
      }
      if (!Cols.empty()) {
        for (unsigned M : P2)
          Cols.push_back(static_cast<HighsInt>(M));
        std::sort(Cols.begin(), Cols.end());
        Cols.erase(std::unique(Cols.begin(), Cols.end()), Cols.end());
        Cliques.push_back({Cols.size(), U1, U2, V2, std::move(Cols)});
      }
    }
  }
  if (Cliques.empty())
    return;
  std::sort(Cliques.begin(), Cliques.end(),
            [](const CliqueCand &A, const CliqueCand &B) {
              if (A.Size != B.Size)
                return A.Size > B.Size;
              return std::tie(A.U1, A.U2, A.V2) < std::tie(B.U1, B.U2, B.V2);
            });
  std::set<std::vector<HighsInt>> Seen;
  unsigned Added = 0;
  for (const auto &Cl : Cliques) {
    if (Added >= MaxRows)
      break;
    if (!Seen.insert(Cl.Cols).second)
      continue;
    std::vector<double> Vals(Cl.Cols.size(), 1.0);
    H.addRow(-kHighsInf, 1.0, static_cast<HighsInt>(Cl.Cols.size()),
             Cl.Cols.data(), Vals.data());
    Added++;
  }
}

struct CompressedTopoGraph {
  std::vector<unsigned> MatchL;      // original u indices in V_L^M
  std::vector<unsigned> MatchR;      // original v indices in V_R^M
  std::vector<int> MapL;             // NL -> [0, ML) or -1
  std::vector<int> MapR;             // NR -> [0, MR) or -1
  std::vector<std::pair<unsigned, unsigned>> RedEdgesL; // indices in [0, ML)
  std::vector<std::pair<unsigned, unsigned>> RedEdgesR; // indices in [0, MR)
  unsigned MBig = 1;

  unsigned numNodes() const {
    return static_cast<unsigned>(MatchL.size() + MatchR.size());
  }
};

static CompressedTopoGraph buildCompressedTopoGraph(
    unsigned NL, unsigned NR,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::vector<std::vector<unsigned>> &VToCands,
    const TighteningInfo &Tight) {
  CompressedTopoGraph G;
  G.MapL.assign(NL, -1);
  G.MapR.assign(NR, -1);
  for (unsigned U = 0; U < NL; ++U) {
    if (!UToCands[U].empty()) {
      G.MapL[U] = static_cast<int>(G.MatchL.size());
      G.MatchL.push_back(U);
    }
  }
  for (unsigned V = 0; V < NR; ++V) {
    if (!VToCands[V].empty()) {
      G.MapR[V] = static_cast<int>(G.MatchR.size());
      G.MatchR.push_back(V);
    }
  }

  auto buildTransitiveReduction =
      [](const std::vector<unsigned> &Nodes, const ReachBitsets &Reach,
         std::vector<std::pair<unsigned, unsigned>> &OutEdges) {
        const unsigned M = static_cast<unsigned>(Nodes.size());
        if (M <= 1)
          return;
        const unsigned Words = (M + 63u) / 64u;
        std::vector<uint64_t> OutBits(static_cast<size_t>(M) * Words, 0ULL);
        std::vector<uint64_t> InBits(static_cast<size_t>(M) * Words, 0ULL);
        for (unsigned I = 0; I < M; ++I) {
          for (unsigned J = 0; J < M; ++J) {
            if (I != J && Reach.reaches(Nodes[I], Nodes[J])) {
              OutBits[static_cast<size_t>(I) * Words + (J >> 6)] |=
                  (1ULL << (J & 63u));
              InBits[static_cast<size_t>(J) * Words + (I >> 6)] |=
                  (1ULL << (I & 63u));
            }
          }
        }
        for (unsigned I = 0; I < M; ++I) {
          const uint64_t *RowI = OutBits.data() + static_cast<size_t>(I) * Words;
          for (unsigned J = 0; J < M; ++J) {
            if (!((RowI[J >> 6] >> (J & 63u)) & 1ULL))
              continue;
            const uint64_t *ColJ = InBits.data() + static_cast<size_t>(J) * Words;
            bool HasMid = false;
            for (unsigned W = 0; W < Words; ++W) {
              if (RowI[W] & ColJ[W]) {
                HasMid = true;
                break;
              }
            }
            if (!HasMid)
              OutEdges.push_back({I, J});
          }
        }
      };

  buildTransitiveReduction(G.MatchL, Tight.ReachL, G.RedEdgesL);
  buildTransitiveReduction(G.MatchR, Tight.ReachR, G.RedEdgesR);

  const unsigned TotM = G.numNodes();
  G.MBig = (TotM > 1) ? (TotM - 1u) : 1u;
  return G;
}

static void addCompressedTopoVarsAndRows(
    Highs &H, const CompressedTopoGraph &CTG, unsigned BaseVarCount,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
        &PairToCands) {
  const unsigned ML = static_cast<unsigned>(CTG.MatchL.size());
  const unsigned MR = static_cast<unsigned>(CTG.MatchR.size());
  const double MBig = static_cast<double>(CTG.MBig);
  std::vector<double> Lo(ML + MR, 0.0), Hi(ML + MR, MBig);
  H.addVars(static_cast<HighsInt>(ML + MR), Lo.data(), Hi.data());
  HighsInt TLBase = static_cast<HighsInt>(BaseVarCount);
  HighsInt TRBase = static_cast<HighsInt>(BaseVarCount + ML);
  for (const auto &E : CTG.RedEdgesL) {
    HighsInt Cols[2] = {TLBase + static_cast<HighsInt>(E.first),
                        TLBase + static_cast<HighsInt>(E.second)};
    double Vals[2] = {1.0, -1.0};
    H.addRow(-kHighsInf, -1.0, 2, Cols, Vals);
  }
  for (const auto &E : CTG.RedEdgesR) {
    HighsInt Cols[2] = {TRBase + static_cast<HighsInt>(E.first),
                        TRBase + static_cast<HighsInt>(E.second)};
    double Vals[2] = {1.0, -1.0};
    H.addRow(-kHighsInf, -1.0, 2, Cols, Vals);
  }
  for (const auto &KV : PairToCands) {
    int IU = CTG.MapL[KV.first.first];
    int IV = CTG.MapR[KV.first.second];
    assert(IU >= 0 && IV >= 0);
    const auto &PIdxs = KV.second;
    std::vector<HighsInt> C1 = {TLBase + static_cast<HighsInt>(IU),
                                TRBase + static_cast<HighsInt>(IV)};
    std::vector<double> V1 = {1.0, -1.0};
    std::vector<HighsInt> C2 = {TRBase + static_cast<HighsInt>(IV),
                                TLBase + static_cast<HighsInt>(IU)};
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

static Stage1OldRes solveStage1OldILP(
    const Stage1Instance &Inst,
    const std::vector<std::vector<unsigned>> &UToCands,
    const std::vector<std::vector<unsigned>> &VToCands,
    const std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
        &PairToCands,
    const TighteningInfo &Tight, const FullILPConfig &Cfg, int64_t MaxLpIters,
    Clock::time_point T0) {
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
    const unsigned MinN = std::min(NL, NR), MaxN = std::max(NL, NR);
    const bool IsHighAsym = (MinN > 0 && MaxN >= 4 * MinN);
    const bool RelaxY = (NumC + NumS <= 4000) || (RelaxYAsym.getValue() && IsHighAsym);
    for (unsigned S = 0; S < NumS; ++S) {
      if (Inst.Selects[S].Sigma != 0.0)
        H.changeColCost(static_cast<HighsInt>(NumC + S),
                        -Inst.Selects[S].Sigma);
      if (!RelaxY)
        H.changeColIntegrality(static_cast<HighsInt>(NumC + S),
                               HighsVarType::kInteger);
    }

    // (C1) One-to-one matching capacity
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

    addCliqueAggregatedSelectRows(H, Inst, PairToCands);
    addSymmetryBreakingRows(H, Inst, UToCands, VToCands, Tight);
    if (WithTopo) {
      CompressedTopoGraph CTG =
          buildCompressedTopoGraph(NL, NR, UToCands, VToCands, Tight);
      addCompressedTopoVarsAndRows(H, CTG, TotalVars, PairToCands);
    }
    return HP;
  };

  int64_t RemNodes = Cfg.MaxMipNodes;
  int64_t RemIters = MaxLpIters;
  auto HP = buildModel(/*WithTopo=*/false, RemNodes);
  bool UsedTopo = false;
  bool HaveSol = false;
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

    const auto &Sol = H.getSolution();
    const auto &ColVal = Sol.col_value;
    if (!Sol.value_valid || ColVal.size() < TotalVars) {
      if (HitIter)
        Out.LimitHit = "lp_iters";
      else if (St != HighsModelStatus::kOptimal)
        Out.LimitHit = "node_limit";
      break;
    }

    HaveSol = true;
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
    Out.CutRounds = Cuts;
    if (Cuts == 1 && !UsedTopo) {
      addPre2CycleCliqueRows(H, Inst, UToCands, PairToCands, Tight, 800);
    }
    unsigned MatchNodes = 0;
    for (unsigned U = 0; U < NL; ++U)
      if (!UToCands[U].empty())
        MatchNodes++;
    for (unsigned V = 0; V < NR; ++V)
      if (!VToCands[V].empty())
        MatchNodes++;
    Out.MatchableNodes = MatchNodes;
    if (Cuts >= 3 && !UsedTopo &&
        MatchNodes <= TopoMaxMatchableNodes.getValue() &&
        PairToCands.size() <= TopoMaxPairs.getValue()) {
      HP = buildModel(/*WithTopo=*/true,
                      Cfg.MaxMipNodes > 0 ? std::max<int64_t>(1, RemNodes) : 0);
      UsedTopo = true;
      continue;
    }

    // Multi-Cycle Separation: iteratively extract all edge-disjoint minimal cycles
    // from the current integer matching and add all clique-strengthened cuts in one round.
    std::vector<std::vector<std::pair<unsigned, unsigned>>> FoundCycles;
    FoundCycles.push_back(std::move(Cyc));
    std::vector<std::pair<unsigned, unsigned>> WorkPairs = Pairs;
    while (true) {
      const auto &LastCyc = FoundCycles.back();
      auto DropPK = LastCyc[0];
      WorkPairs.erase(std::remove(WorkPairs.begin(), WorkPairs.end(), DropPK),
                      WorkPairs.end());
      auto NextCyc =
          findMinimalCyclePairs(NL, NR, Inst.EdgesL, Inst.EdgesR, WorkPairs);
      if (NextCyc.empty())
        break;
      FoundCycles.push_back(std::move(NextCyc));
    }
    Out.TotalCyclesCut += static_cast<unsigned>(FoundCycles.size());
    for (const auto &CurCyc : FoundCycles) {
      std::vector<HighsInt> CutCols;
      for (const auto &PK : CurCyc) {
        auto It = PairToCands.find(PK);
        if (It != PairToCands.end())
          for (unsigned PIdx : It->second)
            CutCols.push_back(static_cast<HighsInt>(PIdx));
      }
      std::vector<double> CutVals(CutCols.size(), 1.0);
      H.addRow(-kHighsInf, static_cast<double>(CurCyc.size() - 1),
               static_cast<HighsInt>(CutCols.size()), CutCols.data(),
               CutVals.data());
    }
  }

  if (!Out.Optimal && Out.LimitHit == "none" && Cuts >= 32)
    Out.LimitHit = "cut_limit";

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
  }
  if (HaveSol)
    Out.Sol = deriveFullSolution(Inst, Chosen, Cfg);
  Out.UsedTopo = UsedTopo;
  return Out;
}

struct ChunkMILPRes {
  DerivedSolution Sol;
  int64_t MipNodes = 0;
  int64_t LpIters = 0;
  unsigned NumWindows = 0;
  unsigned OptWindows = 0;
};

static std::vector<unsigned>
computeTopoOrderPreservingProgram(
    unsigned N, const std::vector<std::pair<unsigned, unsigned>> &Edges) {
  bool ProgramOk = true;
  for (const auto &E : Edges) {
    if (E.first >= E.second) {
      ProgramOk = false;
      break;
    }
  }
  std::vector<unsigned> Ord;
  Ord.reserve(N);
  if (ProgramOk) {
    for (unsigned I = 0; I < N; ++I)
      Ord.push_back(I);
    return Ord;
  }
  std::vector<std::vector<unsigned>> Adj(N);
  std::vector<unsigned> Indeg(N, 0);
  for (const auto &E : Edges) {
    if (E.first < N && E.second < N && E.first != E.second) {
      Adj[E.first].push_back(E.second);
      Indeg[E.second]++;
    }
  }
  std::priority_queue<unsigned, std::vector<unsigned>, std::greater<unsigned>>
      PQ;
  for (unsigned I = 0; I < N; ++I)
    if (Indeg[I] == 0)
      PQ.push(I);
  while (!PQ.empty()) {
    unsigned U = PQ.top();
    PQ.pop();
    Ord.push_back(U);
    for (unsigned W : Adj[U])
      if (--Indeg[W] == 0)
        PQ.push(W);
  }
  if (Ord.size() < N) {
    std::vector<uint8_t> Seen(N, 0);
    for (unsigned U : Ord)
      Seen[U] = 1;
    for (unsigned I = 0; I < N; ++I)
      if (!Seen[I])
        Ord.push_back(I);
  }
  return Ord;
}

struct MicroTile {
  unsigned Start = 0; // inclusive pos in Ord
  unsigned End = 0;   // inclusive pos in Ord
  bool EndsAtNonSpec = false;
};

static std::vector<MicroTile>
buildMicroTiles(const std::vector<unsigned> &Ord,
                const std::vector<uint8_t> &NonSpec, unsigned TileSize) {
  const unsigned N = static_cast<unsigned>(Ord.size());
  std::vector<MicroTile> Tiles;
  if (N == 0)
    return Tiles;
  TileSize = std::max(4u, TileSize);

  auto emitSpan = [&](unsigned S, unsigned E, bool EndsNS) {
    unsigned Len = E - S + 1;
    unsigned K = (Len + TileSize - 1) / TileSize;
    for (unsigned J = 0; J < K; ++J) {
      unsigned SubS = S + (J * Len) / K;
      unsigned SubE = S + ((J + 1) * Len) / K - 1;
      Tiles.push_back({SubS, SubE, (J + 1 == K) && EndsNS});
    }
  };

  unsigned SpanStart = 0;
  for (unsigned Pos = 0; Pos < N; ++Pos) {
    unsigned Node = Ord[Pos];
    bool IsNS = (Node < NonSpec.size() && NonSpec[Node] != 0);
    if (IsNS) {
      emitSpan(SpanStart, Pos, /*EndsNS=*/true);
      SpanStart = Pos + 1;
    }
  }
  if (SpanStart < N)
    emitSpan(SpanStart, N - 1, /*EndsNS=*/false);
  return Tiles;
}

/// Anchor-aligned topological micro-tile DP + sequential exact MILP solver for
/// large blocks. Each window is a disjoint monotone convex interval in
/// topological order, guaranteeing global 1-to-1 matching and acyclicity.
static ChunkMILPRes solveStage1ChunkedMILP(const Stage1Instance &Inst,
                                           const FullILPConfig &Cfg,
                                           Clock::time_point T0) {
  ChunkMILPRes Res;
  const unsigned NL = Inst.NL, NR = Inst.NR;
  const unsigned NumC = static_cast<unsigned>(Inst.Cands.size());
  const unsigned NumS = static_cast<unsigned>(Inst.Selects.size());

  const unsigned TileSize = std::max(4u, Cfg.ChunkTileSize);
  const unsigned WinMaxInsts = std::max(16u, Cfg.ChunkWinMaxInsts);
  const unsigned WinMaxCands = std::max(200u, Cfg.ChunkWinMaxCands);
  const int64_t WinMaxLpIters = Cfg.ChunkWinMaxLpIters;
  const int64_t WinMaxNodes = Cfg.ChunkWinMaxMipNodes;

  std::vector<unsigned> OrdL =
      computeTopoOrderPreservingProgram(NL, Inst.EdgesL);
  std::vector<unsigned> OrdR =
      computeTopoOrderPreservingProgram(NR, Inst.EdgesR);
  std::vector<unsigned> PosL(NL, 0), PosR(NR, 0);
  for (unsigned I = 0; I < NL; ++I)
    PosL[OrdL[I]] = I;
  for (unsigned I = 0; I < NR; ++I)
    PosR[OrdR[I]] = I;

  auto TilesL = buildMicroTiles(OrdL, Inst.NonSpecL, TileSize);
  auto TilesR = buildMicroTiles(OrdR, Inst.NonSpecR, TileSize);
  const unsigned KL = static_cast<unsigned>(TilesL.size());
  const unsigned KR = static_cast<unsigned>(TilesR.size());
  if (KL == 0 || KR == 0) {
    Res.Sol = deriveFullSolution(Inst, {}, Cfg);
    return Res;
  }

  std::vector<unsigned> TileOfPosL(NL, 0), TileOfPosR(NR, 0);
  for (unsigned A = 0; A < KL; ++A)
    for (unsigned P = TilesL[A].Start; P <= TilesL[A].End; ++P)
      TileOfPosL[P] = A;
  for (unsigned B = 0; B < KR; ++B)
    for (unsigned P = TilesR[B].Start; P <= TilesR[B].End; ++P)
      TileOfPosR[P] = B;

  std::unordered_map<uint64_t, double> ExitCredit;
  for (const auto &S : Inst.Selects) {
    if (S.IsExit && S.ProdU >= 0 && S.ProdV >= 0)
      ExitCredit[packPair(static_cast<unsigned>(S.ProdU),
                          static_cast<unsigned>(S.ProdV))] += S.Sigma;
  }

  std::vector<std::vector<unsigned>> UToCands(NL), VToCands(NR);
  std::vector<unsigned> TileCandCnt(static_cast<size_t>(KL) * KR, 0);
  for (unsigned M = 0; M < NumC; ++M) {
    unsigned U = Inst.Cands[M].U, V = Inst.Cands[M].V;
    UToCands[U].push_back(M);
    VToCands[V].push_back(M);
    unsigned A = TileOfPosL[PosL[U]];
    unsigned B = TileOfPosR[PosR[V]];
    TileCandCnt[static_cast<size_t>(A) * KR + B]++;
  }

  std::vector<double> RowSum(static_cast<size_t>(KL) * KR, 0.0);
  std::vector<double> ColSum(static_cast<size_t>(KL) * KR, 0.0);
  {
    std::vector<double> BestB(KR, 0.0);
    std::vector<unsigned> Touched;
    Touched.reserve(KR);
    for (unsigned U = 0; U < NL; ++U) {
      unsigned A = TileOfPosL[PosL[U]];
      Touched.clear();
      for (unsigned M : UToCands[U]) {
        unsigned V = Inst.Cands[M].V;
        unsigned B = TileOfPosR[PosR[V]];
        double Val = std::max(0.0, Inst.Cands[M].B);
        if (!ExitCredit.empty()) {
          auto It = ExitCredit.find(packPair(U, V));
          if (It != ExitCredit.end())
            Val += It->second;
        }
        if (Val > BestB[B]) {
          if (BestB[B] == 0.0)
            Touched.push_back(B);
          BestB[B] = Val;
        }
      }
      for (unsigned B : Touched) {
        RowSum[static_cast<size_t>(A) * KR + B] += BestB[B];
        BestB[B] = 0.0;
      }
    }
  }
  {
    std::vector<double> BestA(KL, 0.0);
    std::vector<unsigned> Touched;
    Touched.reserve(KL);
    for (unsigned V = 0; V < NR; ++V) {
      unsigned B = TileOfPosR[PosR[V]];
      Touched.clear();
      for (unsigned M : VToCands[V]) {
        unsigned U = Inst.Cands[M].U;
        unsigned A = TileOfPosL[PosL[U]];
        double Val = std::max(0.0, Inst.Cands[M].B);
        if (!ExitCredit.empty()) {
          auto It = ExitCredit.find(packPair(U, V));
          if (It != ExitCredit.end())
            Val += It->second;
        }
        if (Val > BestA[A]) {
          if (BestA[A] == 0.0)
            Touched.push_back(A);
          BestA[A] = Val;
        }
      }
      for (unsigned A : Touched) {
        ColSum[static_cast<size_t>(A) * KR + B] += BestA[A];
        BestA[A] = 0.0;
      }
    }
  }

  // Coarse O(KL * KR) monotone Needleman-Wunsch alignment over micro-tiles.
  const size_t Stride = KR + 1;
  std::vector<double> DP(static_cast<size_t>(KL + 1) * Stride, 0.0);
  std::vector<uint8_t> Back(static_cast<size_t>(KL + 1) * Stride, 0);
  for (unsigned A = 0; A < KL; ++A) {
    for (unsigned B = 0; B < KR; ++B) {
      double Sim = std::min(RowSum[static_cast<size_t>(A) * KR + B],
                            ColSum[static_cast<size_t>(A) * KR + B]);
      double DiagPenalty =
          1e-4 * std::abs(static_cast<double>(A) / KL -
                          static_cast<double>(B) / KR);
      double MatchVal = (Sim > 0.0) ? (Sim - DiagPenalty) : -1e-9;

      double Best = DP[static_cast<size_t>(A) * Stride + (B + 1)];
      uint8_t Dir = 1; // skip L tile A
      double SkipR = DP[static_cast<size_t>(A + 1) * Stride + B];
      if (SkipR > Best) {
        Best = SkipR;
        Dir = 2; // skip R tile B
      }
      double Match = DP[static_cast<size_t>(A) * Stride + B] + MatchVal;
      if (Match > Best) {
        Best = Match;
        Dir = 3; // align (A, B)
      }
      DP[static_cast<size_t>(A + 1) * Stride + (B + 1)] = Best;
      Back[static_cast<size_t>(A + 1) * Stride + (B + 1)] = Dir;
    }
  }

  std::vector<std::pair<unsigned, unsigned>> AlignedTiles;
  {
    unsigned A = KL, B = KR;
    while (A > 0 && B > 0) {
      uint8_t Dir = Back[static_cast<size_t>(A) * Stride + B];
      if (Dir == 3) {
        double Sim = std::min(RowSum[static_cast<size_t>(A - 1) * KR + (B - 1)],
                              ColSum[static_cast<size_t>(A - 1) * KR + (B - 1)]);
        if (Sim > 0.0)
          AlignedTiles.push_back({A - 1, B - 1});
        --A;
        --B;
      } else if (Dir == 1) {
        --A;
      } else {
        --B;
      }
    }
    std::reverse(AlignedTiles.begin(), AlignedTiles.end());
  }

  if (AlignedTiles.empty()) {
    Res.Sol = deriveFullSolution(Inst, {}, Cfg);
    return Res;
  }

  // Coalesce consecutive aligned micro-tiles into contiguous convex windows.
  struct Window {
    unsigned TileL0, TileL1, TileR0, TileR1;
    unsigned PosL0, PosL1, PosR0, PosR1;
  };
  auto countCandsInTileBox = [&](unsigned TL0, unsigned TL1, unsigned TR0,
                                 unsigned TR1) -> unsigned {
    unsigned Sum = 0;
    for (unsigned A = TL0; A <= TL1; ++A)
      for (unsigned B = TR0; B <= TR1; ++B)
        Sum += TileCandCnt[static_cast<size_t>(A) * KR + B];
    return Sum;
  };

  const unsigned MaxAsymLen = 4 * WinMaxInsts;
  std::vector<Window> Windows;
  Window Cur{AlignedTiles[0].first,
             AlignedTiles[0].first,
             AlignedTiles[0].second,
             AlignedTiles[0].second,
             TilesL[AlignedTiles[0].first].Start,
             TilesL[AlignedTiles[0].first].End,
             TilesR[AlignedTiles[0].second].Start,
             TilesR[AlignedTiles[0].second].End};
  for (size_t I = 1; I < AlignedTiles.size(); ++I) {
    unsigned NA = AlignedTiles[I].first;
    unsigned NB = AlignedTiles[I].second;
    unsigned NewPosL1 = TilesL[NA].End;
    unsigned NewPosR1 = TilesR[NB].End;
    unsigned GapL = TilesL[NA].Start - Cur.PosL1 - 1;
    unsigned GapR = TilesR[NB].Start - Cur.PosR1 - 1;
    unsigned NewLenL = NewPosL1 - Cur.PosL0 + 1;
    unsigned NewLenR = NewPosR1 - Cur.PosR0 + 1;

    bool PrevEndedNS =
        (TilesL[Cur.TileL1].EndsAtNonSpec && TilesR[Cur.TileR1].EndsAtNonSpec &&
         std::max(Cur.PosL1 - Cur.PosL0 + 1, Cur.PosR1 - Cur.PosR0 + 1) >=
             WinMaxInsts / 2);

    bool CanMerge =
        !PrevEndedNS && GapL <= TileSize && GapR <= TileSize &&
        std::min(NewLenL, NewLenR) <= WinMaxInsts &&
        std::max(NewLenL, NewLenR) <= MaxAsymLen &&
        countCandsInTileBox(Cur.TileL0, NA, Cur.TileR0, NB) <= WinMaxCands;
    if (CanMerge) {
      Cur.TileL1 = NA;
      Cur.TileR1 = NB;
      Cur.PosL1 = NewPosL1;
      Cur.PosR1 = NewPosR1;
    } else {
      Windows.push_back(Cur);
      Cur = {NA,
             NA,
             NB,
             NB,
             TilesL[NA].Start,
             TilesL[NA].End,
             TilesR[NB].Start,
             TilesR[NB].End};
    }
  }
  Windows.push_back(Cur);

  // Expand each window into adjacent unused tile gaps while preserving strict
  // disjointness & monotonicity so asymmetric blocks do not drop scattered
  // matches on the larger side.
  for (size_t I = 0; I < Windows.size(); ++I) {
    unsigned MinTL = (I == 0) ? 0u : (Windows[I - 1].TileL1 + 1);
    unsigned MaxTL =
        (I + 1 == Windows.size())
            ? (KL - 1)
            : (Windows[I].TileL1 +
               (Windows[I + 1].TileL0 - Windows[I].TileL1 - 1) / 2);
    unsigned MinTR = (I == 0) ? 0u : (Windows[I - 1].TileR1 + 1);
    unsigned MaxTR =
        (I + 1 == Windows.size())
            ? (KR - 1)
            : (Windows[I].TileR1 +
               (Windows[I + 1].TileR0 - Windows[I].TileR1 - 1) / 2);

    auto tryExpandL = [&](unsigned NewTL0, unsigned NewTL1) -> bool {
      unsigned LenL = TilesL[NewTL1].End - TilesL[NewTL0].Start + 1;
      if (LenL > MaxAsymLen)
        return false;
      if (countCandsInTileBox(NewTL0, NewTL1, Windows[I].TileR0,
                              Windows[I].TileR1) > WinMaxCands)
        return false;
      Windows[I].TileL0 = NewTL0;
      Windows[I].TileL1 = NewTL1;
      Windows[I].PosL0 = TilesL[NewTL0].Start;
      Windows[I].PosL1 = TilesL[NewTL1].End;
      return true;
    };
    auto tryExpandR = [&](unsigned NewTR0, unsigned NewTR1) -> bool {
      unsigned LenR = TilesR[NewTR1].End - TilesR[NewTR0].Start + 1;
      if (LenR > MaxAsymLen)
        return false;
      if (countCandsInTileBox(Windows[I].TileL0, Windows[I].TileL1, NewTR0,
                              NewTR1) > WinMaxCands)
        return false;
      Windows[I].TileR0 = NewTR0;
      Windows[I].TileR1 = NewTR1;
      Windows[I].PosR0 = TilesR[NewTR0].Start;
      Windows[I].PosR1 = TilesR[NewTR1].End;
      return true;
    };

    bool Grew = true;
    while (Grew) {
      Grew = false;
      if (Windows[I].TileL0 > MinTL &&
          tryExpandL(Windows[I].TileL0 - 1, Windows[I].TileL1))
        Grew = true;
      if (Windows[I].TileL1 < MaxTL &&
          tryExpandL(Windows[I].TileL0, Windows[I].TileL1 + 1))
        Grew = true;
      if (Windows[I].TileR0 > MinTR &&
          tryExpandR(Windows[I].TileR0 - 1, Windows[I].TileR1))
        Grew = true;
      if (Windows[I].TileR1 < MaxTR &&
          tryExpandR(Windows[I].TileR0, Windows[I].TileR1 + 1))
        Grew = true;
    }
  }

  std::vector<std::vector<unsigned>> OutEdgesL(NL), OutEdgesR(NR);
  for (const auto &E : Inst.EdgesL)
    if (E.first < NL && E.second < NL)
      OutEdgesL[E.first].push_back(E.second);
  for (const auto &E : Inst.EdgesR)
    if (E.first < NR && E.second < NR)
      OutEdgesR[E.first].push_back(E.second);

  std::vector<unsigned> ExitSelects;
  for (unsigned S = 0; S < NumS; ++S)
    if (Inst.Selects[S].IsExit && Inst.Selects[S].ProdU >= 0 &&
        Inst.Selects[S].ProdV >= 0)
      ExitSelects.push_back(S);

  std::unordered_set<uint64_t> MergedPairs;
  std::vector<uint8_t> PaidSelects(NumS, 0);
  std::vector<unsigned> AllChosen;

  std::vector<int> GlobalToLocalL(NL, -1), GlobalToLocalR(NR, -1);
  std::vector<int> GlobalToLocalSel(NumS, -1);

  FullILPConfig SubCfg = Cfg;
  SubCfg.MaxMipNodes = WinMaxNodes;

  Res.NumWindows = static_cast<unsigned>(Windows.size());
  for (const auto &W : Windows) {
    const unsigned SubNL = W.PosL1 - W.PosL0 + 1;
    const unsigned SubNR = W.PosR1 - W.PosR0 + 1;

    Stage1Instance SubInst;
    SubInst.Fn = Inst.Fn;
    SubInst.NL = SubNL;
    SubInst.NR = SubNR;
    SubInst.NonSpecL.assign(SubNL, 0);
    SubInst.NonSpecR.assign(SubNR, 0);
    SubInst.GuardScoresL.assign(SubNL, 0);
    SubInst.GuardScoresR.assign(SubNR, 0);

    for (unsigned LU = 0; LU < SubNL; ++LU) {
      unsigned U = OrdL[W.PosL0 + LU];
      GlobalToLocalL[U] = static_cast<int>(LU);
      if (U < Inst.NonSpecL.size())
        SubInst.NonSpecL[LU] = Inst.NonSpecL[U];
      if (U < Inst.GuardScoresL.size())
        SubInst.GuardScoresL[LU] = Inst.GuardScoresL[U];
    }
    for (unsigned RV = 0; RV < SubNR; ++RV) {
      unsigned V = OrdR[W.PosR0 + RV];
      GlobalToLocalR[V] = static_cast<int>(RV);
      if (V < Inst.NonSpecR.size())
        SubInst.NonSpecR[RV] = Inst.NonSpecR[V];
      if (V < Inst.GuardScoresR.size())
        SubInst.GuardScoresR[RV] = Inst.GuardScoresR[V];
    }

    for (unsigned LU = 0; LU < SubNL; ++LU) {
      unsigned U = OrdL[W.PosL0 + LU];
      for (unsigned Dst : OutEdgesL[U]) {
        int LDst = GlobalToLocalL[Dst];
        if (LDst >= 0)
          SubInst.EdgesL.push_back({LU, static_cast<unsigned>(LDst)});
      }
    }
    for (unsigned RV = 0; RV < SubNR; ++RV) {
      unsigned V = OrdR[W.PosR0 + RV];
      for (unsigned Dst : OutEdgesR[V]) {
        int RDst = GlobalToLocalR[Dst];
        if (RDst >= 0)
          SubInst.EdgesR.push_back({RV, static_cast<unsigned>(RDst)});
      }
    }

    std::vector<unsigned> LocalToGlobalCand;
    std::vector<unsigned> LocalToGlobalSel;
    auto getOrAddLocalSel = [&](unsigned GS) -> unsigned {
      if (GlobalToLocalSel[GS] >= 0)
        return static_cast<unsigned>(GlobalToLocalSel[GS]);
      const auto &OrigS = Inst.Selects[GS];
      Stage1Select LS;
      LS.Sigma = OrigS.Sigma;
      if (OrigS.ProdU >= 0 && OrigS.ProdV >= 0) {
        int LPU = GlobalToLocalL[static_cast<unsigned>(OrigS.ProdU)];
        int RPV = GlobalToLocalR[static_cast<unsigned>(OrigS.ProdV)];
        if (LPU >= 0 && RPV >= 0) {
          LS.ProdU = LPU;
          LS.ProdV = RPV;
          LS.IsExit = OrigS.IsExit;
        } else {
          LS.ProdU = -1;
          LS.ProdV = -1;
          LS.IsExit = false;
        }
      }
      unsigned Idx = static_cast<unsigned>(SubInst.Selects.size());
      SubInst.Selects.push_back(LS);
      LocalToGlobalSel.push_back(GS);
      GlobalToLocalSel[GS] = static_cast<int>(Idx);
      return Idx;
    };

    for (unsigned LU = 0; LU < SubNL; ++LU) {
      unsigned U = OrdL[W.PosL0 + LU];
      for (unsigned GM : UToCands[U]) {
        const auto &GC = Inst.Cands[GM];
        int RV = GlobalToLocalR[GC.V];
        if (RV < 0)
          continue;
        Stage1Cand LC;
        LC.U = LU;
        LC.V = static_cast<unsigned>(RV);
        LC.O = GC.O;
        LC.B = GC.B;
        for (unsigned GS : GC.Reqs) {
          if (PaidSelects[GS])
            continue;
          const auto &OrigS = Inst.Selects[GS];
          if (OrigS.ProdU >= 0 && OrigS.ProdV >= 0 &&
              MergedPairs.count(packPair(static_cast<unsigned>(OrigS.ProdU),
                                         static_cast<unsigned>(OrigS.ProdV))))
            continue;
          LC.Reqs.push_back(getOrAddLocalSel(GS));
        }
        SubInst.Cands.push_back(std::move(LC));
        LocalToGlobalCand.push_back(GM);
      }
    }

    for (unsigned GS : ExitSelects) {
      if (PaidSelects[GS])
        continue;
      const auto &OrigS = Inst.Selects[GS];
      if (GlobalToLocalL[static_cast<unsigned>(OrigS.ProdU)] >= 0 &&
          GlobalToLocalR[static_cast<unsigned>(OrigS.ProdV)] >= 0)
        getOrAddLocalSel(GS);
    }

    if (!SubInst.Cands.empty()) {
      const unsigned SubNumC = static_cast<unsigned>(SubInst.Cands.size());
      std::vector<std::vector<unsigned>> SubUToC(SubNL), SubVToC(SubNR);
      std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>>
          SubPairToC;
      for (unsigned LM = 0; LM < SubNumC; ++LM) {
        unsigned LU = SubInst.Cands[LM].U, RV = SubInst.Cands[LM].V;
        SubUToC[LU].push_back(LM);
        SubVToC[RV].push_back(LM);
        SubPairToC[{LU, RV}].push_back(LM);
      }
      TighteningInfo SubTight =
          computeTighteningInfo(SubInst, SubUToC, SubVToC);
      Stage1OldRes SubR = solveStage1OldILP(SubInst, SubUToC, SubVToC,
                                            SubPairToC, SubTight, SubCfg,
                                            WinMaxLpIters, T0);
      Res.MipNodes += SubR.MipNodes;
      Res.LpIters += SubR.LpIters;
      if (SubR.Optimal)
        Res.OptWindows++;
      if (SubR.Sol.Valid) {
        for (unsigned LM : SubR.Sol.ChosenCands) {
          unsigned GM = LocalToGlobalCand[LM];
          AllChosen.push_back(GM);
          MergedPairs.insert(packPair(Inst.Cands[GM].U, Inst.Cands[GM].V));
        }
        for (unsigned LS = 0; LS < SubR.Sol.Y.size(); ++LS) {
          if (SubR.Sol.Y[LS])
            PaidSelects[LocalToGlobalSel[LS]] = 1;
        }
      }
    }

    for (unsigned LU = 0; LU < SubNL; ++LU)
      GlobalToLocalL[OrdL[W.PosL0 + LU]] = -1;
    for (unsigned RV = 0; RV < SubNR; ++RV)
      GlobalToLocalR[OrdR[W.PosR0 + RV]] = -1;
    for (unsigned GS : LocalToGlobalSel)
      GlobalToLocalSel[GS] = -1;
  }

  Res.Sol = deriveFullSolution(Inst, AllChosen, Cfg);
  return Res;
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

  auto emitAudit = [&](const FullILPResult &R, unsigned NonSpecCnt,
                       double Step1ObjVal, unsigned MNodesVal = 0, unsigned CutRoundsVal = 0, unsigned TotCycsVal = 0) -> FullILPResult {
    if (Cfg.AuditStats || Cfg.CaptureAuditOnly) {
      std::string Buf;
      llvm::raw_string_ostream OS(Buf);
      OS << "ILP_AUDIT fn=" << Inst.Fn
         << " NL=" << Inst.NL << " NR=" << Inst.NR
         << " C=" << Inst.Cands.size() << " S=" << Inst.Selects.size()
         << " status=" << R.Status
         << " keff_full=" << NonSpecCnt
         << " keff=0 stage2=0"
         << " step1_obj=" << llvm::format("%.4f", Step1ObjVal)
         << " obj=" << llvm::format("%.4f", R.ObjFull)
         << " h=" << R.PlanH
         << " n1=" << R.Num1Way
         << " n2=" << R.Num2Way
         << " nodes=" << R.MipNodes
         << " lp=" << R.LpIters
         << " mnodes=" << MNodesVal
         << " cuts=" << CutRoundsVal << "/" << TotCycsVal
         << " ms=" << llvm::format("%.3f", R.SolveMs) << "\n";
      OS.flush();
      FullILPResult Out = R;
      Out.AuditLine = std::move(Buf);
      if (Cfg.AuditStats && !Cfg.CaptureAuditOnly)
        llvm::errs() << Out.AuditLine;
      return Out;
    }
    return R;
  };

  if (NumC == 0) {
    DerivedSolution EmptyDer = deriveFullSolution(Inst, {}, Cfg);
    return emitAudit(makeResultFromDerived(Inst, EmptyDer, "EMPTY",
                                           /*Certified=*/true,
                                           /*UsedChunking=*/false, "none",
                                           EmptyDer.ObjFull2Way, 0, 0, T0),
                     0, EmptyDer.ObjFull2Way);
  }

#ifndef DARM_HAVE_HIGHS
  (void)CompatPairCount;
  DerivedSolution EmptyDer = deriveFullSolution(Inst, {}, Cfg);
  return emitAudit(makeResultFromDerived(Inst, EmptyDer, "NoHiGHS",
                                         /*Certified=*/false,
                                         /*UsedChunking=*/false, "no_highs",
                                         EmptyDer.ObjFull2Way, 0, 0, T0),
                   0, EmptyDer.ObjFull2Way);
#else
  const unsigned NL = Inst.NL, NR = Inst.NR;

  unsigned TotalNonSpec = 0;
  for (unsigned U = 0; U < NL; ++U)
    if (U < Inst.NonSpecL.size() && Inst.NonSpecL[U])
      TotalNonSpec++;
  for (unsigned V = 0; V < NR; ++V)
    if (V < Inst.NonSpecR.size() && Inst.NonSpecR[V])
      TotalNonSpec++;

  // Large-block path: anchor-aligned segmented sequential exact MILP.
  if (CompatPairCount > Cfg.ChunkCandThresh || NumC > Cfg.ChunkCandThresh ||
      std::max(NL, NR) > Cfg.ChunkMaxN) {
    ChunkMILPRes CR = solveStage1ChunkedMILP(Inst, Cfg, T0);
    if (!CR.Sol.Valid)
      CR.Sol = deriveFullSolution(Inst, {}, Cfg);
    std::string St = "ChunkMILP(" + std::to_string(CR.OptWindows) + "/" +
                     std::to_string(CR.NumWindows) + ")";
    return emitAudit(makeResultFromDerived(
                         Inst, CR.Sol, St, /*Certified=*/false,
                         /*UsedChunking=*/true, "none", CR.Sol.ObjFull2Way,
                         CR.MipNodes, CR.LpIters, T0),
                     TotalNonSpec, CR.Sol.ObjFull2Way);
  }

  // Small/medium-block path: global exact acyclic matching MILP (x, y) with
  // lazy cycle cuts, symmetry breaking, and deterministic LP iteration cap.
  std::vector<std::vector<unsigned>> UToCands(NL), VToCands(NR);
  std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>> PairToCands;
  for (unsigned M = 0; M < NumC; ++M) {
    unsigned U = Inst.Cands[M].U, V = Inst.Cands[M].V;
    UToCands[U].push_back(M);
    VToCands[V].push_back(M);
    PairToCands[{U, V}].push_back(M);
  }

  TighteningInfo Tight = computeTighteningInfo(Inst, UToCands, VToCands);

  const int64_t EffMaxLpIters = [&]() -> int64_t {
    if (Cfg.MaxLpIters <= 0)
      return 0;
    const int64_t Size = std::max<int64_t>(100, static_cast<int64_t>(NL + NR));
    int64_t Scaled = (Cfg.MaxLpIters * 100) / Size;
    return std::max<int64_t>(8000, std::min(Cfg.MaxLpIters, Scaled));
  }();

  Stage1OldRes OldR = solveStage1OldILP(Inst, UToCands, VToCands, PairToCands,
                                        Tight, Cfg, EffMaxLpIters, T0);

  if (OldR.Sol.Valid && OldR.Sol.FeasibleHmax) {
    std::string St = OldR.Optimal
                         ? (OldR.UsedTopo ? "Optimal+TOPO" : "Optimal")
                         : ("Limit(" + OldR.LimitHit + ")");
    return emitAudit(makeResultFromDerived(
                         Inst, OldR.Sol, St, OldR.Optimal,
                         /*UsedChunking=*/false, OldR.LimitHit,
                         OldR.DualBound + Kappa0, OldR.MipNodes, OldR.LpIters,
                         T0),
                     TotalNonSpec, OldR.Sol.ObjFull2Way, OldR.MatchableNodes,
                     OldR.CutRounds, OldR.TotalCyclesCut);
  }

  // Fallback to segmented sequential MILP if global MILP failed to obtain a
  // feasible solution within budget or exceeded Hmax.
  ChunkMILPRes CR = solveStage1ChunkedMILP(Inst, Cfg, T0);
  if (!CR.Sol.Valid)
    CR.Sol = deriveFullSolution(Inst, {}, Cfg);
  std::string FbReason = OldR.LimitHit;
  if (FbReason == "none") {
    if (OldR.Infeasible)
      FbReason = "infeasible";
    else if (OldR.Sol.Valid && !OldR.Sol.FeasibleHmax)
      FbReason = "hmax";
  }
  std::string St = "ChunkFallback(" + FbReason + "," +
                   std::to_string(CR.OptWindows) + "/" +
                   std::to_string(CR.NumWindows) + ")";
  return emitAudit(makeResultFromDerived(
                       Inst, CR.Sol, St, /*Certified=*/false,
                       /*UsedChunking=*/true, FbReason, OldR.DualBound + Kappa0,
                       OldR.MipNodes + CR.MipNodes, OldR.LpIters + CR.LpIters,
                       T0),
                   TotalNonSpec, CR.Sol.ObjFull2Way, OldR.MatchableNodes,
                   OldR.CutRounds, OldR.TotalCyclesCut);
#endif
}

FullILPResult FullILPStage1Solver::solve(const Stage1Instance &Inst,
                                         unsigned CompatPairCount,
                                         const FullILPConfig &Cfg) const {
  return solveFullILP2Way(Inst, CompatPairCount, Cfg);
}

} // namespace darm_stage1
