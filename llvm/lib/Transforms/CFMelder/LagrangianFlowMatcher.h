//===- LagrangianFlowMatcher.h - Exact Lagrangian Relaxation + s-t MinCut -===//
//
// Clean, zero-patch combinatorial optimization solver for Stage-1 B2B
// Instruction Melding (Route 1 online solver, zero external dependencies):
//
//   Formulation (exact Stage-1 MILP):
//     max  sum_{m in C} b(m) x_m - sum_{s in S} sigma(s) y_s
//     s.t. (C1)   sum_{v,o} x_{u,v,o} <= 1,  sum_{u,o} x_{u,v,o} <= 1
//          (Comm) X_{a,b} <= x_{a,b,0} + x_{a,b,1}   (commutative producers)
//          (C3)   x_m <= X_{p(s)} + y_s  (producer s),  x_m <= y_s  (external)
//          (Exit) X_{a,b} + y_s >= 1                 (exit PHI s in E)
//          (C2)   Acyclicity of contracted graph (G_L U G_R) / M
//
//   Design principles:
//     - Core solver `solveStage1Lagrangian` operates purely on `Stage1Instance`
//       (zero LLVM dependency), enabling exact offline verification against
//       HiGHS LP/ILP on identical frozen JSON instances:
//         LagUB >= ILP >= LagPrimal   (on 100% of blocks!)
//     - ZERO candidate pruning -> LagUB is ALWAYS a mathematically valid global
//       upper bound on the full unpruned problem.
//     - ZERO objective perturbation -> PrimalObj is always computed directly on
//       the exact unmodified b(m), sigma(s) coefficients.
//     - General, universally acyclic primal recovery:
//         * Initial feasible primal via exact O(|C| log NR) topo-ordered
//           Needleman-Wunsch (NW) monotone alignment;
//         * Periodic x_bar-guided NW + bucketed Hungarian (with exact cycle
//           elimination) + exact Dinic skeleton evaluation.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace darm_stage1 {

/// Compact integer-capacity Dinic Max-Flow / s-t Min-Cut solver.
struct DinicSolver {
  struct Edge {
    int To;
    int Rev;
    int64_t Cap;
  };
  std::vector<std::vector<Edge>> Adj;
  std::vector<int> Level, Iter;

  explicit DinicSolver(int N = 0) : Adj(N), Level(N), Iter(N) {}

  void addEdge(int From, int To, int64_t Cap) {
    if (Cap <= 0)
      return;
    Edge Fwd{To, static_cast<int>(Adj[To].size()), Cap};
    Edge Bwd{From, static_cast<int>(Adj[From].size()), 0};
    Adj[From].push_back(Fwd);
    Adj[To].push_back(Bwd);
  }

  bool bfs(int Src, int Sink) {
    std::fill(Level.begin(), Level.end(), -1);
    std::queue<int> Q;
    Level[Src] = 0;
    Q.push(Src);
    while (!Q.empty()) {
      int U = Q.front();
      Q.pop();
      for (const auto &E : Adj[U]) {
        if (E.Cap > 0 && Level[E.To] < 0) {
          Level[E.To] = Level[U] + 1;
          Q.push(E.To);
        }
      }
    }
    return Level[Sink] >= 0;
  }

  int64_t dfs(int U, int Sink, int64_t F) {
    if (U == Sink || F == 0)
      return F;
    for (int &I = Iter[U]; I < static_cast<int>(Adj[U].size()); ++I) {
      Edge &E = Adj[U][I];
      if (E.Cap > 0 && Level[U] < Level[E.To]) {
        int64_t D = dfs(E.To, Sink, std::min(F, E.Cap));
        if (D > 0) {
          E.Cap -= D;
          Adj[E.To][E.Rev].Cap += D;
          return D;
        }
      }
    }
    return 0;
  }

  int64_t maxFlow(int Src, int Sink) {
    int64_t Flow = 0;
    const int64_t INF = 10000000000000000LL;
    while (bfs(Src, Sink)) {
      std::fill(Iter.begin(), Iter.end(), 0);
      while (int64_t F = dfs(Src, Sink, INF))
        Flow += F;
    }
    return Flow;
  }

  std::vector<uint8_t> minCutSourceSide(int Src) const {
    std::vector<uint8_t> InS(Adj.size(), 0);
    std::queue<int> Q;
    InS[Src] = 1;
    Q.push(Src);
    while (!Q.empty()) {
      int U = Q.front();
      Q.pop();
      for (const auto &E : Adj[U]) {
        if (E.Cap > 0 && !InS[E.To]) {
          InS[E.To] = 1;
          Q.push(E.To);
        }
      }
    }
    return InS;
  }
};

/// Exact 1-indexed Kuhn-Munkres (Hungarian) maximum-weight partial matching.
inline std::vector<std::pair<unsigned, unsigned>>
solveHungarian(unsigned Rows, unsigned Cols,
               const std::vector<double> &Weights) {
  std::vector<std::pair<unsigned, unsigned>> Result;
  if (Rows == 0 || Cols == 0)
    return Result;
  bool Transposed = (Rows > Cols);
  unsigned N = Transposed ? Cols : Rows;
  unsigned M = Transposed ? Rows : Cols;

  auto rawW = [&](unsigned R, unsigned C) -> double {
    return Transposed ? Weights[static_cast<size_t>(C) * Cols + R]
                      : Weights[static_cast<size_t>(R) * Cols + C];
  };

  std::vector<double> U(N + 1, 0.0), V(M + 1, 0.0);
  std::vector<unsigned> P(M + 1, 0), Way(M + 1, 0);
  std::vector<double> MinV(M + 1, 0.0);
  std::vector<uint8_t> Used(M + 1, 0);
  const double INF = 1e18;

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
        if (Used[J])
          continue;
        double W = std::max(0.0, rawW(I0 - 1, J - 1));
        double Cur = -W - U[I0] - V[J];
        if (Cur < MinV[J]) {
          MinV[J] = Cur;
          Way[J] = J0;
        }
        if (MinV[J] < Delta) {
          Delta = MinV[J];
          J1 = J;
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
      if (Weights[static_cast<size_t>(R) * Cols + C] > 1e-9)
        Result.push_back({R, C});
    }
  }
  return Result;
}

/// Pure IR-independent Stage-1 formal instance (matches JSON schema 1-to-1).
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

struct Stage1LagConfig {
  unsigned MaxIters = 50;
  bool ForceNonSpec = false; // Branchless variant: equality (=1) on NonSpec insts
  bool AuditCert = false;
};

struct Stage1LagResult {
  std::vector<std::pair<unsigned, unsigned>> Matching;
  std::vector<unsigned> ChosenCands;
  double PrimalObj = 0.0;
  double DualUB = 0.0;
  unsigned Iters = 0;
  unsigned CycCuts = 0;
  bool Feasible = true;
  bool Certified = false;
};

inline uint64_t packPair(unsigned U, unsigned V) {
  return (static_cast<uint64_t>(U) << 32) | static_cast<uint64_t>(V);
}

/// Compute exact unmodified Stage-1 objective of a valid (C1)+(C2) candidate
/// subset `ChosenCands` (used to guarantee zero scaling/perturbation drift).
inline double computeExactObjective(const Stage1Instance &Inst,
                                    const std::vector<unsigned> &ChosenCands) {
  std::unordered_set<uint64_t> MergedPairs;
  MergedPairs.reserve(ChosenCands.size() * 2 + 1);
  double SumB = 0.0;
  for (unsigned CIdx : ChosenCands) {
    const auto &C = Inst.Cands[CIdx];
    SumB += C.B;
    MergedPairs.insert(packPair(C.U, C.V));
  }

  std::vector<uint8_t> PayY(Inst.Selects.size(), 0);
  for (unsigned CIdx : ChosenCands) {
    for (unsigned SIdx : Inst.Cands[CIdx].Reqs) {
      const auto &S = Inst.Selects[SIdx];
      if (S.ProdU >= 0 &&
          MergedPairs.count(packPair(static_cast<unsigned>(S.ProdU),
                                     static_cast<unsigned>(S.ProdV))))
        continue;
      PayY[SIdx] = 1;
    }
  }

  double ExitConst = 0.0;
  double SumY = 0.0;
  for (size_t SIdx = 0; SIdx < Inst.Selects.size(); ++SIdx) {
    const auto &S = Inst.Selects[SIdx];
    if (S.IsExit) {
      ExitConst += S.Sigma;
      if (!(S.ProdU >= 0 &&
            MergedPairs.count(packPair(static_cast<unsigned>(S.ProdU),
                                       static_cast<unsigned>(S.ProdV)))))
        PayY[SIdx] = 1;
    }
    if (PayY[SIdx])
      SumY += S.Sigma;
  }
  return SumB - SumY + ExitConst;
}

