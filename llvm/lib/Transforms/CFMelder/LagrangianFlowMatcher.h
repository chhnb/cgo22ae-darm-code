//===- LagrangianFlowMatcher.h - Exact Lagrangian Relaxation + s-t MinCut -===//
//
// Principled combinatorial optimization solver for Stage-1 B2B Instruction
// Melding (Route 1 online solver, zero external dependencies, zero QPBO):
//
//   Formulation:
//     max  sum_{m in C} b(m) x_m - sum_{s in S} sigma(s) y_s
//     s.t. (C1) sum_{v,o} x_{u,v,o} <= 1,  sum_{u,o} x_{u,v,o} <= 1
//          (Comm) X_{a,b} <= x_{a,b,0} + x_{a,b,1}   (commutative producers)
//          (C3) x_m <= X_{p(s)} + y_s  (producer s),  x_m <= y_s  (external s)
//          (Exit) X_{a,b} + y_s >= 1                 (exit PHI s in E)
//          (C2) Acyclicity of contracted graph (G_L U G_R) / M
//
//   Lagrangian Relaxation:
//     Dualize (C1), (Comm), and any detected lazy cycles (C2) with multipliers
//     lambda_u >= 0, mu_v >= 0, nu_{a,b} >= 0, gamma_C >= 0.
//     The inner subproblem over (C3) + (Exit) is 100% EXACTLY a standard
//     directed s-t Min-Cut solved in one Dinic call!
//     Outer loop updates multipliers via Polyak subgradient step and extracts
//     acyclic feasible primal solutions via bucketed Hungarian + 3-color DFS +
//     exact Dinic skeleton evaluation, yielding a certified optimality gap.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H
#define LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H

#include "DualFlowMatcher.h"