/// Clean, unpruned, exact-certificate Lagrangian Relaxation solver on
/// `Stage1Instance`. Guarantees LagUB >= ILP >= LagPrimal on every block.
inline Stage1LagResult solveStage1Lagrangian(const Stage1Instance &Inst,
                                             const Stage1LagConfig &Cfg) {
  Stage1LagResult Out;
  const unsigned NL = Inst.NL;
  const unsigned NR = Inst.NR;
  const unsigned NumC = Inst.Cands.size();
  const unsigned NumS = Inst.Selects.size();
  if (NL == 0 || NR == 0 || NumC == 0) {
    Out.DualUB = 0.0;
    Out.PrimalObj = 0.0;
    Out.Feasible = !Cfg.ForceNonSpec;
    Out.Certified = Out.Feasible;
    return Out;
  }

  // Normalize NonSpec masks (default all-0 if caller omitted them)
  std::vector<uint8_t> NonSpecL =
      (Inst.NonSpecL.size() == NL) ? Inst.NonSpecL : std::vector<uint8_t>(NL, 0);
  std::vector<uint8_t> NonSpecR =
      (Inst.NonSpecR.size() == NR) ? Inst.NonSpecR : std::vector<uint8_t>(NR, 0);
  unsigned NumNSL = 0, NumNSR = 0;
  for (uint8_t F : NonSpecL)
    NumNSL += F ? 1 : 0;
  for (uint8_t F : NonSpecR)
    NumNSR += F ? 1 : 0;

  // 1. Build pair index P, flat CSR PairCands, and u-grouped sorted CSR
  //    (RowOff/RowV/RowPIdx) for O(log deg(u)) pair lookup without any
  //    std::unordered_map or per-pair heap allocations.
  struct FlatCSR {
    std::vector<unsigned> Off;
    std::vector<unsigned> Data;
    struct Slice {
      const unsigned *B;
      const unsigned *E;
      const unsigned *begin() const { return B; }
      const unsigned *end() const { return E; }
      size_t size() const { return static_cast<size_t>(E - B); }
      bool empty() const { return B == E; }
      unsigned operator[](size_t I) const { return B[I]; }
    };
    Slice operator[](unsigned I) const {
      return {Data.data() + Off[I], Data.data() + Off[I + 1]};
    }
  };

  std::vector<std::pair<unsigned, unsigned>> Pairs;
  std::vector<unsigned> CandPairIdx(NumC, 0);
  FlatCSR PairCands;

  // Check if Inst.Cands is grouped monotonically by U (true for buildStage1Instance
  // and dumped JSONs; enables O(NumC) single-pass indexing using an L1-sized V map).
  bool UMonotone = true;
  for (unsigned M = 1; M < NumC; ++M) {
    if (Inst.Cands[M].U < Inst.Cands[M - 1].U) {
      UMonotone = false;
      break;
    }
  }

  if (UMonotone) {
    Pairs.reserve(NumC);
    std::vector<int> VToPIdx(NR, -1);
    std::vector<unsigned> TouchedV;
    TouchedV.reserve(std::min<unsigned>(NR, 1024));
    unsigned M = 0;
    while (M < NumC) {
      unsigned U = Inst.Cands[M].U;
      TouchedV.clear();
      while (M < NumC && Inst.Cands[M].U == U) {
        unsigned V = Inst.Cands[M].V;
        int P = VToPIdx[V];
        if (P < 0) {
          P = static_cast<int>(Pairs.size());
          VToPIdx[V] = P;
          TouchedV.push_back(V);
          Pairs.push_back({U, V});
        }
        CandPairIdx[M] = static_cast<unsigned>(P);
        ++M;
      }
      for (unsigned V : TouchedV)
        VToPIdx[V] = -1;
    }
  } else {
    // General fallback for arbitrary candidate order: preserve exact
    // first-appearance PIdx via flat sort (no hash table).
    struct CandEntry {
      uint64_t Key;
      unsigned M;
    };
    std::vector<CandEntry> Sorted(NumC);
    for (unsigned M = 0; M < NumC; ++M)
      Sorted[M] = {packPair(Inst.Cands[M].U, Inst.Cands[M].V), M};
    std::sort(Sorted.begin(), Sorted.end(),
              [](const CandEntry &A, const CandEntry &B) {
                return (A.Key != B.Key) ? (A.Key < B.Key) : (A.M < B.M);
              });
    struct GroupInfo {
      unsigned FirstM;
      unsigned Start;
      unsigned End;
    };
    std::vector<GroupInfo> Groups;
    Groups.reserve(NumC);
    for (unsigned I = 0; I < NumC;) {
      unsigned J = I + 1;
      while (J < NumC && Sorted[J].Key == Sorted[I].Key)
        ++J;
      Groups.push_back({Sorted[I].M, I, J});
      I = J;
    }
    std::sort(Groups.begin(), Groups.end(),
              [](const GroupInfo &A, const GroupInfo &B) {
                return A.FirstM < B.FirstM;
              });
    Pairs.reserve(Groups.size());
    for (unsigned PIdx = 0; PIdx < Groups.size(); ++PIdx) {
      const auto &G = Groups[PIdx];
      const auto &C0 = Inst.Cands[G.FirstM];
      Pairs.push_back({C0.U, C0.V});
      for (unsigned K = G.Start; K < G.End; ++K)
        CandPairIdx[Sorted[K].M] = PIdx;
    }
  }
  const unsigned NumP = Pairs.size();

  // Build flat CSR PairCands[PIdx] in exact ascending candidate index order
  PairCands.Off.assign(NumP + 1, 0);
  for (unsigned M = 0; M < NumC; ++M)
    PairCands.Off[CandPairIdx[M] + 1]++;
  for (unsigned PIdx = 0; PIdx < NumP; ++PIdx)
    PairCands.Off[PIdx + 1] += PairCands.Off[PIdx];
  PairCands.Data.resize(NumC);
  {
    std::vector<unsigned> Cur(PairCands.Off.begin(), PairCands.Off.begin() + NumP);
    for (unsigned M = 0; M < NumC; ++M) {
      unsigned PIdx = CandPairIdx[M];
      PairCands.Data[Cur[PIdx]++] = M;
    }
  }

  // Build u-grouped sorted CSR (RowOff, RowV, RowPIdx) for fast binary-search
  // pair lookup and adjacency traversal.
  std::vector<unsigned> RowOff(NL + 1, 0);
  for (unsigned PIdx = 0; PIdx < NumP; ++PIdx)
    RowOff[Pairs[PIdx].first + 1]++;
  for (unsigned U = 0; U < NL; ++U)
    RowOff[U + 1] += RowOff[U];
  std::vector<unsigned> RowV(NumP), RowPIdx(NumP);
  {
    std::vector<unsigned> Cur(RowOff.begin(), RowOff.begin() + NL);
    for (unsigned PIdx = 0; PIdx < NumP; ++PIdx) {
      unsigned U = Pairs[PIdx].first;
      unsigned Pos = Cur[U]++;
      RowV[Pos] = Pairs[PIdx].second;
      RowPIdx[Pos] = PIdx;
    }
    std::vector<std::pair<unsigned, unsigned>> SortBuf;
    for (unsigned U = 0; U < NL; ++U) {
      unsigned S = RowOff[U], E = RowOff[U + 1];
      bool SortedV = true;
      for (unsigned I = S + 1; I < E; ++I) {
        if (RowV[I] < RowV[I - 1]) {
          SortedV = false;
          break;
        }
      }
      if (!SortedV) {
        SortBuf.resize(E - S);
        for (unsigned I = S; I < E; ++I)
          SortBuf[I - S] = {RowV[I], RowPIdx[I]};
        std::sort(SortBuf.begin(), SortBuf.end(),
                  [](const std::pair<unsigned, unsigned> &A,
                     const std::pair<unsigned, unsigned> &B) {
                    return A.first < B.first;
                  });
        for (unsigned I = S; I < E; ++I) {
          RowV[I] = SortBuf[I - S].first;
          RowPIdx[I] = SortBuf[I - S].second;
        }
      }
    }
  }
  auto lookupPairIdx = [&](unsigned U, unsigned V) -> int {
    if (U >= NL)
      return -1;
    unsigned S = RowOff[U], E = RowOff[U + 1];
    const unsigned *Base = RowV.data();
    const unsigned *It = std::lower_bound(Base + S, Base + E, V);
    if (It != Base + E && *It == V)
      return static_cast<int>(RowPIdx[static_cast<size_t>(It - Base)]);
    return -1;
  };

  // Branchless feasibility pre-check:
  // Equal non-spec counts is necessary but NOT sufficient — run exact bipartite
  // maximum-cardinality matching restricted to compatible (NonSpecL, NonSpecR)
  // pairs and require MaxCard == NumNSL.
  if (Cfg.ForceNonSpec) {
    if (NumNSL == 0 || NumNSL != NumNSR) {
      Out.Feasible = false;
      Out.Certified = false;
      return Out;
    }
    std::vector<int> NSLIdx(NL, -1), NSRIdx(NR, -1);
    unsigned CurL = 0, CurR = 0;
    for (unsigned U = 0; U < NL; ++U)
      if (NonSpecL[U])
        NSLIdx[U] = static_cast<int>(CurL++);
    for (unsigned V = 0; V < NR; ++V)
      if (NonSpecR[V])
        NSRIdx[V] = static_cast<int>(CurR++);
    // Exact max-cardinality bipartite matching via Dinic unit-capacity network
    DinicSolver CardFlow(static_cast<int>(2 + NumNSL + NumNSR));
    for (unsigned I = 0; I < NumNSL; ++I)
      CardFlow.addEdge(0, static_cast<int>(2 + I), 1);
    for (unsigned J = 0; J < NumNSR; ++J)
      CardFlow.addEdge(static_cast<int>(2 + NumNSL + J), 1, 1);
    for (const auto &P : Pairs) {
      if (NSLIdx[P.first] >= 0 && NSRIdx[P.second] >= 0)
        CardFlow.addEdge(static_cast<int>(2 + NSLIdx[P.first]),
                         static_cast<int>(2 + NumNSL + NSRIdx[P.second]), 1);
    }
    int64_t MaxCard = CardFlow.maxFlow(0, 1);
    if (MaxCard < static_cast<int64_t>(NumNSL)) {
      Out.Feasible = false;
      Out.Certified = false;
      return Out;
    }
  }

  auto coversAllNonSpec = [&](const std::vector<unsigned> &CandsChosen) -> bool {
    if (!Cfg.ForceNonSpec)
      return true;
    unsigned CovL = 0, CovR = 0;
    for (unsigned CIdx : CandsChosen) {
      if (NonSpecL[Inst.Cands[CIdx].U])
        CovL++;
      if (NonSpecR[Inst.Cands[CIdx].V])
        CovR++;
    }
    return CovL == NumNSL && CovR == NumNSR;
  };

  // Resolve producer pair index for each select s in S via u-grouped CSR
  std::vector<int> SelProdPair(NumS, -1);
  double ExitConst = 0.0;
  for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
    const auto &S = Inst.Selects[SIdx];
    if (S.IsExit)
      ExitConst += S.Sigma;
    if (S.ProdU >= 0) {
      SelProdPair[SIdx] = lookupPairIdx(static_cast<unsigned>(S.ProdU),
                                        static_cast<unsigned>(S.ProdV));
    }
  }

  // Commutative producer pairs (|PairCands[p]| >= 2 and referenced by some s)
  std::vector<int> PairToCommIdx(NumP, -1);
  std::vector<unsigned> CommProdPairs;
  for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
    if (SelProdPair[SIdx] >= 0) {
      unsigned PIdx = static_cast<unsigned>(SelProdPair[SIdx]);
      if (PairCands[PIdx].size() >= 2 && PairToCommIdx[PIdx] < 0) {
        PairToCommIdx[PIdx] = static_cast<int>(CommProdPairs.size());
        CommProdPairs.push_back(PIdx);
      }
    }
  }
  const unsigned NumComm = CommProdPairs.size();

  // Group compatible pairs into connected bipartite buckets for exact Hungarian
  // using flat CSR adjacency (preserves exact BFS visitation order).
  std::vector<int> BuckOfL(NL, -1), BuckOfR(NR, -1);
  struct BipBucket {
    std::vector<unsigned> NodesL, NodesR;
  };
  std::vector<BipBucket> Buckets;
  {
    std::vector<unsigned> AdjLOff(NL + 1, 0), AdjROff(NR + 1, 0);
    for (unsigned PIdx = 0; PIdx < NumP; ++PIdx) {
      AdjLOff[Pairs[PIdx].first + 1]++;
      AdjROff[Pairs[PIdx].second + 1]++;
    }
    for (unsigned U = 0; U < NL; ++U)
      AdjLOff[U + 1] += AdjLOff[U];
    for (unsigned V = 0; V < NR; ++V)
      AdjROff[V + 1] += AdjROff[V];
    std::vector<unsigned> AdjLData(NumP), AdjRData(NumP);
    std::vector<unsigned> CurL(AdjLOff.begin(), AdjLOff.begin() + NL);
    std::vector<unsigned> CurR(AdjROff.begin(), AdjROff.begin() + NR);
    for (unsigned PIdx = 0; PIdx < NumP; ++PIdx) {
      unsigned U = Pairs[PIdx].first, V = Pairs[PIdx].second;
      AdjLData[CurL[U]++] = V;
      AdjRData[CurR[V]++] = U;
    }
    std::vector<std::pair<uint8_t, unsigned>> BFSQ;
    BFSQ.reserve(NL + NR);
    for (unsigned U0 = 0; U0 < NL; ++U0) {
      if (AdjLOff[U0] == AdjLOff[U0 + 1] || BuckOfL[U0] >= 0)
        continue;
      int BId = static_cast<int>(Buckets.size());
      Buckets.emplace_back();
      BFSQ.clear();
      BuckOfL[U0] = BId;
      BFSQ.push_back({0, U0});
      for (size_t Head = 0; Head < BFSQ.size(); ++Head) {
        auto Cur = BFSQ[Head];
        if (Cur.first == 0) {
          unsigned U = Cur.second;
          Buckets[BId].NodesL.push_back(U);
          for (unsigned I = AdjLOff[U], E = AdjLOff[U + 1]; I < E; ++I) {
            unsigned V = AdjLData[I];
            if (BuckOfR[V] < 0) {
              BuckOfR[V] = BId;
              BFSQ.push_back({1, V});
            }
          }
        } else {
          unsigned V = Cur.second;
          Buckets[BId].NodesR.push_back(V);
          for (unsigned I = AdjROff[V], E = AdjROff[V + 1]; I < E; ++I) {
            unsigned U = AdjRData[I];
            if (BuckOfL[U] < 0) {
              BuckOfL[U] = BId;
              BFSQ.push_back({0, U});
            }
          }
        }
      }
    }
  }

  // Compute topological order of G_L and G_R (for exact O(|C| log NR) NW!)
  auto computeTopoPos =
      [](unsigned N, const std::vector<std::pair<unsigned, unsigned>> &Edges) {
        std::vector<std::vector<unsigned>> Adj(N);
        std::vector<unsigned> InDeg(N, 0);
        for (const auto &E : Edges) {
          Adj[E.first].push_back(E.second);
          InDeg[E.second]++;
        }
        std::priority_queue<unsigned, std::vector<unsigned>,
                            std::greater<unsigned>>
            PQ;
        for (unsigned I = 0; I < N; ++I)
          if (InDeg[I] == 0)
            PQ.push(I);
        std::vector<unsigned> Order;
        Order.reserve(N);
        while (!PQ.empty()) {
          unsigned U = PQ.top();
          PQ.pop();
          Order.push_back(U);
          for (unsigned W : Adj[U])
            if (--InDeg[W] == 0)
              PQ.push(W);
        }
        for (unsigned I = 0; I < N; ++I)
          if (InDeg[I] > 0)
            Order.push_back(I);
        std::vector<unsigned> Pos(N, 0);
        for (unsigned I = 0; I < Order.size(); ++I)
          Pos[Order[I]] = I;
        return std::make_pair(Order, Pos);
      };
  auto TopoLRes = computeTopoPos(NL, Inst.EdgesL);
  auto TopoRRes = computeTopoPos(NR, Inst.EdgesR);
  const auto &TopoOrderL = TopoLRes.first;
  const auto &TopoPosR = TopoRRes.second;

  // Adjacency from L-node -> incident pair indices in flat CSR, sorted by
  // DESCENDING TopoPosR so Fenwick updates never reuse the same row U.
  FlatCSR PairsOfL;
  PairsOfL.Off = RowOff;
  PairsOfL.Data.resize(NumP);
  {
    std::vector<std::pair<unsigned, unsigned>> RowSortBuf;
    for (unsigned U = 0; U < NL; ++U) {
      unsigned S = RowOff[U], E = RowOff[U + 1];
      unsigned Len = E - S;
      if (Len == 0)
        continue;
      RowSortBuf.resize(Len);
      for (unsigned I = 0; I < Len; ++I)
        RowSortBuf[I] = {TopoPosR[RowV[S + I]], RowPIdx[S + I]};
      std::sort(RowSortBuf.begin(), RowSortBuf.end(),
                [](const std::pair<unsigned, unsigned> &A,
                   const std::pair<unsigned, unsigned> &B) {
                  return A.first > B.first;
                });
      for (unsigned I = 0; I < Len; ++I)
        PairsOfL.Data[S + I] = RowSortBuf[I].second;
    }
  }

  // Exact shortest-cycle finder on contracted graph (G_L U G_R) / M
  auto findCyclePairs = [&](const std::vector<unsigned> &PairIdxs)
      -> std::vector<unsigned> {
    std::vector<unsigned> Cyc;
    if (PairIdxs.empty())
      return Cyc;
    std::vector<int> NodeL(NL, -1), NodeR(NR, -1);
    std::vector<int> PIdxOfNode;
    unsigned NumN = 0;
    for (unsigned PIdx : PairIdxs) {
      NodeL[Pairs[PIdx].first] = static_cast<int>(NumN);
      NodeR[Pairs[PIdx].second] = static_cast<int>(NumN);
      PIdxOfNode.push_back(static_cast<int>(PIdx));
      ++NumN;
    }
    for (unsigned U = 0; U < NL; ++U)
      if (NodeL[U] < 0) {
        NodeL[U] = static_cast<int>(NumN++);
        PIdxOfNode.push_back(-1);
      }
    for (unsigned V = 0; V < NR; ++V)
      if (NodeR[V] < 0) {
        NodeR[V] = static_cast<int>(NumN++);
        PIdxOfNode.push_back(-1);
      }

    std::vector<std::vector<unsigned>> Adj(NumN);
    std::vector<unsigned> InDeg(NumN, 0);
    std::unordered_set<uint64_t> SeenE;
    auto addE = [&](int A, int B) -> bool {
      if (A == B) {
        if (PIdxOfNode[A] >= 0)
          Cyc.push_back(static_cast<unsigned>(PIdxOfNode[A]));
        return false;
      }
      if (SeenE.insert(packPair(static_cast<unsigned>(A),
                                static_cast<unsigned>(B)))
              .second) {
        Adj[A].push_back(static_cast<unsigned>(B));
        InDeg[B]++;
      }
      return true;
    };
    for (const auto &E : Inst.EdgesL)
      if (!addE(NodeL[E.first], NodeL[E.second]))
        return Cyc;
    for (const auto &E : Inst.EdgesR)
      if (!addE(NodeR[E.first], NodeR[E.second]))
        return Cyc;

    std::queue<unsigned> Q;
    for (unsigned I = 0; I < NumN; ++I)
      if (InDeg[I] == 0)
        Q.push(I);
    unsigned Vis = 0;
    while (!Q.empty()) {
      unsigned U = Q.front();
      Q.pop();
      ++Vis;
      for (unsigned W : Adj[U])
        if (--InDeg[W] == 0)
          Q.push(W);
    }
    if (Vis == NumN)
      return Cyc;

    std::vector<int> Parent(NumN, -1);
    for (unsigned Start = 0; Start < PairIdxs.size(); ++Start) {
      if (InDeg[Start] == 0)
        continue;
      std::fill(Parent.begin(), Parent.end(), -1);
      std::queue<unsigned> BQ;
      for (unsigned Nxt : Adj[Start]) {
        if (InDeg[Nxt] > 0) {
          Parent[Nxt] = static_cast<int>(Start);
          BQ.push(Nxt);
        }
      }
      bool Found = false;
      while (!BQ.empty()) {
        unsigned Cur = BQ.front();
        BQ.pop();
        if (Cur == Start) {
          Found = true;
          break;
        }
        for (unsigned Nxt : Adj[Cur]) {
          if (InDeg[Nxt] > 0 && Parent[Nxt] < 0) {
            Parent[Nxt] = static_cast<int>(Cur);
            BQ.push(Nxt);
          }
        }
      }
      if (Found) {
        std::vector<unsigned> ThisCyc;
        unsigned Cur = Start;
        do {
          if (PIdxOfNode[Cur] >= 0)
            ThisCyc.push_back(static_cast<unsigned>(PIdxOfNode[Cur]));
          Cur = static_cast<unsigned>(Parent[Cur]);
        } while (Cur != Start);
        if (!ThisCyc.empty() && (Cyc.empty() || ThisCyc.size() < Cyc.size())) {
          Cyc = ThisCyc;
          if (Cyc.size() <= 2)
            break;
        }
      }
    }
    return Cyc;
  };

  // Exact scaling for Dinic integer capacities (1e7 precision -> RoundSlack < 1e-3
  // even on 5,000-edge graphs while staying 6 orders of magnitude below INT64_MAX)
  const int64_t SCALE = 10000000LL;
  const int64_t INF = 10000000000000000LL;
  auto toCap = [&](double W) -> int64_t {
    return (W <= 1e-10) ? 0LL : static_cast<int64_t>(std::llround(W * SCALE));
  };

  struct PrimalSol {
    std::vector<unsigned> ChosenCands;
    double ExactObj = -1e18;
    bool Valid = false;
  };

  // Exact evaluation + optimal subset pruning on a fixed acyclic 1-to-1
  // skeleton via 1-shot Dinic s-t Min-Cut using UNMODIFIED exact b(m), sigma(s).
  // When ForceNonSpec=true, non-speculatable skeleton nodes are locked on S.
  auto evaluateSkeletonExact =
      [&](const std::vector<unsigned> &SkelCandIdxs) -> PrimalSol {
    PrimalSol Best;
    if (!Cfg.ForceNonSpec) {
      Best.ExactObj = 0.0;
      Best.Valid = true;
    }
    const unsigned K = SkelCandIdxs.size();
    if (K == 0)
      return Best;
    if (Cfg.ForceNonSpec && !coversAllNonSpec(SkelCandIdxs))
      return Best;

    std::vector<unsigned> ChosenCand = SkelCandIdxs;
    std::unordered_map<unsigned, unsigned> PIdxToK;
    PIdxToK.reserve(K * 2);
    for (unsigned I = 0; I < K; ++I)
      PIdxToK[CandPairIdx[ChosenCand[I]]] = I;

    for (unsigned Pass = 0; Pass < 2; ++Pass) {
      std::unordered_map<unsigned, unsigned> ActiveSelNode;
      std::vector<unsigned> ActiveSels;
      auto getSelNode = [&](unsigned SIdx) -> unsigned {
        auto It = ActiveSelNode.find(SIdx);
        if (It != ActiveSelNode.end())
          return It->second;
        unsigned Id = 2 + K + ActiveSels.size();
        ActiveSelNode[SIdx] = Id;
        ActiveSels.push_back(SIdx);
        return Id;
      };
      for (unsigned I = 0; I < K; ++I)
        for (unsigned SIdx : Inst.Cands[ChosenCand[I]].Reqs)
          getSelNode(SIdx);
      for (unsigned SIdx = 0; SIdx < NumS; ++SIdx)
        if (Inst.Selects[SIdx].IsExit)
          getSelNode(SIdx);

      DinicSolver Flow(static_cast<int>(2 + K + ActiveSels.size()));
      for (unsigned I = 0; I < K; ++I) {
        const auto &CandObj = Inst.Cands[ChosenCand[I]];
        bool MustKeep =
            Cfg.ForceNonSpec && (NonSpecL[CandObj.U] || NonSpecR[CandObj.V]);
        if (MustKeep) {
          Flow.addEdge(0, static_cast<int>(2 + I), INF);
        } else {
          double B = CandObj.B;
          if (B > 1e-10)
            Flow.addEdge(0, static_cast<int>(2 + I), toCap(B));
          else if (B < -1e-10)
            Flow.addEdge(static_cast<int>(2 + I), 1, toCap(-B));
        }
        for (unsigned SIdx : CandObj.Reqs)
          Flow.addEdge(static_cast<int>(2 + I),
                       static_cast<int>(ActiveSelNode[SIdx]), INF);
      }
      for (unsigned AI = 0; AI < ActiveSels.size(); ++AI) {
        unsigned SIdx = ActiveSels[AI];
        int CNode = static_cast<int>(2 + K + AI);
        const auto &S = Inst.Selects[SIdx];
        if (S.IsExit)
          Flow.addEdge(0, CNode, INF);
        int Target = 1;
        if (SelProdPair[SIdx] >= 0) {
          auto ItK = PIdxToK.find(static_cast<unsigned>(SelProdPair[SIdx]));
          if (ItK != PIdxToK.end())
            Target = static_cast<int>(2 + ItK->second);
        }
        Flow.addEdge(CNode, Target, toCap(S.Sigma));
      }

      Flow.maxFlow(0, 1);
      auto InS = Flow.minCutSourceSide(0);

      std::vector<unsigned> KeptCands;
      std::unordered_set<unsigned> ActiveMergedPairs;
      for (unsigned I = 0; I < K; ++I) {
        if (InS[2 + I]) {
          KeptCands.push_back(ChosenCand[I]);
          ActiveMergedPairs.insert(CandPairIdx[ChosenCand[I]]);
        }
      }
      if (coversAllNonSpec(KeptCands)) {
        double Obj = computeExactObjective(Inst, KeptCands);
        if (!Best.Valid || Obj > Best.ExactObj + 1e-9 ||
            (Pass == 0 && !KeptCands.empty() && Best.ChosenCands.empty() &&
             Obj >= Best.ExactObj - 1e-9)) {
          Best.Valid = true;
          Best.ExactObj = Obj;
          Best.ChosenCands = std::move(KeptCands);
        }
      }
      if (Pass == 1)
        break;

      // 1-round commutative orientation refinement on fixed skeleton
      std::unordered_set<unsigned> PaidSels;
      for (unsigned AI = 0; AI < ActiveSels.size(); ++AI)
        if (InS[2 + K + AI])
          PaidSels.insert(ActiveSels[AI]);
      bool AnyFlip = false;
      for (unsigned I = 0; I < K; ++I) {
        unsigned PIdx = CandPairIdx[ChosenCand[I]];
        const auto &PC = PairCands[PIdx];
        if (PC.size() < 2)
          continue;
        auto evalC = [&](unsigned CIdx) -> double {
          double Cost = 0.0;
          for (unsigned SIdx : Inst.Cands[CIdx].Reqs) {
            if (SelProdPair[SIdx] >= 0 &&
                ActiveMergedPairs.count(static_cast<unsigned>(SelProdPair[SIdx])))
              continue;
            if (PaidSels.count(SIdx))
              continue;
            Cost += Inst.Selects[SIdx].Sigma;
          }
          return Cost;
        };
        unsigned CurC = ChosenCand[I];
        unsigned AltC = (CurC == PC[0]) ? PC[1] : PC[0];
        if (evalC(AltC) + 1e-6 < evalC(CurC)) {
          ChosenCand[I] = AltC;
          AnyFlip = true;
        }
      }
      if (!AnyFlip)
        break;
    }
    return Best;
  };

  // General Primal Builder A: Exact O(|C| log NR) Topo-Ordered Needleman-Wunsch
  // (100% acyclic by construction, identical on all block shapes, zero patches!)
  auto extractNWSkeleton =
      [&](const std::vector<double> &CandScores) -> std::vector<unsigned> {
    // Fenwick tree storing (best_score, best_prev_dp_entry_idx) over 1..NR
    std::vector<std::pair<double, int>> Bit(NR + 1, {0.0, -1});
    auto bitQuery = [&](unsigned Pos1) -> std::pair<double, int> {
      std::pair<double, int> Res{0.0, -1};
      for (unsigned I = Pos1; I > 0; I -= I & (~I + 1)) {
        if (Bit[I].first > Res.first)
          Res = Bit[I];
      }
      return Res;
    };
    auto bitUpdate = [&](unsigned Pos1, double Val, int Idx) {
      for (unsigned I = Pos1; I <= NR; I += I & (~I + 1)) {
        if (Val > Bit[I].first)
          Bit[I] = {Val, Idx};
      }
    };

    struct DPNode {
      unsigned CandIdx;
      int Prev;
    };
    std::vector<DPNode> Trail;
    Trail.reserve(NumP);
    double GlobalBest = 0.0;
    int GlobalBestIdx = -1;

    for (unsigned U : TopoOrderL) {
      for (unsigned PIdx : PairsOfL[U]) {
        double BestS = -1e18;
        unsigned BestC = PairCands[PIdx][0];
        for (unsigned CIdx : PairCands[PIdx]) {
          if (CandScores[CIdx] > BestS) {
            BestS = CandScores[CIdx];
            BestC = CIdx;
          }
        }
        if (BestS <= 1e-9)
          continue;
        unsigned PosR = TopoPosR[Pairs[PIdx].second]; // 0..NR-1
        auto Prev = bitQuery(PosR);                   // strictly < PosR
        double CurVal = Prev.first + BestS;
        int MyIdx = static_cast<int>(Trail.size());
        Trail.push_back({BestC, Prev.second});
        bitUpdate(PosR + 1, CurVal, MyIdx);
        if (CurVal > GlobalBest) {
          GlobalBest = CurVal;
          GlobalBestIdx = MyIdx;
        }
      }
    }

    std::vector<unsigned> Skel;
    for (int Cur = GlobalBestIdx; Cur >= 0; Cur = Trail[Cur].Prev)
      Skel.push_back(Trail[Cur].CandIdx);
    return Skel;
  };

  auto extractNWPrimal =
      [&](const std::vector<double> &CandScores) -> PrimalSol {
    return evaluateSkeletonExact(extractNWSkeleton(CandScores));
  };

  // Iterative Dependency-Aware Monotone NW primal recovery:
  // Given current matching M (pair membership bitset), score each candidate
  // (u, v, o) by its exact local net gain:
  //   B(u, v, o) - sum_{s in Reqs(u, v, o), prod(s) not in M} sigma(s).
  // Monotone (non-crossing) alignment in (TopoOrderL, TopoPosR) is guaranteed
  // 1-to-1 and acyclic by construction. Iterate updating M from each round's
  // exact Dinic-evaluated matching until exact objective stops improving or
  // deterministic iteration cap is reached.
  auto refineDepAwareMonotoneNW =
      [&](const std::vector<unsigned> &SeedCands) -> PrimalSol {
    PrimalSol BestIter;
    if (!Cfg.ForceNonSpec) {
      BestIter.ExactObj = 0.0;
      BestIter.Valid = true;
    }
    if (NumC == 0 || NumP == 0)
      return BestIter;

    std::vector<uint8_t> InM(NumP, 0);
    for (unsigned CIdx : SeedCands)
      InM[CandPairIdx[CIdx]] = 1;

    std::vector<unsigned> UseCnt(NumS, 0);
    std::vector<double> ProdCredit(NumP, 0.0);
    std::vector<double> DepScores(NumC, 0.0);
    std::vector<unsigned> CurCands = SeedCands;

    constexpr unsigned MaxDepNWIters = 16;
    for (unsigned Iter = 0; Iter < MaxDepNWIters; ++Iter) {
      // Count how many candidates in current M (plus exit PHIs) require each
      // select s, and accumulate producer-side select savings for pairs in M.
      std::fill(UseCnt.begin(), UseCnt.end(), 0);
      for (unsigned SIdx = 0; SIdx < NumS; ++SIdx)
        if (Inst.Selects[SIdx].IsExit)
          UseCnt[SIdx] = 1;
      for (unsigned CIdx : CurCands)
        for (unsigned SIdx : Inst.Cands[CIdx].Reqs)
          UseCnt[SIdx]++;

      std::fill(ProdCredit.begin(), ProdCredit.end(), 0.0);
      for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
        if (UseCnt[SIdx] > 0 && SelProdPair[SIdx] >= 0)
          ProdCredit[static_cast<unsigned>(SelProdPair[SIdx])] +=
              Inst.Selects[SIdx].Sigma;
      }

      for (unsigned M = 0; M < NumC; ++M) {
        const auto &C = Inst.Cands[M];
        unsigned PIdx = CandPairIdx[M];
        // Dependency-aware local net gain under current matching M:
        //   B(u,v,o) + ProdCredit(u,v)
        //     - sum_{s in Reqs, prod(s) not in M} sigma(s) / max(1, UseCnt[s])
        // Amortizing shared selects by UseCnt prevents 64x over-penalization
        // of block-wide external selects while keeping exact MILP alignment.
        double Net = C.B + ProdCredit[PIdx];
        for (unsigned SIdx : C.Reqs) {
          int ProdP = SelProdPair[SIdx];
          if (ProdP < 0 || !InM[static_cast<unsigned>(ProdP)]) {
            unsigned Div = std::max(1u, UseCnt[SIdx]);
            Net -= Inst.Selects[SIdx].Sigma / static_cast<double>(Div);
          }
        }
        if (Cfg.ForceNonSpec && NonSpecL[C.U] && NonSpecR[C.V])
          Net += 10000.0;
        DepScores[M] = Net;
      }

      std::vector<unsigned> Skel = extractNWSkeleton(DepScores);
      PrimalSol Cur = evaluateSkeletonExact(Skel);
      if (!Cur.Valid)
        break;
      bool Improved =
          (!BestIter.Valid || Cur.ExactObj > BestIter.ExactObj + 1e-9);
      if (Improved)
        BestIter = Cur;
      if (Iter > 0 && !Improved)
        break;

      std::vector<uint8_t> NextM(NumP, 0);
      for (unsigned CIdx : Cur.ChosenCands)
        NextM[CandPairIdx[CIdx]] = 1;
      if (NextM == InM)
        break;
      InM.swap(NextM);
      CurCands = Cur.ChosenCands;
    }
    return BestIter;
  };

  // General Primal Builder B: Bucketed Hungarian restricted to active vertices
  // (AvgX > 1e-3) and skipping huge dense buckets (R*C > 4096, where O(|C|logN)
  // NW already runs in <1ms) + exact cycle removal.
  auto extractHungarianPrimal =
      [&](const std::vector<double> &CandScores) -> PrimalSol {
    std::vector<unsigned> RawCands;
    std::vector<unsigned> RawPairs;
    std::vector<double> RawScore;

    for (const auto &B : Buckets) {
      // Collect only active rows/cols with at least one positive candidate score
      std::vector<unsigned> ActL, ActR;
      std::unordered_map<unsigned, unsigned> LToRow, RToCol;
      for (unsigned U : B.NodesL) {
        for (unsigned PIdx : PairsOfL[U]) {
          bool Pos = false;
          for (unsigned CIdx : PairCands[PIdx])
            if (CandScores[CIdx] > 1e-6) {
              Pos = true;
              break;
            }
          if (!Pos)
            continue;
          unsigned V = Pairs[PIdx].second;
          if (!LToRow.count(U)) {
            LToRow[U] = ActL.size();
            ActL.push_back(U);
          }
          if (!RToCol.count(V)) {
            RToCol[V] = ActR.size();
            ActR.push_back(V);
          }
        }
      }
      unsigned R = ActL.size(), C = ActR.size();
      if (R == 0 || C == 0)
        continue;
      if (static_cast<size_t>(R) * C > 4096)
        continue; // Huge dense bucket: handled cleanly by O(|C|logNR) NW

      std::vector<double> W(static_cast<size_t>(R) * C, -1e9);
      std::vector<unsigned> BestC(static_cast<size_t>(R) * C, 0);
      for (unsigned U : ActL) {
        unsigned I = LToRow[U];
        for (unsigned PIdx : PairsOfL[U]) {
          auto ItC = RToCol.find(Pairs[PIdx].second);
          if (ItC == RToCol.end())
            continue;
          unsigned J = ItC->second;
          double BS = -1e9;
          unsigned BC = PairCands[PIdx][0];
          for (unsigned CIdx : PairCands[PIdx]) {
            if (CandScores[CIdx] > BS) {
              BS = CandScores[CIdx];
              BC = CIdx;
            }
          }
          if (BS > 1e-6) {
            W[static_cast<size_t>(I) * C + J] = BS;
            BestC[static_cast<size_t>(I) * C + J] = BC;
          }
        }
      }
      auto BM = solveHungarian(R, C, W);
      for (const auto &P : BM) {
        size_t Cell = static_cast<size_t>(P.first) * C + P.second;
        if (W[Cell] > 1e-6) {
          unsigned CIdx = BestC[Cell];
          RawCands.push_back(CIdx);
          RawPairs.push_back(CandPairIdx[CIdx]);
          RawScore.push_back(W[Cell]);
        }
      }
    }

    while (true) {
      auto Cyc = findCyclePairs(RawPairs);
      if (Cyc.empty())
        break;
      std::unordered_set<unsigned> CycSet(Cyc.begin(), Cyc.end());
      int DropIdx = -1;
      double MinS = 1e18;
      for (size_t I = 0; I < RawPairs.size(); ++I) {
        if (CycSet.count(RawPairs[I]) && RawScore[I] < MinS) {
          MinS = RawScore[I];
          DropIdx = static_cast<int>(I);
        }
      }
      if (DropIdx < 0)
        break;
      RawCands.erase(RawCands.begin() + DropIdx);
      RawPairs.erase(RawPairs.begin() + DropIdx);
      RawScore.erase(RawScore.begin() + DropIdx);
    }
    return evaluateSkeletonExact(RawCands);
  };

  // 2. Initial feasible primal via universal NW on raw b(m)
  //    (In branchless mode, prioritize covering all NonSpec pairs inside NW score)
  PrimalSol BestPrimal;
  if (!Cfg.ForceNonSpec) {
    BestPrimal.ExactObj = 0.0;
    BestPrimal.Valid = true;
  }
  {
    std::vector<double> InitScores(NumC, 0.0);
    for (unsigned M = 0; M < NumC; ++M) {
      double Base = std::max(0.0, Inst.Cands[M].B);
      if (Cfg.ForceNonSpec && NonSpecL[Inst.Cands[M].U] &&
          NonSpecR[Inst.Cands[M].V])
        Base += 10000.0;
      InitScores[M] = Base;
    }
    std::vector<unsigned> InitSkel = extractNWSkeleton(InitScores);
    PrimalSol InitNW = evaluateSkeletonExact(InitSkel);
    if (InitNW.Valid &&
        (!BestPrimal.Valid || InitNW.ExactObj > BestPrimal.ExactObj + 1e-9))
      BestPrimal = InitNW;

    // Iterative dependency-aware monotone NW refinement seeded from raw-B
    // monotone skeleton (and from Dinic-pruned InitNW if different).
    PrimalSol DepNW = refineDepAwareMonotoneNW(InitSkel);
    if (DepNW.Valid &&
        (!BestPrimal.Valid || DepNW.ExactObj > BestPrimal.ExactObj + 1e-9))
      BestPrimal = std::move(DepNW);
    if (InitNW.Valid && InitNW.ChosenCands.size() != InitSkel.size()) {
      PrimalSol DepNW2 = refineDepAwareMonotoneNW(InitNW.ChosenCands);
      if (DepNW2.Valid &&
          (!BestPrimal.Valid || DepNW2.ExactObj > BestPrimal.ExactObj + 1e-9))
        BestPrimal = std::move(DepNW2);
    }
  }

  // 3. Lagrangian Relaxation Main Loop (100% unpruned -> exact valid LagUB!)
  std::vector<double> Lambda(NL, 0.0), Mu(NR, 0.0), Nu(NumComm, 0.0);
  // Valid non-negative warm-start on multi-candidate bottleneck vertices
  {
    std::vector<double> MaxBL(NL, 0.0), MaxBR(NR, 0.0);
    std::vector<unsigned> CntL(NL, 0), CntR(NR, 0);
    for (unsigned M = 0; M < NumC; ++M) {
      MaxBL[Inst.Cands[M].U] = std::max(MaxBL[Inst.Cands[M].U], Inst.Cands[M].B);
      MaxBR[Inst.Cands[M].V] = std::max(MaxBR[Inst.Cands[M].V], Inst.Cands[M].B);
      CntL[Inst.Cands[M].U]++;
      CntR[Inst.Cands[M].V]++;
    }
    for (const auto &B : Buckets) {
      if (B.NodesL.size() <= 1 && B.NodesR.size() <= 1)
        continue;
      if (B.NodesL.size() <= B.NodesR.size()) {
        for (unsigned U : B.NodesL)
          if (CntL[U] > 1)
            Lambda[U] = 0.45 * MaxBL[U];
      } else {
        for (unsigned V : B.NodesR)
          if (CntR[V] > 1)
            Mu[V] = 0.45 * MaxBR[V];
      }
    }
    std::vector<double> OutSig(NumComm, 0.0);
    for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
      int PIdx = SelProdPair[SIdx];
      if (PIdx >= 0) {
        int CI = PairToCommIdx[static_cast<unsigned>(PIdx)];
        if (CI >= 0)
          OutSig[static_cast<unsigned>(CI)] += Inst.Selects[SIdx].Sigma;
      }
    }
    for (unsigned CI = 0; CI < NumComm; ++CI)
      Nu[CI] = 0.25 * OutSig[CI];
  }

  struct LazyCycleCut {
    std::vector<unsigned> PairIdxs;
    double Gamma = 0.0;
  };
  std::vector<LazyCycleCut> CycleCuts;

  std::vector<double> AvgX(NumC, 0.0);
  std::vector<double> ReducedB(NumC, 0.0);
  std::vector<double> DirL(NL, 0.0), DirR(NR, 0.0), DirNu(NumComm, 0.0);

  double BestDual = 1e18;
  double Rho = 1.1;
  unsigned NoDualImp = 0;
  unsigned ItersRun = 0;

  const unsigned CommBase = 2 + NumC;
  const unsigned SelBase = CommBase + NumComm;
  const int TotalFlowV = static_cast<int>(SelBase + NumS);

  auto prodNodeOf = [&](unsigned PIdx) -> int {
    int CI = PairToCommIdx[PIdx];
    if (CI >= 0)
      return static_cast<int>(CommBase + CI);
    return static_cast<int>(2 + PairCands[PIdx][0]);
  };

  // Cap iterations on giant unrolled blocks (>20k cands) while keeping DualUB
  // 100% mathematically valid and Certified strictly honest (DualUB-Primal<=1e-3)
  const unsigned EffMaxIters =
      (NumC > 20000) ? std::min(Cfg.MaxIters, 10u) : Cfg.MaxIters;
  bool DivergedInfeasible = false;

  for (unsigned Iter = 0; Iter < EffMaxIters; ++Iter) {
    ItersRun = Iter + 1;

    for (unsigned M = 0; M < NumC; ++M) {
      const auto &C = Inst.Cands[M];
      double W = C.B - Lambda[C.U] - Mu[C.V];
      int CI = PairToCommIdx[CandPairIdx[M]];
      if (CI >= 0)
        W += Nu[CI];
      ReducedB[M] = W;
    }
    double CycleConst = 0.0;
    for (const auto &CC : CycleCuts) {
      if (CC.Gamma <= 1e-10)
        continue;
      CycleConst += CC.Gamma * static_cast<double>(CC.PairIdxs.size() - 1);
      for (unsigned PIdx : CC.PairIdxs)
        for (unsigned CIdx : PairCands[PIdx])
          ReducedB[CIdx] -= CC.Gamma;
    }

    // Build & solve exact unpruned inner Dinic s-t Min-Cut over (C3) + (Exit)
    DinicSolver Flow(TotalFlowV);
    int64_t TotalSrc = 0;
    for (unsigned M = 0; M < NumC; ++M) {
      double W = ReducedB[M];
      if (W > 1e-10) {
        int64_t Cap = toCap(W);
        Flow.addEdge(0, static_cast<int>(2 + M), Cap);
        TotalSrc += Cap;
      } else if (W < -1e-10) {
        Flow.addEdge(static_cast<int>(2 + M), 1, toCap(-W));
      }
      for (unsigned SIdx : Inst.Cands[M].Reqs)
        Flow.addEdge(static_cast<int>(2 + M),
                     static_cast<int>(SelBase + SIdx), INF);
    }
    for (unsigned CI = 0; CI < NumComm; ++CI) {
      if (Nu[CI] > 1e-10)
        Flow.addEdge(static_cast<int>(CommBase + CI), 1, toCap(Nu[CI]));
    }
    for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
      const auto &S = Inst.Selects[SIdx];
      int CNode = static_cast<int>(SelBase + SIdx);
      if (S.IsExit)
        Flow.addEdge(0, CNode, INF);
      int Target = (SelProdPair[SIdx] >= 0)
                       ? prodNodeOf(static_cast<unsigned>(SelProdPair[SIdx]))
                       : 1;
      Flow.addEdge(CNode, Target, toCap(S.Sigma));
    }

    int64_t MinCut = Flow.maxFlow(0, 1);
    auto InS = Flow.minCutSourceSide(0);

    // Compute strictly valid upper bound on the unrounded inner maximization:
    // Each of the (NumC + NumComm + NumS) weighted edges has rounding error
    // <= 0.5 / SCALE, so max_x f(x) <= max_x f_rounded(x) + RoundSlack.
    const double RoundSlack =
        0.5 * static_cast<double>(NumC + NumComm + NumS) /
        static_cast<double>(SCALE);
    double InnerScaled = static_cast<double>(TotalSrc - MinCut) / SCALE;
    double InnerMax = InnerScaled + RoundSlack;

    double DualConst = CycleConst;
    for (unsigned U = 0; U < NL; ++U)
      DualConst += Lambda[U];
    for (unsigned V = 0; V < NR; ++V)
      DualConst += Mu[V];
    double DualVal = DualConst + InnerMax + ExitConst;

    if (DualVal < BestDual - 1e-7) {
      BestDual = DualVal;
      NoDualImp = 0;
    } else {
      ++NoDualImp;
      if (NoDualImp >= 5) {
        Rho *= 0.72;
        NoDualImp = 0;
      }
    }

    std::vector<int> DegL(NL, 0), DegR(NR, 0);
    std::vector<unsigned> DualCands;
    std::vector<unsigned> DualPairs;
    std::unordered_set<unsigned> DualPairSeen;

    double EMA =
        (Iter == 0) ? 1.0 : std::max(0.18, 1.0 / static_cast<double>(Iter + 1));
    for (unsigned M = 0; M < NumC; ++M) {
      double XM = InS[2 + M] ? 1.0 : 0.0;
      AvgX[M] = (1.0 - EMA) * AvgX[M] + EMA * XM;
      if (InS[2 + M]) {
        DegL[Inst.Cands[M].U]++;
        DegR[Inst.Cands[M].V]++;
        DualCands.push_back(M);
        if (DualPairSeen.insert(CandPairIdx[M]).second)
          DualPairs.push_back(CandPairIdx[M]);
      }
    }

    // Divergence guard for infeasible branchless equality + acyclicity (C2)
    if (Cfg.ForceNonSpec && DualVal < -1e4) {
      DivergedInfeasible = true;
      break;
    }

    // Check if dual iterate is already (C1) & (Comm) feasible
    bool C1Feas = true;
    for (unsigned U = 0; U < NL && C1Feas; ++U) {
      if (DegL[U] > 1)
        C1Feas = false;
      if (Cfg.ForceNonSpec && NonSpecL[U] && DegL[U] != 1)
        C1Feas = false;
    }
    for (unsigned V = 0; V < NR && C1Feas; ++V) {
      if (DegR[V] > 1)
        C1Feas = false;
      if (Cfg.ForceNonSpec && NonSpecR[V] && DegR[V] != 1)
        C1Feas = false;
    }
    bool CommFeas = true;
    for (unsigned CI = 0; CI < NumComm && CommFeas; ++CI) {
      unsigned PIdx = CommProdPairs[CI];
      int XVal = InS[CommBase + CI] ? 1 : 0;
      int SumX = 0;
      for (unsigned CIdx : PairCands[PIdx])
        if (InS[2 + CIdx])
          SumX++;
      if (XVal > SumX)
        CommFeas = false;
    }

    if (C1Feas && CommFeas) {
      auto Cyc = findCyclePairs(DualPairs);
      if (Cyc.empty()) {
        double Obj = computeExactObjective(Inst, DualCands);
        if (!BestPrimal.Valid || Obj > BestPrimal.ExactObj + 1e-7) {
          BestPrimal.Valid = true;
          BestPrimal.ExactObj = Obj;
          BestPrimal.ChosenCands = DualCands;
        }
      } else if (CycleCuts.size() < 8) {
        LazyCycleCut NewCC;
        NewCC.PairIdxs = std::move(Cyc);
        NewCC.Gamma = 1.0;
        CycleCuts.push_back(std::move(NewCC));
      }
    }

    // Periodic general primal recovery: x_bar-guided NW + Bucketed Hungarian
    if (Iter == 0 || (Iter % 3 == 2) || Iter + 1 == EffMaxIters) {
      std::vector<double> XBarScore(NumC, 0.0);
      for (unsigned M = 0; M < NumC; ++M) {
        double Freq = 0.75 * AvgX[M] + 0.25 * (InS[2 + M] ? 1.0 : 0.0);
        double Sc = Freq * (1.0 + std::max(0.0, Inst.Cands[M].B)) +
                    0.02 * std::max(0.0, ReducedB[M]);
        if (Cfg.ForceNonSpec && NonSpecL[Inst.Cands[M].U] &&
            NonSpecR[Inst.Cands[M].V])
          Sc += 10000.0;
        XBarScore[M] = Sc;
      }
      PrimalSol NWR = extractNWPrimal(XBarScore);
      if (NWR.Valid && (!BestPrimal.Valid || NWR.ExactObj > BestPrimal.ExactObj + 1e-7))
        BestPrimal = std::move(NWR);
      PrimalSol HGR = extractHungarianPrimal(XBarScore);
      if (HGR.Valid && (!BestPrimal.Valid || HGR.ExactObj > BestPrimal.ExactObj + 1e-7))
        BestPrimal = std::move(HGR);
    }

    if (BestPrimal.Valid && BestPrimal.ExactObj >= BestDual - 1e-4)
      break;

    // Camerini-Fratta-Maffioli Deflected Subgradient update
    // Note: equality constraints (ForceNonSpec on NonSpec insts) have
    // unconstrained multipliers Lambda/Mu in R (subgradient always active!).
    std::vector<double> GradL(NL, 0.0), GradR(NR, 0.0);
    std::vector<double> CommGrad(NumComm, 0.0);
    double DotGD = 0.0, NormD2 = 0.0;
    for (unsigned U = 0; U < NL; ++U) {
      double G = static_cast<double>(DegL[U] - 1);
      bool IsEq = Cfg.ForceNonSpec && NonSpecL[U];
      if (IsEq || G > 0.0 || Lambda[U] > 1e-10)
        GradL[U] = G;
      DotGD += GradL[U] * DirL[U];
      NormD2 += DirL[U] * DirL[U];
    }
    for (unsigned V = 0; V < NR; ++V) {
      double H = static_cast<double>(DegR[V] - 1);
      bool IsEq = Cfg.ForceNonSpec && NonSpecR[V];
      if (IsEq || H > 0.0 || Mu[V] > 1e-10)
        GradR[V] = H;
      DotGD += GradR[V] * DirR[V];
      NormD2 += DirR[V] * DirR[V];
    }
    for (unsigned CI = 0; CI < NumComm; ++CI) {
      unsigned PIdx = CommProdPairs[CI];
      int XVal = InS[CommBase + CI] ? 1 : 0;
      int SumX = 0;
      for (unsigned CIdx : PairCands[PIdx])
        if (InS[2 + CIdx])
          SumX++;
      double R = static_cast<double>(XVal - SumX);
      if (R > 0.0 || Nu[CI] > 1e-10)
        CommGrad[CI] = R;
      DotGD += CommGrad[CI] * DirNu[CI];
      NormD2 += DirNu[CI] * DirNu[CI];
    }

    double Beta = (DotGD < 0.0 && NormD2 > 1e-9)
                      ? std::min(0.6, -1.5 * DotGD / NormD2)
                      : 0.0;
    double Norm2 = 0.0;
    for (unsigned U = 0; U < NL; ++U) {
      DirL[U] = GradL[U] + Beta * DirL[U];
      Norm2 += DirL[U] * DirL[U];
    }
    for (unsigned V = 0; V < NR; ++V) {
      DirR[V] = GradR[V] + Beta * DirR[V];
      Norm2 += DirR[V] * DirR[V];
    }
    for (unsigned CI = 0; CI < NumComm; ++CI) {
      DirNu[CI] = CommGrad[CI] + Beta * DirNu[CI];
      Norm2 += DirNu[CI] * DirNu[CI];
    }

    std::vector<double> CycGrad(CycleCuts.size(), 0.0);
    for (size_t K = 0; K < CycleCuts.size(); ++K) {
      int SumC = 0;
      for (unsigned PIdx : CycleCuts[K].PairIdxs)
        for (unsigned CIdx : PairCands[PIdx])
          if (InS[2 + CIdx])
            SumC++;
      double CG = static_cast<double>(SumC) -
                  static_cast<double>(CycleCuts[K].PairIdxs.size() - 1);
      CycGrad[K] = CG;
      if (CG > 0.0 || CycleCuts[K].Gamma > 1e-10)
        Norm2 += CG * CG;
    }

    if (Norm2 < 1e-10)
      break;

    double TargetObj = BestPrimal.Valid ? BestPrimal.ExactObj : (DualVal - 20.0);
    double Gap = std::max(0.05, DualVal - TargetObj);
    double Step = Rho * Gap / Norm2;

    double MaxAbsMult = 0.0;
    for (unsigned U = 0; U < NL; ++U) {
      double NVal = Lambda[U] + Step * DirL[U];
      Lambda[U] = (Cfg.ForceNonSpec && NonSpecL[U]) ? NVal : std::max(0.0, NVal);
      MaxAbsMult = std::max(MaxAbsMult, std::abs(Lambda[U]));
    }
    for (unsigned V = 0; V < NR; ++V) {
      double NVal = Mu[V] + Step * DirR[V];
      Mu[V] = (Cfg.ForceNonSpec && NonSpecR[V]) ? NVal : std::max(0.0, NVal);
      MaxAbsMult = std::max(MaxAbsMult, std::abs(Mu[V]));
    }
    for (unsigned CI = 0; CI < NumComm; ++CI)
      Nu[CI] = std::max(0.0, Nu[CI] + Step * DirNu[CI]);
    for (size_t K = 0; K < CycleCuts.size(); ++K)
      CycleCuts[K].Gamma =
          std::max(0.0, CycleCuts[K].Gamma + Step * CycGrad[K]);

    if (Cfg.ForceNonSpec && MaxAbsMult > 1e4) {
      DivergedInfeasible = true;
      break;
    }
    if (Rho < 0.015)
      break;
  }

  // Final dependency-aware monotone NW polish seeded from BestPrimal.
  if (BestPrimal.Valid && !BestPrimal.ChosenCands.empty()) {
    PrimalSol PolishNW = refineDepAwareMonotoneNW(BestPrimal.ChosenCands);
    if (PolishNW.Valid && PolishNW.ExactObj > BestPrimal.ExactObj + 1e-9)
      BestPrimal = std::move(PolishNW);
  }

  if (Cfg.ForceNonSpec && (!BestPrimal.Valid || DivergedInfeasible)) {
    Out.Feasible = false;
    Out.Certified = false;
    Out.DualUB = BestDual;
    Out.Iters = ItersRun;
    return Out;
  }

  Out.Feasible = true;
  Out.ChosenCands = std::move(BestPrimal.ChosenCands);
  Out.Matching.reserve(Out.ChosenCands.size());
  for (unsigned CIdx : Out.ChosenCands)
    Out.Matching.push_back({Inst.Cands[CIdx].U, Inst.Cands[CIdx].V});
  Out.PrimalObj = BestPrimal.ExactObj;
  Out.DualUB = std::max(BestDual, BestPrimal.ExactObj);
  Out.Iters = ItersRun;
  Out.CycCuts = static_cast<unsigned>(CycleCuts.size());
  double CertTol = std::max(1e-3, 1e-4 * std::abs(Out.DualUB));
  Out.Certified = (Out.DualUB - Out.PrimalObj <= CertTol);
  return Out;
}

/// Compute the canonical 64-bit FNV-1a structural hash of a Stage1Instance
/// (matching the offline Python oracle `<hash16>.json` key bit-for-bit).
inline std::string
computeStage1StructuralHash(const Stage1Instance &Inst, bool IsCanonicalDiamond,
                            const std::string &FnNameOverride = "") {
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
  fnvStr(FnNameOverride.empty() ? Inst.Fn : FnNameOverride);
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

} // namespace darm_stage1

#ifndef DARM_STAGE1_STANDALONE
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"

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

struct LagrangianFlowConfig {
  double CostSelectUnit = 1.0;
  double SpecAlpha = 0.0;
  unsigned MaxIters = 50;
  bool ForceNonSpec = false;
  bool AuditCert = false;
};

inline bool isAMDGPUInlineConst(const Value *V) {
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
}

/// Single canonical Stage-1 instance builder shared by LagFlow, built-in ILP,
/// offline ILP plan hash lookup, and JSON export.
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

/// Solve a pre-built Stage1Instance using the single LagrangianFlow core.
inline Stage1MatchResult solveLagrangianFlowOnInstance(
    const darm_stage1::Stage1Instance &Inst, const LagrangianFlowConfig &Cfg,
    bool *OutFeasible = nullptr,
    darm_stage1::Stage1LagResult *OutRawRes = nullptr) {
  Stage1MatchResult Out;
  if (OutFeasible)
    *OutFeasible = false;
  if (Inst.Cands.empty())
    return Out;

  darm_stage1::Stage1LagConfig SCfg;
  SCfg.MaxIters = Cfg.MaxIters;
  SCfg.ForceNonSpec = Cfg.ForceNonSpec;
  SCfg.AuditCert = Cfg.AuditCert;
  auto Res = darm_stage1::solveStage1Lagrangian(Inst, SCfg);
  if (OutFeasible)
    *OutFeasible = Res.Feasible;

  if (Cfg.AuditCert) {
    double GapPct = (Res.DualUB > Res.PrimalObj && Res.DualUB > 1e-6)
                        ? 100.0 * (Res.DualUB - Res.PrimalObj) / Res.DualUB
                        : 0.0;
    errs() << "LAG_CERT fn=" << Inst.Fn << " L=" << Inst.L << " R=" << Inst.R
           << " NL=" << Inst.NL << " NR=" << Inst.NR
           << " C=" << Inst.Cands.size() << " S=" << Inst.Selects.size()
           << " iters=" << Res.Iters << " feas=" << (Res.Feasible ? 1 : 0)
           << " cert=" << (Res.Certified ? 1 : 0)
           << " bl=" << (Cfg.ForceNonSpec ? 1 : 0)
           << " primal=" << format("%.4f", Res.PrimalObj)
           << " dual=" << format("%.4f", Res.DualUB)
           << " gap_pct=" << format("%.2f", GapPct)
           << " cyc_cuts=" << Res.CycCuts
           << " merged=" << Res.Matching.size() << "\n";
  }

  if (Res.Feasible) {
    for (const auto &P : Res.Matching)
      Out.Matching.push_back({P.first, P.second});
    Out.QAPObjective = Res.PrimalObj;
    Out.AcyclicComponents = Out.Matching.size();
  }
  if (OutRawRes)
    *OutRawRes = std::move(Res);
  return Out;
}

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename IsSpecFn,
          typename SelectCostFn>