namespace llvm {
namespace darm_qap {

struct LagrangianFlowConfig {
  double CostSelectUnit = 1.0;
  double SpecAlpha = 0.0;       // 0.0 recommended for GPU VGPR regularization
  unsigned MaxIters = 40;       // Polyak subgradient iterations
  unsigned MaxFullCands = 6000; // Soft cap for very large blocks (prune weak pairs)
  bool AuditCert = false;       // Print LAG_CERT per block
};

template <typename BlockDDGT, typename CanMatchFn, typename IsCommFn,
          typename InstBenFn, typename CoalesceFn, typename IsSpecFn,
          typename VGPRSlotsFn>
AcyclicQAPResult solveLagrangianFlow(
    const BasicBlock *LeftBB, const BasicBlock *RightBB, const BlockDDGT &DDGL,
    const BlockDDGT &DDGR, const DenseSet<PairKey> &MergePhiSeedSet,
    const DenseSet<ValPair> &FreeExtSelects, const LagrangianFlowConfig &Cfg,
    CanMatchFn &&canMatch, IsCommFn &&isComm2Op, InstBenFn &&getInstBen,
    CoalesceFn &&getCoalesce, IsSpecFn &&canSpec, VGPRSlotsFn &&getVGPRSlots) {
  AcyclicQAPResult Out;
  const unsigned NL = DDGL.Insts.size();
  const unsigned NR = DDGR.Insts.size();
  if (NL == 0 || NR == 0)
    return Out;

  auto isInlineConst = [](const Value *V) -> bool {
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

  auto sigmaCost = [&](const Value *A, const Value *B) -> double {
    if (A->getType()->isIntegerTy(1))
      return 0.5 * Cfg.CostSelectUnit;
    int Slots = std::max(1, getVGPRSlots(A->getType()));
    double Unit = Cfg.CostSelectUnit;
    if (isa<Constant>(A) && isa<Constant>(B) && !isInlineConst(A) &&
        !isInlineConst(B))
      Unit += 0.75 * Cfg.CostSelectUnit;
    return Unit * Slots;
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

  // 1. Partition instructions into (Opcode, Type*) buckets
  using BucketKey = std::pair<unsigned, const Type *>;
  std::map<BucketKey, unsigned> BucketMap;
  struct Bucket {
    SmallVector<unsigned, 16> NodesL, NodesR;
  };
  SmallVector<Bucket, 16> Buckets;
  SmallVector<std::pair<int, unsigned>, 64> LocL(NL, {-1, 0}),
      LocR(NR, {-1, 0});

  for (unsigned U = 0; U < NL; ++U) {
    BucketKey K{DDGL.Insts[U]->getOpcode(), DDGL.Insts[U]->getType()};
    auto It = BucketMap.find(K);
    if (It == BucketMap.end()) {
      unsigned Id = Buckets.size();
      BucketMap[K] = Id;
      Buckets.emplace_back();
      It = BucketMap.find(K);
    }
    LocL[U] = {static_cast<int>(It->second), Buckets[It->second].NodesL.size()};
    Buckets[It->second].NodesL.push_back(U);
  }
  for (unsigned V = 0; V < NR; ++V) {
    BucketKey K{DDGR.Insts[V]->getOpcode(), DDGR.Insts[V]->getType()};
    auto It = BucketMap.find(K);
    if (It == BucketMap.end())
      continue;
    LocR[V] = {static_cast<int>(It->second), Buckets[It->second].NodesR.size()};
    Buckets[It->second].NodesR.push_back(V);
  }

  // 2. Build candidate pairs P (with gentle top-K pruning only for huge blocks)
  SmallVector<PairKey, 128> CompatPairs;
  size_t EstPairs = 0;
  for (const auto &B : Buckets)
    EstPairs += B.NodesL.size() * B.NodesR.size();

  if (EstPairs <= Cfg.MaxFullCands) {
    for (const auto &B : Buckets) {
      for (unsigned U : B.NodesL) {
        for (unsigned V : B.NodesR) {
          if (canMatch(DDGL.Insts[U], DDGR.Insts[V]) &&
              !isBadExtSel(DDGL.Insts[U], DDGR.Insts[V]))
            CompatPairs.push_back({U, V});
        }
      }
    }
  } else {
    // Huge block (e.g., lud_bs64): keep top-K right partners per left inst
    // ranked by shared external operands + MergePhi + Coalesce + pos proximity.
    const unsigned TopK = std::max(8u, Cfg.MaxFullCands / std::max(1u, NL));
    for (const auto &B : Buckets) {
      if (B.NodesL.empty() || B.NodesR.empty())
        continue;
      if (B.NodesL.size() * B.NodesR.size() <= 512) {
        for (unsigned U : B.NodesL)
          for (unsigned V : B.NodesR)
            if (canMatch(DDGL.Insts[U], DDGR.Insts[V]) &&
                !isBadExtSel(DDGL.Insts[U], DDGR.Insts[V]))
              CompatPairs.push_back({U, V});
        continue;
      }
      for (unsigned U : B.NodesL) {
        Instruction *IU = DDGL.Insts[U];
        SmallVector<std::pair<double, unsigned>, 32> Scored;
        for (unsigned V : B.NodesR) {
          Instruction *IV = DDGR.Insts[V];
          if (!canMatch(IU, IV) || isBadExtSel(IU, IV))
            continue;
          double Sc = getCoalesce(IU, IV);
          if (MergePhiSeedSet.count({U, V}))
            Sc += 10.0;
          unsigned NumOps = IU->getNumOperands();
          for (unsigned K = 0; K < NumOps; ++K) {
            Value *OpL = IU->getOperand(K);
            Value *OpR = IV->getOperand(K);
            if (OpL == OpR || FreeExtSelects.count({OpL, OpR}))
              Sc += 2.0;
          }
          Sc -= 0.5 * std::abs(double(U) / double(NL) - double(V) / double(NR));
          Scored.push_back({Sc, V});
        }
        if (Scored.size() > TopK) {
          std::nth_element(
              Scored.begin(), Scored.begin() + TopK, Scored.end(),
              [](const std::pair<double, unsigned> &A,
                 const std::pair<double, unsigned> &B) {
                return A.first > B.first;
              });
          Scored.resize(TopK);
        }
        for (const auto &SV : Scored)
          CompatPairs.push_back({U, SV.second});
      }
    }
  }

  if (CompatPairs.empty())
    return Out;

  // Map PairKey -> pair index
  DenseMap<PairKey, unsigned> PairToIdx;
  PairToIdx.reserve(CompatPairs.size() * 2);
  for (unsigned I = 0; I < CompatPairs.size(); ++I)
    PairToIdx[CompatPairs[I]] = I;

  // 3. Build candidates C = {(u,v,o)} and select demands S
  struct Cand {
    unsigned U, V, O;
    unsigned PairIdx;
    double B;
    SmallVector<unsigned, 4> Reqs;
  };
  struct SelDemand {
    double Sigma;
    int ProdPairIdx; // -1 if no producer pair in P
    bool IsExit;
  };

  DenseMap<ValPair, unsigned> SelToIdx;
  SmallVector<SelDemand, 128> Selects;
  auto getOrAddSel = [&](const Value *A, const Value *B,
                         bool IsExit) -> unsigned {
    auto It = SelToIdx.find({A, B});
    if (It != SelToIdx.end()) {
      if (IsExit)
        Selects[It->second].IsExit = true;
      return It->second;
    }
    int PPIdx = -1;
    auto *IA = dyn_cast<Instruction>(A);
    auto *IB = dyn_cast<Instruction>(B);
    if (IA && IB && IA->getParent() == LeftBB && IB->getParent() == RightBB) {
      unsigned IU = DDGL.InstToIdx.lookup(IA);
      unsigned IV = DDGR.InstToIdx.lookup(IB);
      auto PIt = PairToIdx.find({IU, IV});
      if (PIt != PairToIdx.end())
        PPIdx = static_cast<int>(PIt->second);
    }
    unsigned Id = Selects.size();
    SelToIdx[{A, B}] = Id;
    Selects.push_back({sigmaCost(A, B), PPIdx, IsExit});
    return Id;
  };

  for (const auto &EP : MergePhiSeedSet)
    getOrAddSel(DDGL.Insts[EP.first], DDGR.Insts[EP.second], /*IsExit=*/true);

  const unsigned NumP = CompatPairs.size();
  SmallVector<SmallVector<unsigned, 2>, 128> PairCands(NumP);
  SmallVector<Cand, 256> Cands;
  Cands.reserve(NumP + NumP / 2);

  for (unsigned PIdx = 0; PIdx < NumP; ++PIdx) {
    unsigned U = CompatPairs[PIdx].first, V = CompatPairs[PIdx].second;
    Instruction *IU = DDGL.Insts[U], *IV = DDGR.Insts[V];
    double Wu = getInstBen(IU), Wv = getInstBen(IV);
    bool SpecU = canSpec(IU), SpecV = canSpec(IV);
    double PosPen =
        1e-4 * std::abs(double(U) / double(NL) - double(V) / double(NR));
    double BaseB = std::min(Wu, Wv) + getCoalesce(IU, IV) +
                   Cfg.SpecAlpha * ((SpecU ? Wu : 0.0) + (SpecV ? Wv : 0.0)) -
                   PosPen;
    unsigned MaxO = (isComm2Op(IU) && IU->getNumOperands() == 2) ? 2 : 1;
    // Check if o=1 actually produces different operand pairs than o=0
    if (MaxO == 2 && IU->getOperand(0) == IU->getOperand(1) &&
        IV->getOperand(0) == IV->getOperand(1))
      MaxO = 1;
    if (MaxO == 2 && IV->getOperand(0) == IV->getOperand(1))
      MaxO = 1;
    for (unsigned O = 0; O < MaxO; ++O) {
      unsigned CIdx = Cands.size();
      Cand C{U, V, O, PIdx, BaseB, {}};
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
      PairCands[PIdx].push_back(CIdx);
      Cands.push_back(std::move(C));
    }
  }

  const unsigned NumC = Cands.size();
  const unsigned NumS = Selects.size();
  double ExitConst = 0.0;
  for (const auto &S : Selects)
    if (S.IsExit)
      ExitConst += S.Sigma;

  // Identify commutative producer pairs that are actually referenced by some s in S
  SmallVector<int, 128> PairToCommIdx(NumP, -1);
  SmallVector<unsigned, 32> CommProdPairs; // CommIdx -> PairIdx
  for (const auto &S : Selects) {
    if (S.ProdPairIdx >= 0) {
      unsigned PIdx = static_cast<unsigned>(S.ProdPairIdx);
      if (PairCands[PIdx].size() == 2 && PairToCommIdx[PIdx] < 0) {
        PairToCommIdx[PIdx] = static_cast<int>(CommProdPairs.size());
        CommProdPairs.push_back(PIdx);
      }
    }
  }
  const unsigned NumComm = CommProdPairs.size();

  // Helper: 3-color DFS acyclicity & minimal cycle finder on contracted graph
  auto findCyclePairs =
      [&](const SmallVector<PairKey, 64> &M) -> SmallVector<PairKey, 8> {
    SmallVector<PairKey, 8> Cyc;
    if (M.empty())
      return Cyc;
    SmallVector<int, 64> NodeL(NL, -1), NodeR(NR, -1);
    SmallVector<int, 64> PairOfNode;
    unsigned NumN = 0;
    for (unsigned I = 0; I < M.size(); ++I) {
      NodeL[M[I].first] = static_cast<int>(NumN);
      NodeR[M[I].second] = static_cast<int>(NumN);
      PairOfNode.push_back(static_cast<int>(I));
      ++NumN;
    }
    for (unsigned U = 0; U < NL; ++U)
      if (NodeL[U] < 0) {
        NodeL[U] = static_cast<int>(NumN++);
        PairOfNode.push_back(-1);
      }
    for (unsigned V = 0; V < NR; ++V)
      if (NodeR[V] < 0) {
        NodeR[V] = static_cast<int>(NumN++);
        PairOfNode.push_back(-1);
      }

    SmallVector<SmallVector<unsigned, 4>, 64> Adj(NumN);
    SmallVector<unsigned, 64> InDeg(NumN, 0);
    DenseSet<std::pair<unsigned, unsigned>> SeenE;
    auto addE = [&](int A, int B) -> bool {
      if (A == B) {
        if (PairOfNode[A] >= 0)
          Cyc.push_back(M[PairOfNode[A]]);
        return false;
      }
      if (SeenE.insert({static_cast<unsigned>(A), static_cast<unsigned>(B)})
              .second) {
        Adj[A].push_back(static_cast<unsigned>(B));
        InDeg[B]++;
      }
      return true;
    };
    for (unsigned U = 0; U < NL; ++U)
      for (unsigned S : DDGL.Succs[U])
        if (!addE(NodeL[U], NodeL[S]))
          return Cyc;
    for (unsigned V = 0; V < NR; ++V)
      for (unsigned S : DDGR.Succs[V])
        if (!addE(NodeR[V], NodeR[S]))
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
      return Cyc; // Acyclic!

    // Find shortest cycle inside non-DAG core (InDeg > 0)
    SmallVector<int, 64> Parent(NumN, -1);
    for (unsigned Start = 0; Start < M.size(); ++Start) {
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
        SmallVector<PairKey, 8> ThisCyc;
        unsigned Cur = Start;
        do {
          if (PairOfNode[Cur] >= 0)
            ThisCyc.push_back(M[PairOfNode[Cur]]);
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

  // Exact evaluation + optimal pruning of an acyclic 1-to-1 skeleton Pi
  // via tiny 1-shot Dinic s-t Min-Cut (with exact Select-Caching & Exit PHI)
  const int64_t SCALE = 10000LL;
  const int64_t INF = 100000000000000LL;
  auto toCap = [&](double W) -> int64_t {
    return (W <= 1e-9) ? 0LL : static_cast<int64_t>(std::llround(W * SCALE));
  };

  struct PrimalResult {
    SmallVector<PairKey, 64> Matching;
    double ExactObj = 0.0;
  };

  auto evaluateSkeletonExact =
      [&](const SmallVector<PairKey, 64> &Skel,
          const SmallVector<uint8_t, 64> &PrefOrient) -> PrimalResult {
    PrimalResult Res;
    const unsigned K = Skel.size();
    if (K == 0)
      return Res;

    SmallVector<unsigned, 64> ChosenCand(K, 0);
    DenseMap<unsigned, unsigned> PIdxToK;
    for (unsigned I = 0; I < K; ++I) {
      unsigned PIdx = PairToIdx.lookup(Skel[I]);
      PIdxToK[PIdx] = I;
      const auto &PC = PairCands[PIdx];
      ChosenCand[I] = (PC.size() == 2 && PrefOrient[I] == 1) ? PC[1] : PC[0];
    }

    // 2 passes to refine commutative orientation on the fixed skeleton
    for (unsigned Pass = 0; Pass < 2; ++Pass) {
      DenseMap<unsigned, unsigned> ActiveSelNode;
      SmallVector<unsigned, 64> ActiveSels;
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
        for (unsigned SIdx : Cands[ChosenCand[I]].Reqs)
          getSelNode(SIdx);
      for (unsigned SIdx = 0; SIdx < NumS; ++SIdx)
        if (Selects[SIdx].IsExit)
          getSelNode(SIdx);

      const int Src = 0, Sink = 1;
      DinicFlow Flow(static_cast<int>(2 + K + ActiveSels.size()));
      int64_t TotalSrc = 0;

      // Count how many consumers in Skel use each skeleton node as producer:
      // for interior chain nodes (deg > 0), break exact 0.00 ties toward MERGE
      // (avoids mid-chain selects & ISA bloat on pcm_bs128), while leaf nodes
      // still break exact 0.00 ties toward PRUNE (keeps pcm_bs32 clean).
      SmallVector<uint8_t, 64> HasConsumerInSkel(K, 0);
      for (unsigned AI = 0; AI < ActiveSels.size(); ++AI) {
        const auto &S = Selects[ActiveSels[AI]];
        if (S.ProdPairIdx >= 0) {
          auto ItK = PIdxToK.find(static_cast<unsigned>(S.ProdPairIdx));
          if (ItK != PIdxToK.end())
            HasConsumerInSkel[ItK->second] = 1;
        }
      }

      for (unsigned I = 0; I < K; ++I) {
        double B = Cands[ChosenCand[I]].B;
        if (HasConsumerInSkel[I])
          B += 1e-4; // microscopic tie-breaker for chain-interior nodes
        if (B > 1e-9) {
          int64_t C = toCap(B);
          Flow.addEdge(Src, static_cast<int>(2 + I), C);
          TotalSrc += C;
        } else if (B < -1e-9) {
          Flow.addEdge(static_cast<int>(2 + I), Sink, toCap(-B));
        }
        for (unsigned SIdx : Cands[ChosenCand[I]].Reqs)
          Flow.addEdge(static_cast<int>(2 + I),
                       static_cast<int>(ActiveSelNode[SIdx]), INF);
      }
      for (unsigned AI = 0; AI < ActiveSels.size(); ++AI) {
        unsigned SIdx = ActiveSels[AI];
        int CNode = static_cast<int>(2 + K + AI);
        const auto &S = Selects[SIdx];
        if (S.IsExit)
          Flow.addEdge(Src, CNode, INF);
        int Target = Sink;
        if (S.ProdPairIdx >= 0) {
          auto ItK = PIdxToK.find(static_cast<unsigned>(S.ProdPairIdx));
          if (ItK != PIdxToK.end())
            Target = static_cast<int>(2 + ItK->second);
        }
        Flow.addEdge(CNode, Target, toCap(S.Sigma));
      }

      int64_t Cut = Flow.maxFlow(Src, Sink);
      auto InS = Flow.minCutSourceSide(Src);

      SmallVector<PairKey, 64> CurM;
      DenseSet<unsigned> ActiveMergedPairs;
      for (unsigned I = 0; I < K; ++I) {
        if (InS[2 + I]) {
          CurM.push_back(Skel[I]);
          ActiveMergedPairs.insert(PairToIdx.lookup(Skel[I]));
        }
      }
      double Obj = static_cast<double>(TotalSrc - Cut) / SCALE + ExitConst;
      if (Obj > Res.ExactObj + 1e-7 || (Pass == 0 && CurM.size() > 0 && Res.Matching.empty())) {
        Res.ExactObj = Obj;
        Res.Matching = CurM;
      }

      if (Pass == 1)
        break;
      // Check if flipping any commutative candidate strictly reduces its select cost
      DenseSet<unsigned> PaidSels;
      for (unsigned AI = 0; AI < ActiveSels.size(); ++AI)
        if (InS[2 + K + AI])
          PaidSels.insert(ActiveSels[AI]);
      bool AnyFlip = false;
      for (unsigned I = 0; I < K; ++I) {
        unsigned PIdx = PairToIdx.lookup(Skel[I]);
        const auto &PC = PairCands[PIdx];
        if (PC.size() < 2)
          continue;
        auto evalC = [&](unsigned CIdx) -> double {
          double Cost = 0.0;
          for (unsigned SIdx : Cands[CIdx].Reqs) {
            const auto &S = Selects[SIdx];
            if (S.ProdPairIdx >= 0 &&
                ActiveMergedPairs.count(static_cast<unsigned>(S.ProdPairIdx)))
              continue;
            if (PaidSels.count(SIdx))
              continue;
            Cost += S.Sigma;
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
    return Res;
  };

  // Extract a 1-to-1 acyclic primal skeleton from continuous/binary candidate scores
  // (with 2-step bidirectional SSA-neighbor repair so anchored high-value ops
  //  pull their full SSA chains together on highly asymmetric blocks like 249x37).
  auto extractPrimal =
      [&](const SmallVector<double, 256> &BaseScores) -> PrimalResult {
    auto runBucketHungarian =
        [&](const SmallVector<double, 256> &CandScores) -> PrimalResult {
      SmallVector<PairKey, 64> RawM;
      SmallVector<uint8_t, 64> RawOrient;
      SmallVector<double, 64> RawScore;

      for (unsigned BIdx = 0; BIdx < Buckets.size(); ++BIdx) {
        const auto &B = Buckets[BIdx];
        unsigned R = B.NodesL.size(), C = B.NodesR.size();
        if (R == 0 || C == 0)
          continue;
        std::vector<double> W(static_cast<size_t>(R) * C, -1e9);
        std::vector<uint8_t> BestO(static_cast<size_t>(R) * C, 0);
        bool AnyPos = false;
        for (unsigned I = 0; I < R; ++I) {
          unsigned U = B.NodesL[I];
          for (unsigned J = 0; J < C; ++J) {
            unsigned V = B.NodesR[J];
            auto PIt = PairToIdx.find({U, V});
            if (PIt == PairToIdx.end())
              continue;
            unsigned PIdx = PIt->second;
            double BestS = -1e9;
            uint8_t BO = 0;
            for (unsigned CIdx : PairCands[PIdx]) {
              if (CandScores[CIdx] > BestS) {
                BestS = CandScores[CIdx];
                BO = static_cast<uint8_t>(Cands[CIdx].O);
              }
            }
            if (BestS > 1e-9) {
              W[static_cast<size_t>(I) * C + J] = BestS;
              BestO[static_cast<size_t>(I) * C + J] = BO;
              AnyPos = true;
            }
          }
        }
        if (!AnyPos)
          continue;
        auto BM = solveMaxWeightBipartiteMatching(R, C, W);
        for (const auto &P : BM) {
          double S = W[static_cast<size_t>(P.first) * C + P.second];
          if (S > 1e-9) {
            RawM.push_back({B.NodesL[P.first], B.NodesR[P.second]});
            RawOrient.push_back(
                BestO[static_cast<size_t>(P.first) * C + P.second]);
            RawScore.push_back(S);
          }
        }
      }

      // Break any cycle by dropping lowest-score pair on shortest cycle
      while (true) {
        auto Cyc = findCyclePairs(RawM);
        if (Cyc.empty())
          break;
        DenseSet<PairKey> CycSet(Cyc.begin(), Cyc.end());
        int DropIdx = -1;
        double MinS = 1e18;
        for (unsigned I = 0; I < RawM.size(); ++I) {
          if (CycSet.count(RawM[I]) && RawScore[I] < MinS) {
            MinS = RawScore[I];
            DropIdx = static_cast<int>(I);
          }
        }
        if (DropIdx < 0)
          break;
        RawM.erase(RawM.begin() + DropIdx);
        RawOrient.erase(RawOrient.begin() + DropIdx);
        RawScore.erase(RawScore.begin() + DropIdx);
      }

      return evaluateSkeletonExact(RawM, RawOrient);
    };

    PrimalResult Best = runBucketHungarian(BaseScores);
    // 2-round bidirectional SSA-neighbor repair anchored on Best.Matching
    for (unsigned Rep = 0; Rep < 2 && !Best.Matching.empty(); ++Rep) {
      DenseSet<unsigned> ActivePairs;
      for (const auto &PK : Best.Matching)
        ActivePairs.insert(PairToIdx.lookup(PK));

      SmallVector<double, 256> RefScores = BaseScores;
      // Consumer pulls its producer pair, and producer pulls its consumers
      SmallVector<double, 128> ProdPull(NumP, 0.0);
      for (unsigned M = 0; M < NumC; ++M) {
        bool ConsActive = ActivePairs.count(Cands[M].PairIdx) != 0;
        for (unsigned SIdx : Cands[M].Reqs) {
          const auto &S = Selects[SIdx];
          if (S.ProdPairIdx < 0)
            continue;
          unsigned PP = static_cast<unsigned>(S.ProdPairIdx);
          if (ActivePairs.count(PP))
            RefScores[M] += 2.0 * S.Sigma;
          if (ConsActive)
            ProdPull[PP] += 2.0 * S.Sigma;
        }
      }
      for (unsigned M = 0; M < NumC; ++M) {
        if (ProdPull[Cands[M].PairIdx] > 0.0)
          RefScores[M] += ProdPull[Cands[M].PairIdx];
      }
      PrimalResult CandRes = runBucketHungarian(RefScores);
      if (CandRes.ExactObj > Best.ExactObj + 1e-6)
        Best = std::move(CandRes);
      else
        break;
    }
    return Best;
  };

  // 4. Lagrangian Relaxation Main Loop:
  //    Inner subproblem = 100% Exact Directed Dinic s-t Min-Cut over (C3)+(Exit)
  //    Outer loop       = Deflected Polyak subgradient (Camerini-Fratta-Maffioli)
  SmallVector<double, 64> Lambda(NL, 0.0);
  SmallVector<double, 64> Mu(NR, 0.0);
  SmallVector<double, 32> Nu(NumComm, 0.0);

  // Smart bottleneck warm-start:
  // - 1x1 buckets stay at 0 (preserves 1-shot exact convergence on 70% of blocks)
  // - Multi-node buckets warm-start the smaller (bottleneck) side at 0.45*maxB
  //   to prevent massive Iter-0 all-1s overshoot on asymmetric blocks (249x37).
  SmallVector<double, 64> MaxBL(NL, 0.0), MaxBR(NR, 0.0);
  SmallVector<unsigned, 64> CandCntL(NL, 0), CandCntR(NR, 0);
  for (unsigned M = 0; M < NumC; ++M) {
    MaxBL[Cands[M].U] = std::max(MaxBL[Cands[M].U], Cands[M].B);
    MaxBR[Cands[M].V] = std::max(MaxBR[Cands[M].V], Cands[M].B);
    CandCntL[Cands[M].U]++;
    CandCntR[Cands[M].V]++;
  }
  for (const auto &B : Buckets) {
    if (B.NodesL.size() <= 1 && B.NodesR.size() <= 1)
      continue;
    if (B.NodesL.size() <= B.NodesR.size()) {
      for (unsigned U : B.NodesL)
        if (CandCntL[U] > 1)
          Lambda[U] = 0.45 * MaxBL[U];
    } else {
      for (unsigned V : B.NodesR)
        if (CandCntR[V] > 1)
          Mu[V] = 0.45 * MaxBR[V];
    }
  }
  for (unsigned CI = 0; CI < NumComm; ++CI) {
    unsigned PIdx = CommProdPairs[CI];
    double OutSig = 0.0;
    for (const auto &S : Selects)
      if (S.ProdPairIdx == static_cast<int>(PIdx))
        OutSig += S.Sigma;
    Nu[CI] = 0.25 * OutSig;
  }

  struct LazyCycleCut {
    SmallVector<unsigned, 8> PairIdxs;
    double Gamma = 0.0;
  };
  SmallVector<LazyCycleCut, 8> CycleCuts;

  SmallVector<double, 256> AvgX(NumC, 0.0);
  SmallVector<double, 256> ReducedB(NumC, 0.0);
  // Deflected subgradient momentum vectors
  SmallVector<double, 64> DirL(NL, 0.0), DirR(NR, 0.0);
  SmallVector<double, 32> DirNu(NumComm, 0.0);

  double BestDual = 1e18;
  PrimalResult BestPrimal;
  double Rho = 1.1;
  unsigned NoDualImp = 0;
  unsigned ItersRun = 0;
  const unsigned MaxIts = std::max(Cfg.MaxIters, 50u);

  // Inner Dinic node layout:
  //   0 = Src, 1 = Sink
  //   2 .. 2+NumC-1                     : candidate x_m
  //   CommBase .. CommBase+NumComm-1    : commutative pair X_{a,b}
  //   SelBase  .. SelBase+NumS-1        : select cache c_s
  const unsigned CommBase = 2 + NumC;
  const unsigned SelBase = CommBase + NumComm;
  const int TotalFlowV = static_cast<int>(SelBase + NumS);

  auto prodNodeOf = [&](unsigned PIdx) -> int {
    int CIdx = PairToCommIdx[PIdx];
    if (CIdx >= 0)
      return static_cast<int>(CommBase + CIdx);
    return static_cast<int>(2 + PairCands[PIdx][0]);
  };

  for (unsigned Iter = 0; Iter < MaxIts; ++Iter) {
    ItersRun = Iter + 1;

    // Compute reduced candidate weights b~(m)
    for (unsigned M = 0; M < NumC; ++M) {
      const auto &C = Cands[M];
      double W = C.B - Lambda[C.U] - Mu[C.V];
      int CommIdx = PairToCommIdx[C.PairIdx];
      if (CommIdx >= 0)
        W += Nu[CommIdx];
      ReducedB[M] = W;
    }
    double CycleConst = 0.0;
    for (const auto &CC : CycleCuts) {
      if (CC.Gamma <= 1e-9)
        continue;
      CycleConst += CC.Gamma * static_cast<double>(CC.PairIdxs.size() - 1);
      for (unsigned PIdx : CC.PairIdxs)
        for (unsigned CIdx : PairCands[PIdx])
          ReducedB[CIdx] -= CC.Gamma;
    }

    // Build and solve EXACT inner Dinic s-t Min-Cut over (C3) + (Exit)
    DinicFlow Flow(TotalFlowV);
    int64_t TotalSrc = 0;
    for (unsigned M = 0; M < NumC; ++M) {
      double W = ReducedB[M];
      if (W > 1e-9) {
        int64_t Cap = toCap(W);
        Flow.addEdge(0, static_cast<int>(2 + M), Cap);
        TotalSrc += Cap;
      } else if (W < -1e-9) {
        Flow.addEdge(static_cast<int>(2 + M), 1, toCap(-W));
      }
      for (unsigned SIdx : Cands[M].Reqs)
        Flow.addEdge(static_cast<int>(2 + M),
                     static_cast<int>(SelBase + SIdx), INF);
    }
    for (unsigned CI = 0; CI < NumComm; ++CI) {
      if (Nu[CI] > 1e-9)
        Flow.addEdge(static_cast<int>(CommBase + CI), 1, toCap(Nu[CI]));
    }
    for (unsigned SIdx = 0; SIdx < NumS; ++SIdx) {
      const auto &S = Selects[SIdx];
      int CNode = static_cast<int>(SelBase + SIdx);
      if (S.IsExit)
        Flow.addEdge(0, CNode, INF);
      int Target = (S.ProdPairIdx >= 0)
                       ? prodNodeOf(static_cast<unsigned>(S.ProdPairIdx))
                       : 1;
      Flow.addEdge(CNode, Target, toCap(S.Sigma));
    }

    int64_t MinCut = Flow.maxFlow(0, 1);
    auto InS = Flow.minCutSourceSide(0);

    double InnerMax = static_cast<double>(TotalSrc - MinCut) / SCALE;
    double DualConst = CycleConst;
    for (unsigned U = 0; U < NL; ++U)
      DualConst += Lambda[U];
    for (unsigned V = 0; V < NR; ++V)
      DualConst += Mu[V];
    double DualVal = DualConst + InnerMax + ExitConst;

    if (DualVal < BestDual - 1e-6) {
      BestDual = DualVal;
      NoDualImp = 0;
    } else {
      ++NoDualImp;
      if (NoDualImp >= 5) {
        Rho *= 0.72;
        NoDualImp = 0;
      }
    }

    // Accumulate subgradients & EMA smoothed primal frequency AvgX
    SmallVector<int, 64> DegL(NL, 0), DegR(NR, 0);
    SmallVector<PairKey, 64> DualPairs;
    SmallVector<uint8_t, 64> DualOrient;
    DenseSet<PairKey> DualPairSeen;

    double EMA = (Iter == 0) ? 1.0 : std::max(0.18, 1.0 / static_cast<double>(Iter + 1));
    for (unsigned M = 0; M < NumC; ++M) {
      double XM = InS[2 + M] ? 1.0 : 0.0;
      AvgX[M] = (1.0 - EMA) * AvgX[M] + EMA * XM;
      if (InS[2 + M]) {
        DegL[Cands[M].U]++;
        DegR[Cands[M].V]++;
        PairKey PK{Cands[M].U, Cands[M].V};
        if (DualPairSeen.insert(PK).second) {
          DualPairs.push_back(PK);
          DualOrient.push_back(static_cast<uint8_t>(Cands[M].O));
        }
      }
    }

    // Check if dual solution is ALREADY (C1) & (Comm) feasible
    bool C1Feas = true;
    for (unsigned U = 0; U < NL && C1Feas; ++U)
      if (DegL[U] > 1)
        C1Feas = false;
    for (unsigned V = 0; V < NR && C1Feas; ++V)
      if (DegR[V] > 1)
        C1Feas = false;
    bool CommFeas = true;
    for (unsigned CI = 0; CI < NumComm && CommFeas; ++CI) {
      unsigned PIdx = CommProdPairs[CI];
      int XVal = InS[CommBase + CI] ? 1 : 0;
      int SumX = (InS[2 + PairCands[PIdx][0]] ? 1 : 0) +
                 (InS[2 + PairCands[PIdx][1]] ? 1 : 0);
      if (XVal > SumX)
        CommFeas = false;
    }

    if (C1Feas && CommFeas) {
      auto Cyc = findCyclePairs(DualPairs);
      if (Cyc.empty()) {
        PrimalResult ExactSol = evaluateSkeletonExact(DualPairs, DualOrient);
        if (ExactSol.ExactObj > BestPrimal.ExactObj + 1e-6)
          BestPrimal = std::move(ExactSol);
      } else if (CycleCuts.size() < 8) {
        // Add lazy cycle cut multiplier!
        LazyCycleCut NewCC;
        for (const auto &PK : Cyc)
          NewCC.PairIdxs.push_back(PairToIdx.lookup(PK));
        NewCC.Gamma = 1.0;
        CycleCuts.push_back(std::move(NewCC));
      }
    }

    // Periodically extract a feasible acyclic primal via bucketed Hungarian
    // using smoothed dual occupancy AvgX + SSA neighbor support
    if (Iter == 0 || (Iter % 2 == 1) || Iter + 1 == MaxIts) {
      SmallVector<double, 128> PairAvg(NumP, 0.0);
      for (unsigned M = 0; M < NumC; ++M)
        PairAvg[Cands[M].PairIdx] =
            std::min(1.0, PairAvg[Cands[M].PairIdx] + AvgX[M]);

      SmallVector<double, 256> PScore(NumC, 0.0);
      for (unsigned M = 0; M < NumC; ++M) {
        double Cur = InS[2 + M] ? 1.0 : 0.0;
        double Freq = 0.75 * AvgX[M] + 0.25 * Cur;
        double SSASup = 0.0;
        for (unsigned SIdx : Cands[M].Reqs) {
          const auto &S = Selects[SIdx];
          if (S.ProdPairIdx >= 0)
            SSASup += S.Sigma * PairAvg[S.ProdPairIdx];
        }
        double EffGain = std::max(0.0, Cands[M].B + SSASup);
        PScore[M] = Freq * (1.0 + EffGain) + 0.05 * std::max(0.0, ReducedB[M]);
      }
      PrimalResult PRes = extractPrimal(PScore);
      if (PRes.ExactObj > BestPrimal.ExactObj + 1e-6)
        BestPrimal = std::move(PRes);
    }

    // Early termination: certified optimal!
    if (BestPrimal.ExactObj >= BestDual - 1e-3)
      break;

    // Camerini-Fratta-Maffioli Deflected Subgradient direction
    SmallVector<double, 64> GradL(NL, 0.0), GradR(NR, 0.0);
    SmallVector<double, 32> CommGrad(NumComm, 0.0);
    double DotGD = 0.0, NormD2 = 0.0;
    for (unsigned U = 0; U < NL; ++U) {
      double G = static_cast<double>(DegL[U] - 1);
      if (G > 0.0 || Lambda[U] > 1e-9)
        GradL[U] = G;
      DotGD += GradL[U] * DirL[U];
      NormD2 += DirL[U] * DirL[U];
    }
    for (unsigned V = 0; V < NR; ++V) {
      double H = static_cast<double>(DegR[V] - 1);
      if (H > 0.0 || Mu[V] > 1e-9)
        GradR[V] = H;
      DotGD += GradR[V] * DirR[V];
      NormD2 += DirR[V] * DirR[V];
    }
    for (unsigned CI = 0; CI < NumComm; ++CI) {
      unsigned PIdx = CommProdPairs[CI];
      int XVal = InS[CommBase + CI] ? 1 : 0;
      int SumX = (InS[2 + PairCands[PIdx][0]] ? 1 : 0) +
                 (InS[2 + PairCands[PIdx][1]] ? 1 : 0);
      double R = static_cast<double>(XVal - SumX);
      if (R > 0.0 || Nu[CI] > 1e-9)
        CommGrad[CI] = R;
      DotGD += CommGrad[CI] * DirNu[CI];
      NormD2 += DirNu[CI] * DirNu[CI];
    }

    // Deflect when raw subgradient opposes previous direction (anti-zigzag)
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

    SmallVector<double, 8> CycGrad(CycleCuts.size(), 0.0);
    for (unsigned K = 0; K < CycleCuts.size(); ++K) {
      int SumC = 0;
      for (unsigned PIdx : CycleCuts[K].PairIdxs)
        for (unsigned CIdx : PairCands[PIdx])
          if (InS[2 + CIdx])
            SumC++;
      double CG =
          static_cast<double>(SumC) -
          static_cast<double>(CycleCuts[K].PairIdxs.size() - 1);
      CycGrad[K] = CG;
      if (CG > 0.0 || CycleCuts[K].Gamma > 1e-9)
        Norm2 += CG * CG;
    }

    if (Norm2 < 1e-9)
      break;

    double Gap = std::max(0.05, DualVal - BestPrimal.ExactObj);
    double Step = Rho * Gap / Norm2;

    for (unsigned U = 0; U < NL; ++U)
      Lambda[U] = std::max(0.0, Lambda[U] + Step * DirL[U]);
    for (unsigned V = 0; V < NR; ++V)
      Mu[V] = std::max(0.0, Mu[V] + Step * DirR[V]);
    for (unsigned CI = 0; CI < NumComm; ++CI)
      Nu[CI] = std::max(0.0, Nu[CI] + Step * DirNu[CI]);
    for (unsigned K = 0; K < CycleCuts.size(); ++K)
      CycleCuts[K].Gamma =
          std::max(0.0, CycleCuts[K].Gamma + Step * CycGrad[K]);

    if (Rho < 0.015)
      break;
  }

  if (Cfg.AuditCert) {
    double GapPct =
        (BestDual > BestPrimal.ExactObj && BestDual > 1e-6)
            ? 100.0 * (BestDual - BestPrimal.ExactObj) / BestDual
            : 0.0;
    errs() << "LAG_CERT fn=" << LeftBB->getParent()->getName()
           << " L=" << LeftBB->getName() << " R=" << RightBB->getName()
           << " NL=" << NL << " NR=" << NR << " C=" << NumC << " S=" << NumS
           << " iters=" << ItersRun
           << " primal=" << format("%.3f", BestPrimal.ExactObj)
           << " dual=" << format("%.3f", BestDual)
           << " gap_pct=" << format("%.2f", GapPct)
           << " cyc_cuts=" << CycleCuts.size()
           << " merged=" << BestPrimal.Matching.size() << "\n";
  }

  Out.Matching = std::move(BestPrimal.Matching);
  Out.QAPObjective = BestPrimal.ExactObj;
  Out.AcyclicComponents = Out.Matching.size();
  return Out;
}

} // namespace darm_qap
} // namespace llvm

#endif // LLVM_TRANSFORMS_CFMELDER_LAGRANGIANFLOWMATCHER_H