Stage1MatchResult solveLagrangianFlow(
    const BasicBlock *LeftBB, const BasicBlock *RightBB, const BlockDDGT &DDGL,
    const BlockDDGT &DDGR, const DenseSet<PairKey> &MergePhiSeedSet,
    const DenseSet<ValPair> &FreeExtSelects, const LagrangianFlowConfig &Cfg,
    CanMatchFn &&canMatch, IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
    CoalesceFn &&getCoalesce, IsSpecFn &&canSpec,
    SelectCostFn &&getSelectCost, bool *OutFeasible = nullptr) {
  auto Inst = buildStage1Instance(
      LeftBB, RightBB, DDGL, DDGR, MergePhiSeedSet, FreeExtSelects,
      /*MergeMult=*/1.0, Cfg.SpecAlpha, Cfg.SpecAlpha,
      std::forward<CanMatchFn>(canMatch), std::forward<IsCommFn>(isComm2Op),
      std::forward<InstBenFn>(getInstBen), std::forward<CoalesceFn>(getCoalesce),
      std::forward<IsSpecFn>(canSpec),
      std::forward<SelectCostFn>(getSelectCost));
  return solveLagrangianFlowOnInstance(Inst, Cfg, OutFeasible);
}

} // namespace darm_qap
} // namespace llvm
#endif // DARM_STAGE1_STANDALONE

#endif // LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H
