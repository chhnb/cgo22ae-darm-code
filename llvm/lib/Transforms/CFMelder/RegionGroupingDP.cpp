//===- RegionGroupingDP.cpp - Unified Region-Level Interval DP -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "RegionGroupingDP.h"
#include "CFMelderUtils.h"
#include "DARMCostModel.h"
#include "RegionAnalyzer.h"
#include "RegionMelder.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/BasicAliasAnalysis.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
#include <chrono>
#include <functional>

using namespace llvm;

namespace {

static void canonicalizePHIOrder(Function &F) {
  DenseMap<const BasicBlock *, unsigned> BBOrder;
  unsigned Idx = 0;
  for (const BasicBlock &BB : F)
    BBOrder[&BB] = Idx++;
  for (BasicBlock &BB : F) {
    for (PHINode &PN : BB.phis()) {
      unsigned N = PN.getNumIncomingValues();
      if (N < 2)
        continue;
      bool Sorted = true;
      for (unsigned I = 1; I < N; ++I) {
        if (BBOrder[PN.getIncomingBlock(I - 1)] >
            BBOrder[PN.getIncomingBlock(I)]) {
          Sorted = false;
          break;
        }
      }
      if (Sorted)
        continue;
      SmallVector<std::pair<BasicBlock *, Value *>, 8> Entries;
      Entries.reserve(N);
      for (unsigned I = 0; I < N; ++I)
        Entries.push_back({PN.getIncomingBlock(I), PN.getIncomingValue(I)});
      std::stable_sort(
          Entries.begin(), Entries.end(),
          [&](const std::pair<BasicBlock *, Value *> &A,
              const std::pair<BasicBlock *, Value *> &B) {
            return BBOrder[A.first] < BBOrder[B.first];
          });
      for (unsigned I = 0; I < N; ++I) {
        PN.setIncomingBlock(I, Entries[I].first);
        PN.setIncomingValue(I, Entries[I].second);
      }
    }
  }
}

static bool simplifyFunctionLocal(Function &F,
                                  const TargetTransformInfo &TTI) {
  canonicalizePHIOrder(F);
  bool Changed = false;
  bool LocalChange = false;
  do {
    LocalChange = false;
    for (BasicBlock &BB : F) {
      if (simplifyCFG(&BB, TTI,
                      SimplifyCFGOptions()
                          .setSimplifyCondBranch(false)
                          .sinkCommonInsts(false)
                          .hoistCommonInsts(false))) {
        LocalChange = true;
        break;
      }
    }
    Changed |= LocalChange;
  } while (LocalChange);
  return Changed;
}

struct MatchSig {
  bool ReqRep = false;
  unsigned NumMatches = 0;
  SmallVector<std::pair<std::pair<const BasicBlock *, const BasicBlock *>,
                        std::pair<unsigned, unsigned>>,
              16>
      Pairs;
};

static MatchSig
buildMatchSig(RegionAnalyzer &MA,
              const DenseMap<const BasicBlock *, const BasicBlock *> *InvMap) {
  MatchSig Sig;
  Sig.ReqRep = MA.requireRegionReplication();
  Sig.NumMatches = MA.regionMatchSize();
  bool TryB2B = (MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
                 !Sig.ReqRep && !MA.getRegionMatchExitBlocks(0).first &&
                 !MA.getRegionMatchExitBlocks(0).second);
  for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
    if (!TryB2B && !MA.isRegionMatchProfitable(I))
      continue;
    auto Map = MA.getRegionMatch(I);
    for (auto &KV : Map) {
      const BasicBlock *BL = KV.first;
      const BasicBlock *BR = KV.second;
      const BasicBlock *KeyL = BL;
      const BasicBlock *KeyR = BR;
      if (InvMap) {
        auto ItL = InvMap->find(BL);
        auto ItR = InvMap->find(BR);
        KeyL = (ItL != InvMap->end()) ? ItL->second : nullptr;
        KeyR = (ItR != InvMap->end()) ? ItR->second : nullptr;
      }
      Sig.Pairs.push_back({{KeyL, KeyR}, {BL->size(), BR->size()}});
    }
  }
  std::sort(Sig.Pairs.begin(), Sig.Pairs.end());
  return Sig;
}

static bool sameMatchSig(const MatchSig &A, const MatchSig &B) {
  return A.ReqRep == B.ReqRep && A.NumMatches == B.NumMatches &&
         A.Pairs == B.Pairs;
}

static double evalTwoWayAt(
    BasicBlock *BB, DominatorTree &TDT, PostDominatorTree &TPDT, LoopInfo &TLI,
    const TargetTransformInfo &TTI, GPUDivergenceAnalysis *TGPUDA,
    AAResults *TAA, DARMProfileInfo *TProfile, bool ForceMerging,
    bool SkipUniformBranch, bool IsSandbox, StringRef OrigFnName,
    bool &OutUseOpaqueTail, std::string &OutKind, MatchSig &OutRMSig,
    RegionGroupingDPStats &Stats,
    const DenseMap<const BasicBlock *, const BasicBlock *> *InvMap = nullptr,
    double ReuseValB = -1.0, const MatchSig *ReuseSigB = nullptr,
    const std::string *ReuseKindB = nullptr, bool *OutReused = nullptr) {
  OutUseOpaqueTail = false;
  OutKind = "NONE";
  if (OutReused)
    *OutReused = false;

  double GainOT = 0.0;
  MultiWayPattern DummyPat;
  bool IsFullMW = MultiWayMelder::recognizePatternAt(
      BB, TDT, TPDT, TLI, TGPUDA, ForceMerging, DummyPat,
      /*AllowOverMaxArms=*/true);
  if (!IsFullMW) {
    double G = 0.0;
    if (MultiWayMelder::evaluateOpaqueTailAt(BB, TDT, TLI, TTI, TGPUDA, TAA,
                                             ForceMerging, TProfile, G,
                                             OrigFnName) &&
        G > 0.0) {
      GainOT = G;
    }
  }

  double GainRM = 0.0;
  std::string RMKind = "NONE";
  if (Utils::isValidMergeLocation(*BB, TPDT) &&
      (!SkipUniformBranch || !TGPUDA || ForceMerging ||
       TGPUDA->isDivergent(*BB->getTerminator()))) {
    RegionAnalyzer MA(BB, TDT, TPDT);
    MA.computeRegionMatch();
    bool TryB2B = (MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
                   !MA.requireRegionReplication() &&
                   !MA.getRegionMatchExitBlocks(0).first &&
                   !MA.getRegionMatchExitBlocks(0).second);
    if (MA.hasAnyProfitableMatch() || TryB2B) {
      OutRMSig = buildMatchSig(MA, InvMap);
      if (GainOT <= 0.0 && !MA.hasB2RCandidates() &&
          !MA.requireRegionReplication() && ReuseValB > 0.0 && ReuseSigB &&
          sameMatchSig(*ReuseSigB, OutRMSig)) {
        GainRM = ReuseValB;
        RMKind = ReuseKindB ? *ReuseKindB : "REUSED";
        if (OutReused)
          *OutReused = true;
        Stats.Reused++;
      } else {
        if (IsSandbox)
          Stats.Reevals++;
        Stats.OpCalls++;
        RegionMelder RM(MA, &TTI, TGPUDA, TAA, &TLI, TProfile);
        if (IsSandbox)
          RM.setSandboxDryRun(true, OrigFnName);
        for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
          if (!TryB2B && !MA.isRegionMatchProfitable(I))
            continue;
          double G = 0.0;
          const char *KStr = "NONE";
          if (RM.evaluateMergeGain(I, G, nullptr, &KStr) && G > 0.0) {
            GainRM += G;
            if (RMKind == "NONE")
              RMKind = KStr;
          }
        }
      }
    }
  }

  if (GainOT > GainRM + 1e-6) {
    OutUseOpaqueTail = true;
    OutKind = "OPAQUE_TAIL";
    return GainOT;
  }
  OutKind = RMKind;
  return GainRM;
}

/// Collect the maximal (shallowest) SESE tree nodes descending from RootBB that
/// lie strictly inside ArmBlocks.
static void collectArmChildNodes(
    BasicBlock *RootBB, const SmallPtrSetImpl<BasicBlock *> &ArmBlocks,
    const DenseMap<BasicBlock *, SmallVector<BasicBlock *, 4>> &AllChildren,
    SmallVectorImpl<BasicBlock *> &OutArmRoots) {
  std::function<void(BasicBlock *)> walk = [&](BasicBlock *Cur) {
    auto It = AllChildren.find(Cur);
    if (It == AllChildren.end())
      return;
    for (BasicBlock *Ch : It->second) {
      if (ArmBlocks.count(Ch)) {
        OutArmRoots.push_back(Ch);
      } else {
        walk(Ch);
      }
    }
  };
  walk(RootBB);
}

static std::string formatGroups(const SmallVectorImpl<IntervalGroupSpec> &Gs) {
  std::string S;
  raw_string_ostream OS(S);
  OS << "[";
  for (unsigned I = 0; I < Gs.size(); ++I) {
    if (I > 0)
      OS << ",";
    const auto &G = Gs[I];
    OS << "(" << G.Start << ".." << G.End << ":"
       << (G.UseBestVersion ? "best" : "orig");
    if (!G.OpKinds.empty()) {
      OS << ":";
      for (unsigned K = 0; K < G.OpKinds.size(); ++K) {
        if (K > 0)
          OS << "+";
        OS << G.OpKinds[K];
      }
    }
    OS << ")";
  }
  OS << "]";
  return OS.str();
}

} // namespace

bool RegionGroupingDP::applyStep(
    Function &TargetF, const TreePlanStep &Step, BasicBlock *MappedBB,
    DominatorTree &TDT, PostDominatorTree &TPDT, LoopInfo &TLI,
    const TargetTransformInfo &TTI, GPUDivergenceAnalysis *TGPUDA,
    AAResults *TAA, DARMProfileInfo *TProfile, bool ForceMerging,
    bool SkipUniformBranch, bool NoSimplifyCFG, bool IsSandbox,
    StringRef OrigFnName) {
  if (!MappedBB || MappedBB->getParent() != &TargetF)
    return false;

  bool DidMerge = false;
  switch (Step.Kind) {
  case TreeStepKind::IntervalGroup: {
    MultiWayPattern Pat;
    if (MultiWayMelder::recognizePatternAt(MappedBB, TDT, TPDT, TLI, TGPUDA,
                                           ForceMerging, Pat,
                                           /*AllowOverMaxArms=*/false)) {
      DidMerge = MultiWayMelder::applyIntervalGrouping(
          Pat, Step.Groups, TDT, TPDT, TLI, TTI, TGPUDA, TAA, ForceMerging,
          TProfile, IsSandbox, OrigFnName);
    }
    break;
  }
  case TreeStepKind::OpaqueTail: {
    DidMerge = MultiWayMelder::applyOpaqueTailAt(
        MappedBB, TDT, TPDT, TLI, TTI, TGPUDA, TAA, ForceMerging, TProfile,
        IsSandbox, OrigFnName);
    break;
  }
  case TreeStepKind::GreedyFallback: {
    const auto *Replay =
        Step.GreedyReplayPairs.empty() ? nullptr : &Step.GreedyReplayPairs;
    DidMerge = MultiWayMelder::applyGreedyFallbackAt(
        MappedBB, TDT, TPDT, TLI, TTI, TGPUDA, TAA, ForceMerging, TProfile,
        Replay, IsSandbox, OrigFnName);
    break;
  }
  case TreeStepKind::TwoWay: {
    if (!Utils::isValidMergeLocation(*MappedBB, TPDT))
      return false;
    if (SkipUniformBranch && TGPUDA && !ForceMerging &&
        !TGPUDA->isDivergent(*MappedBB->getTerminator()))
      return false;
    RegionAnalyzer MA(MappedBB, TDT, TPDT);
    MA.computeRegionMatch();
    bool TryDDGB2B = (MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
                      !MA.requireRegionReplication() &&
                      !MA.getRegionMatchExitBlocks(0).first &&
                      !MA.getRegionMatchExitBlocks(0).second);
    if (!MA.hasAnyProfitableMatch() && !TryDDGB2B)
      return false;
    for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
      if (!TryDDGB2B && !MA.isRegionMatchProfitable(I))
        continue;
      RegionMelder RM(MA, &TTI, TGPUDA, TAA, &TLI, TProfile);
      if (IsSandbox)
        RM.setSandboxDryRun(true, OrigFnName);
      if (RM.merge(I)) {
        DidMerge = true;
        MA.recomputeControlFlowAnalyses();
        break;
      }
    }
    break;
  }
  }

  if (DidMerge) {
    if (!NoSimplifyCFG) {
      if (simplifyFunctionLocal(TargetF, TTI)) {
        TDT.recalculate(TargetF);
        TPDT.recalculate(TargetF);
      }
    }
    TLI.releaseMemory();
    TLI.analyze(TDT);
  }
  return DidMerge;
}

bool RegionGroupingDP::checkPlanFeasibleInSandbox(
    Function &F, ArrayRef<TreePlanStep> Plan, const TargetTransformInfo &TTI,
    DARMProfileInfo *Profile, bool ForceMerging, bool SkipUniformBranch,
    bool NoSimplifyCFG, SpillChecker &SpillCheck, uint64_t *OutSpill) {
  if (!SpillCheck.isActive() || Plan.empty())
    return true;

  ValueToValueMapTy VMap;
  Function *TmpF = CloneFunction(&F, VMap);
  DARMProfileInfo TmpProfile;
  if (Profile && Profile->hasProfile())
    TmpProfile = Profile->cloneViaVMap(VMap);

  DominatorTree TmpDT(*TmpF);
  PostDominatorTree TmpPDT(*TmpF);
  LoopInfo TmpLI(TmpDT);
  TargetLibraryInfoImpl TLII(Triple(TmpF->getParent()->getTargetTriple()));
  TargetLibraryInfo TmpTLI(TLII);

  SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 32> ExecSteps;
  ExecSteps.reserve(Plan.size());
  for (const TreePlanStep &St : Plan) {
    if (auto *MappedBB = dyn_cast_or_null<BasicBlock>(VMap.lookup(St.BB)))
      ExecSteps.push_back({MappedBB, &St});
  }

  bool AnyApplied = false;
  for (auto &ES : ExecSteps) {
    auto *BB = dyn_cast_or_null<BasicBlock>(static_cast<Value *>(ES.first));
    if (!BB || BB->getParent() != TmpF)
      continue;
    AssumptionCache TmpAC(*TmpF);
    BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF, TmpTLI,
                         TmpAC, &TmpDT);
    AAResults TmpAA(TmpTLI);
    TmpAA.addAAResult(TmpBAA);
    std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
    if (TTI.hasBranchDivergence())
      TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(*TmpF, TmpDT, TmpPDT,
                                                         TmpLI, TTI);
    if (applyStep(*TmpF, *ES.second, BB, TmpDT, TmpPDT, TmpLI, TTI,
                  TmpGPUDA.get(), &TmpAA,
                  TmpProfile.hasProfile() ? &TmpProfile : nullptr, ForceMerging,
                  SkipUniformBranch, NoSimplifyCFG, /*IsSandbox=*/true,
                  F.getName())) {
      AnyApplied = true;
    }
  }

  bool Feasible = true;
  if (AnyApplied)
    Feasible = SpillCheck.isFeasible(*TmpF, F.getName(), OutSpill);
  TmpF->eraseFromParent();
  return Feasible;
}

static RegionGroupingNodeResult selectFirstFeasibleCandidate(
    Function &F, SmallVectorImpl<RegionGroupingCandidate> &Cands,
    unsigned NumDirectChildren, const TargetTransformInfo &TTI,
    DARMProfileInfo *Profile, bool ForceMerging, bool SkipUniformBranch,
    bool NoSimplifyCFG, SpillChecker *SpillCheck) {
  auto candPriority = [](char Ch) -> int {
    switch (Ch) {
    case 'c':
      return 4;
    case 'b':
      return 3;
    case 'm':
      return 2;
    case 'a':
      return 1;
    default:
      return 0;
    }
  };
  std::stable_sort(
      Cands.begin(), Cands.end(),
      [&](const RegionGroupingCandidate &A, const RegionGroupingCandidate &B) {
        if (std::abs(A.Gain - B.Gain) > 1e-9)
          return A.Gain > B.Gain;
        return candPriority(A.ChoiceChar) > candPriority(B.ChoiceChar);
      });

  RegionGroupingNodeResult Res;
  if (!SpillCheck || !SpillCheck->isActive()) {
    if (!Cands.empty()) {
      Res.BestGain = Cands[0].Gain;
      Res.BestPlan = Cands[0].Plan;
      Res.MergedAtNode = Cands[0].MergedAtNode;
      Res.ChoiceChar = Cands[0].ChoiceChar;
      for (const auto &C : Cands)
        Res.RankedCandidates.push_back(C);
    }
    return Res;
  }

  unsigned ChosenIdx = Cands.size();
  for (unsigned I = 0; I < Cands.size(); ++I) {
    const auto &Cand = Cands[I];
    bool Feasible = true;
    if (Cand.Plan.empty()) {
      Feasible = true;
    } else if (!Cand.MergedAtNode && NumDirectChildren <= 1) {
      // Single-child (a) plan was already verified feasible when that child
      // was solved bottom-up.
      Feasible = true;
    } else {
      Feasible = RegionGroupingDP::checkPlanFeasibleInSandbox(
          F, Cand.Plan, TTI, Profile, ForceMerging, SkipUniformBranch,
          NoSimplifyCFG, *SpillCheck);
    }
    if (Feasible) {
      ChosenIdx = I;
      break;
    }
    SpillCheck->recordInfeasibleCand(1);
  }

  if (ChosenIdx < Cands.size()) {
    Res.BestGain = Cands[ChosenIdx].Gain;
    Res.BestPlan = Cands[ChosenIdx].Plan;
    Res.MergedAtNode = Cands[ChosenIdx].MergedAtNode;
    Res.ChoiceChar = Cands[ChosenIdx].ChoiceChar;
    for (unsigned I = ChosenIdx; I < Cands.size(); ++I)
      Res.RankedCandidates.push_back(Cands[I]);
  }
  return Res;
}

RegionGroupingNodeResult RegionGroupingDP::solveNode(
    Function &F, BasicBlock *NodeBB, DominatorTree &DT, PostDominatorTree &PDT,
    LoopInfo &LI, const TargetTransformInfo &TTI, GPUDivergenceAnalysis *GPUDA,
    AAResults *AA, DARMProfileInfo *Profile, bool ForceMerging,
    bool SkipUniformBranch, bool NoSimplifyCFG, bool EmitAudit,
    const DenseMap<BasicBlock *, double> &NodeDP,
    const DenseMap<BasicBlock *, SmallVector<TreePlanStep, 16>> &NodeBestPlan,
    const SmallVectorImpl<BasicBlock *> &DirectChildren,
    const DenseMap<BasicBlock *, SmallVector<BasicBlock *, 4>> &AllChildren,
    RegionGroupingDPStats &Stats, SpillChecker *SpillCheck) {
  Stats.TotalNodes++;
  const DataLayout &DL = F.getParent()->getDataLayout();
  const bool IsNVPTX = Triple(F.getParent()->getTargetTriple()).isNVPTX();
  auto NodeT0 = std::chrono::steady_clock::now();

  // -------------------------------------------------------------------------
  // 1. Multi-way (n >= 3) Interval DP (Steps 5.1–5.6, 5.9)
  // -------------------------------------------------------------------------
  MultiWayPattern MWPat;
  bool HasMW = MultiWayMelder::recognizePatternAt(
      NodeBB, DT, PDT, LI, GPUDA, ForceMerging, MWPat,
      /*AllowOverMaxArms=*/true);

  bool HasFlatSol = false;
  double FlatGain = 0.0;
  SmallVector<TreePlanStep, 16> FlatPlan;
  SmallVector<IntervalGroupSpec, 8> FlatGroups;
  SmallVector<RegionGroupingCandidate, 8> FlatAltCandidates;

  if (HasMW) {
    unsigned N = MWPat.Arms.size();
    Stats.MultiWayNodes++;
    Stats.ArmCountHist[N]++;

    if (MWPat.ExceededMaxArms) {
      // Step 5.9: n > 16 fallback to existing greedy trajectory search.
      Stats.GreedyFallbacks++;
      double GreedyGain = 0.0;
      SmallVector<std::pair<unsigned, unsigned>, 16> WinPairs;
      if (MultiWayMelder::evaluateGreedyFallbackAt(
              NodeBB, DT, PDT, LI, TTI, GPUDA, AA, ForceMerging, Profile,
              GreedyGain, &WinPairs, F.getName()) &&
          GreedyGain > 0.0 && !WinPairs.empty()) {
        HasFlatSol = true;
        FlatGain = GreedyGain;
        TreePlanStep St;
        St.BB = NodeBB;
        St.Kind = TreeStepKind::GreedyFallback;
        St.GreedyReplayPairs = std::move(WinPairs);
        FlatPlan.push_back(std::move(St));
      }
      if (EmitAudit) {
        errs() << "AUDIT_GROUPDP fn=" << F.getName()
               << " BB=" << NodeBB->getName()
               << " kind=" << (MWPat.IsSwitch ? "switch" : "ladder")
               << " n=" << N << " fallback=greedy_over_16"
               << " gain=" << format("%.2f", FlatGain) << "\n";
      }
    } else {
      // Step 5.2: Collect per-arm internal optimal plans (best(A_k)).
      SmallVector<double, 16> ArmBestGain(N, 0.0);
      SmallVector<SmallVector<TreePlanStep, 8>, 16> ArmBestPlan(N);
      for (unsigned K = 0; K < N; ++K) {
        SmallPtrSet<BasicBlock *, 16> ArmSet(MWPat.Arms[K].RegionBlocks.begin(),
                                             MWPat.Arms[K].RegionBlocks.end());
        if (ArmSet.empty())
          continue;
        SmallVector<BasicBlock *, 8> ArmChildRoots;
        collectArmChildNodes(NodeBB, ArmSet, AllChildren, ArmChildRoots);
        for (BasicBlock *Ch : ArmChildRoots) {
          auto ItG = NodeDP.find(Ch);
          if (ItG != NodeDP.end())
            ArmBestGain[K] += ItG->second;
          auto ItP = NodeBestPlan.find(Ch);
          if (ItP != NodeBestPlan.end())
            ArmBestPlan[K].append(ItP->second.begin(), ItP->second.end());
        }
      }

      // Step 5.5: Additive per-interval sequential dispatch cost Disp[l][r].
      double OrigDisp = 0.0;
      SmallVector<SmallVector<double, 16>, 16> Disp;
      MultiWayMelder::computeIntervalDispatchTable(MWPat, Profile, DL, IsNVPTX,
                                                   OrigDisp, Disp);

      // Step 5.4: Group gain table g[i][j] (0 <= i <= j < N), trying both
      // v = orig and v = best (skipping best when arms [i..N-1] have no inner
      // child plans).
      SmallVector<SmallVector<double, 16>, 16> GVal(
          N, SmallVector<double, 16>(N, -1e30));
      SmallVector<SmallVector<bool, 16>, 16> GUseBest(
          N, SmallVector<bool, 16>(N, false));
      SmallVector<SmallVector<SmallVector<std::string, 8>, 16>, 16> GStepKinds(
          N, SmallVector<SmallVector<std::string, 8>, 16>(N));

      for (unsigned K = 0; K < N; ++K) {
        GVal[K][K] = ArmBestGain[K];
        GUseBest[K][K] = !ArmBestPlan[K].empty();
      }

      unsigned LocalOpCalls = 0;
      unsigned LocalSandboxes = 0;

      auto runRowSandbox = [&](unsigned StartI, bool UseBest) {
        Stats.Sandboxes++;
        LocalSandboxes++;
        ValueToValueMapTy VMap;
        Function *TmpF = CloneFunction(&F, VMap);
        DARMProfileInfo TmpProfile;
        if (Profile && Profile->hasProfile())
          TmpProfile = Profile->cloneViaVMap(VMap);

        WeakTrackingVH TmpNodeVH = VMap[NodeBB];
        DominatorTree TmpDT(*TmpF);
        PostDominatorTree TmpPDT(*TmpF);
        LoopInfo TmpLI(TmpDT);
        TargetLibraryInfoImpl TLII(
            Triple(TmpF->getParent()->getTargetTriple()));
        TargetLibraryInfo TmpTLI(TLII);

        if (UseBest) {
          SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 16>
              StepsToRun;
          for (unsigned K = StartI; K < N; ++K) {
            for (const TreePlanStep &St : ArmBestPlan[K])
              StepsToRun.push_back({VMap[St.BB], &St});
          }
          for (auto &CS : StepsToRun) {
            auto *TmpBB =
                dyn_cast_or_null<BasicBlock>(static_cast<Value *>(CS.first));
            if (!TmpBB || TmpBB->getParent() != TmpF)
              continue;
            AssumptionCache TmpAC(*TmpF);
            BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF,
                                 TmpTLI, TmpAC, &TmpDT);
            AAResults TmpAA(TmpTLI);
            TmpAA.addAAResult(TmpBAA);
            std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
            if (TTI.hasBranchDivergence())
              TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(
                  *TmpF, TmpDT, TmpPDT, TmpLI, TTI);
            applyStep(*TmpF, *CS.second, TmpBB, TmpDT, TmpPDT, TmpLI, TTI,
                      TmpGPUDA.get(), &TmpAA,
                      TmpProfile.hasProfile() ? &TmpProfile : nullptr,
                      ForceMerging, SkipUniformBranch, NoSimplifyCFG,
                      /*IsSandbox=*/true, F.getName());
          }
        }

        if (auto *TmpNode = dyn_cast_or_null<BasicBlock>(
                static_cast<Value *>(TmpNodeVH))) {
          if (TmpNode->getParent() == TmpF) {
            AssumptionCache TmpAC(*TmpF);
            BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF,
                                 TmpTLI, TmpAC, &TmpDT);
            AAResults TmpAA(TmpTLI);
            TmpAA.addAAResult(TmpBAA);
            MultiWayPattern TmpPat;
            if (MultiWayMelder::recognizePatternAt(
                    TmpNode, TmpDT, TmpPDT, TmpLI, nullptr, /*Force=*/true,
                    TmpPat, /*AllowOverMaxArms=*/false) &&
                TmpPat.Arms.size() == N) {
              IntervalRowResult Row = MultiWayMelder::evaluateIntervalRowInSandbox(
                  TmpPat, StartI, TmpDT, TmpPDT, TmpLI, TTI, &TmpAA,
                  TmpProfile.hasProfile() ? &TmpProfile : nullptr, F.getName());
              Stats.OpCalls += Row.NumOpCalls;
              LocalOpCalls += Row.NumOpCalls;
              double CumInner = 0.0;
              if (UseBest)
                CumInner = ArmBestGain[StartI];
              for (unsigned J = StartI + 1; J < N; ++J) {
                if (UseBest)
                  CumInner += ArmBestGain[J];
                if (!Row.Feasible[J])
                  continue;
                double CandG = CumInner + Row.CumOpGain[J];
                if (CandG > GVal[StartI][J] + 1e-9) {
                  GVal[StartI][J] = CandG;
                  GUseBest[StartI][J] = UseBest;
                  GStepKinds[StartI][J] = Row.StepKinds[J];
                }
              }
            }
          }
        }
        TmpF->eraseFromParent();
      };

      for (unsigned I = 0; I + 1 < N; ++I) {
        runRowSandbox(I, /*UseBest=*/false);
        bool AnyInnerPlan = false;
        for (unsigned K = I; K < N; ++K) {
          if (!ArmBestPlan[K].empty()) {
            AnyInnerPlan = true;
            break;
          }
        }
        if (AnyInnerPlan)
          runRowSandbox(I, /*UseBest=*/true);
      }

      // Step 5.6: Exact 1D Interval DP
      //   Best[0] = 0
      //   Best[i] = max_{0 <= j < i} [ Best[j] + g[j][i-1] - Disp[j][i-1] ]
      SmallVector<double, 17> Best(N + 1, -1e30);
      SmallVector<unsigned, 17> Prev(N + 1, 0);
      Best[0] = 0.0;
      for (unsigned I = 1; I <= N; ++I) {
        for (unsigned J = 0; J < I; ++J) {
          if (GVal[J][I - 1] <= -1e20)
            continue;
          double Cand = Best[J] + GVal[J][I - 1] - Disp[J][I - 1];
          if (Cand > Best[I] + 1e-9) {
            Best[I] = Cand;
            Prev[I] = J;
          }
        }
      }

      double UnmergedBest = 0.0;
      for (unsigned K = 0; K < N; ++K)
        UnmergedBest += GVal[K][K] - Disp[K][K];

      double NetBestGain = Best[N] + OrigDisp;
      double UnmergedGain = UnmergedBest + OrigDisp;

      // Reconstruct groups by backtracking from N.
      SmallVector<IntervalGroupSpec, 8> BackGroups;
      unsigned Cur = N;
      bool AnyGroupMerged = false;
      while (Cur > 0) {
        unsigned J = Prev[Cur];
        IntervalGroupSpec GS;
        GS.Start = J;
        GS.End = Cur - 1;
        GS.UseBestVersion = GUseBest[J][Cur - 1];
        GS.OpKinds = GStepKinds[J][Cur - 1];
        if (GS.End > GS.Start)
          AnyGroupMerged = true;
        BackGroups.push_back(std::move(GS));
        Cur = J;
      }
      std::reverse(BackGroups.begin(), BackGroups.end());

      const DARMCostModel &CM = getDARMCostModel();
      double IncrementalOverUnmerged = NetBestGain - UnmergedGain;
      if (AnyGroupMerged && CM.isProfitableGain(IncrementalOverUnmerged)) {
        HasFlatSol = true;
        FlatGain = NetBestGain;
        FlatGroups = std::move(BackGroups);
        for (const auto &G : FlatGroups) {
          if (G.Start == G.End || G.UseBestVersion) {
            for (unsigned K = G.Start; K <= G.End; ++K)
              FlatPlan.append(ArmBestPlan[K].begin(), ArmBestPlan[K].end());
          }
        }
        TreePlanStep St;
        St.BB = NodeBB;
        St.Kind = TreeStepKind::IntervalGroup;
        St.Groups = FlatGroups;
        FlatPlan.push_back(std::move(St));

        // If SpillCheck is active, also generate up to 4 lower-gain alternative
        // interval partitions by iteratively banning the largest merged
        // interval so in-DP spill checking can fall back cleanly to smaller
        // clusterings if the top partition spills.
        if (SpillCheck && SpillCheck->isActive()) {
          auto WorkGVal = GVal;
          SmallVector<IntervalGroupSpec, 8> CurGroups = FlatGroups;
          for (unsigned Alt = 0; Alt < 4; ++Alt) {
            unsigned BanL = 0, BanR = 0, BestSpan = 0;
            for (const auto &G : CurGroups) {
              if (G.End > G.Start && (G.End - G.Start) > BestSpan) {
                BestSpan = G.End - G.Start;
                BanL = G.Start;
                BanR = G.End;
              }
            }
            if (BestSpan == 0)
              break;
            WorkGVal[BanL][BanR] = -1e30;
            SmallVector<double, 17> ABest(N + 1, -1e30);
            SmallVector<unsigned, 17> APrev(N + 1, 0);
            ABest[0] = 0.0;
            for (unsigned I = 1; I <= N; ++I) {
              for (unsigned J = 0; J < I; ++J) {
                if (WorkGVal[J][I - 1] <= -1e20)
                  continue;
                double CandV = ABest[J] + WorkGVal[J][I - 1] - Disp[J][I - 1];
                if (CandV > ABest[I] + 1e-9) {
                  ABest[I] = CandV;
                  APrev[I] = J;
                }
              }
            }
            double AltNet = ABest[N] + OrigDisp;
            SmallVector<IntervalGroupSpec, 8> AltGroups;
            unsigned ACur = N;
            bool AltMerged = false;
            while (ACur > 0) {
              unsigned J = APrev[ACur];
              IntervalGroupSpec GS;
              GS.Start = J;
              GS.End = ACur - 1;
              GS.UseBestVersion = GUseBest[J][ACur - 1];
              GS.OpKinds = GStepKinds[J][ACur - 1];
              if (GS.End > GS.Start)
                AltMerged = true;
              AltGroups.push_back(std::move(GS));
              ACur = J;
            }
            std::reverse(AltGroups.begin(), AltGroups.end());
            if (!AltMerged || !CM.isProfitableGain(AltNet - UnmergedGain))
              break;
            RegionGroupingCandidate AC;
            AC.Gain = AltNet;
            AC.MergedAtNode = true;
            AC.ChoiceChar = 'm';
            for (const auto &G : AltGroups) {
              if (G.Start == G.End || G.UseBestVersion) {
                for (unsigned K = G.Start; K <= G.End; ++K)
                  AC.Plan.append(ArmBestPlan[K].begin(), ArmBestPlan[K].end());
              }
            }
            TreePlanStep ASt;
            ASt.BB = NodeBB;
            ASt.Kind = TreeStepKind::IntervalGroup;
            ASt.Groups = AltGroups;
            AC.Plan.push_back(std::move(ASt));
            FlatAltCandidates.push_back(std::move(AC));
            CurGroups = std::move(AltGroups);
          }
        }
      } else {
        FlatGain = UnmergedGain;
      }

      if (EmitAudit) {
        std::string GStr;
        raw_string_ostream GOS(GStr);
        GOS << "{";
        bool First = true;
        for (unsigned I = 0; I < N; ++I) {
          for (unsigned J = I + 1; J < N; ++J) {
            if (GVal[I][J] <= -1e20)
              continue;
            if (!First)
              GOS << ",";
            First = false;
            GOS << I << ".." << J << "=" << format("%.1f", GVal[I][J]) << "/"
                << format("%.1f", Disp[I][J]);
          }
        }
        GOS << "}";
        errs() << "AUDIT_GROUPDP fn=" << F.getName()
               << " BB=" << NodeBB->getName()
               << " kind=" << (MWPat.IsSwitch ? "switch" : "ladder")
               << " n=" << N << " ops=" << LocalOpCalls
               << " sandboxes=" << LocalSandboxes
               << " g=" << GOS.str()
               << " groups=" << (HasFlatSol ? formatGroups(FlatGroups) : "[unmerged]")
               << " gain=" << format("%.2f", FlatGain)
               << " unmerged=" << format("%.2f", UnmergedGain) << "\n";
      }
    }
  }

  // If NodeBB is a SwitchInst (not a 2-way branch), rank and select first
  // spill-feasible candidate.
  if (HasMW && MWPat.IsSwitch) {
    SmallVector<RegionGroupingCandidate, 8> SwCands;
    if (HasFlatSol) {
      RegionGroupingCandidate C;
      C.Gain = FlatGain;
      C.Plan = std::move(FlatPlan);
      C.MergedAtNode = true;
      C.ChoiceChar = 'm';
      SwCands.push_back(std::move(C));
      for (auto &AC : FlatAltCandidates)
        SwCands.push_back(std::move(AC));
    }
    double SumC = 0.0;
    SmallVector<TreePlanStep, 16> ChildPlan;
    for (BasicBlock *Ch : DirectChildren) {
      SumC += NodeDP.lookup(Ch);
      auto It = NodeBestPlan.find(Ch);
      if (It != NodeBestPlan.end())
        ChildPlan.append(It->second.begin(), It->second.end());
    }
    if (SumC > 0.0 && !ChildPlan.empty()) {
      RegionGroupingCandidate CA;
      CA.Gain = SumC;
      CA.Plan = std::move(ChildPlan);
      CA.MergedAtNode = false;
      CA.ChoiceChar = 'a';
      SwCands.push_back(std::move(CA));
    }
    RegionGroupingCandidate SkipC;
    SkipC.Gain = 0.0;
    SkipC.MergedAtNode = false;
    SkipC.ChoiceChar = 'a';
    SwCands.push_back(std::move(SkipC));

    RegionGroupingNodeResult Res = selectFirstFeasibleCandidate(
        F, SwCands, DirectChildren.size(), TTI, Profile, ForceMerging,
        SkipUniformBranch, NoSimplifyCFG, SpillCheck);
    auto NodeT1 = std::chrono::steady_clock::now();
    Stats.TotalEvalMs +=
        std::chrono::duration<double, std::milli>(NodeT1 - NodeT0).count();
    return Res;
  }

  // -------------------------------------------------------------------------
  // 2. Two-way (n = 2) Interval DP (unifies Options (a), (b), (c))
  //    Also serves as the nested representation for else-if ladders (Step 5.8).
  // -------------------------------------------------------------------------
  if (!HasMW)
    Stats.ArmCountHist[2]++;

  // [0..0] + [1..1] (unmerged at U): sum of optimal direct child plans.
  double ValA = 0.0;
  SmallVector<TreePlanStep, 16> PlanA;
  for (BasicBlock *Ch : DirectChildren) {
    ValA += NodeDP.lookup(Ch);
    auto It = NodeBestPlan.find(Ch);
    if (It != NodeBestPlan.end())
      PlanA.append(It->second.begin(), It->second.end());
  }

  // [0..1] version = orig (Option (b)): evaluate directly on F (0 clones).
  bool UseOT_B = false;
  std::string KindB;
  MatchSig SigB;
  double ValB = evalTwoWayAt(NodeBB, DT, PDT, LI, TTI, GPUDA, AA, Profile,
                             ForceMerging, SkipUniformBranch,
                             /*IsSandbox=*/false, F.getName(), UseOT_B, KindB,
                             SigB, Stats);

  // [0..1] version = best (Option (c)): apply PlanA in 1 sandbox clone, then
  // re-evaluate NodeBB (with MatchSig reuse).
  double PostGainC = 0.0;
  double ValC = -1.0;
  bool UseOT_C = false;
  std::string KindC = "NONE";
  bool ReusedMatch = false;
  double EvalCMs = 0.0;
  if (!PlanA.empty()) {
    auto T0 = std::chrono::steady_clock::now();
    Stats.Sandboxes++;
    ValueToValueMapTy VMap;
    Function *TmpF = CloneFunction(&F, VMap);
    DARMProfileInfo TmpProfile;
    if (Profile && Profile->hasProfile())
      TmpProfile = Profile->cloneViaVMap(VMap);
    DenseMap<const BasicBlock *, const BasicBlock *> InvBBMap;
    for (const BasicBlock &OrigBB : F) {
      auto It = VMap.find(&OrigBB);
      if (It != VMap.end())
        if (auto *TmpBB = dyn_cast_or_null<BasicBlock>(
                static_cast<Value *>(It->second)))
          InvBBMap[TmpBB] = &OrigBB;
    }
    WeakTrackingVH TmpUVH = VMap[NodeBB];
    SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 16> TmpSteps;
    TmpSteps.reserve(PlanA.size());
    for (const TreePlanStep &St : PlanA)
      TmpSteps.push_back({VMap[St.BB], &St});

    DominatorTree TmpDT(*TmpF);
    PostDominatorTree TmpPDT(*TmpF);
    LoopInfo TmpLI(TmpDT);
    TargetLibraryInfoImpl TLII(Triple(TmpF->getParent()->getTargetTriple()));
    TargetLibraryInfo TmpTLI(TLII);

    for (auto &CS : TmpSteps) {
      auto *TmpBB =
          dyn_cast_or_null<BasicBlock>(static_cast<Value *>(CS.first));
      if (!TmpBB || TmpBB->getParent() != TmpF)
        continue;
      AssumptionCache TmpAC(*TmpF);
      BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF, TmpTLI,
                           TmpAC, &TmpDT);
      AAResults TmpAA(TmpTLI);
      TmpAA.addAAResult(TmpBAA);
      std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
      if (TTI.hasBranchDivergence())
        TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(*TmpF, TmpDT, TmpPDT,
                                                           TmpLI, TTI);
      applyStep(*TmpF, *CS.second, TmpBB, TmpDT, TmpPDT, TmpLI, TTI,
                TmpGPUDA.get(), &TmpAA,
                TmpProfile.hasProfile() ? &TmpProfile : nullptr, ForceMerging,
                SkipUniformBranch, NoSimplifyCFG, /*IsSandbox=*/true,
                F.getName());
    }

    if (auto *TmpU =
            dyn_cast_or_null<BasicBlock>(static_cast<Value *>(TmpUVH))) {
      if (TmpU->getParent() == TmpF) {
        AssumptionCache TmpAC(*TmpF);
        BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF, TmpTLI,
                             TmpAC, &TmpDT);
        AAResults TmpAA(TmpTLI);
        TmpAA.addAAResult(TmpBAA);
        std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
        if (TTI.hasBranchDivergence())
          TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(
              *TmpF, TmpDT, TmpPDT, TmpLI, TTI);
        MatchSig SigC;
        PostGainC = evalTwoWayAt(
            TmpU, TmpDT, TmpPDT, TmpLI, TTI, TmpGPUDA.get(), &TmpAA,
            TmpProfile.hasProfile() ? &TmpProfile : nullptr, ForceMerging,
            SkipUniformBranch, /*IsSandbox=*/true, F.getName(), UseOT_C, KindC,
            SigC, Stats, &InvBBMap, UseOT_B ? -1.0 : ValB,
            UseOT_B ? nullptr : &SigB, &KindB, &ReusedMatch);
      }
    }
    TmpF->eraseFromParent();
    auto T1 = std::chrono::steady_clock::now();
    EvalCMs = std::chrono::duration<double, std::milli>(T1 - T0).count();
    if (PostGainC > 0.0)
      ValC = ValA + PostGainC;
  }

  // Assemble ALL candidate options at U ((c), (b), (a), flattened multi-way
  // interval groupings for else-if ladders, and empty skip), rank descending
  // by Gain, and select the first spill-feasible candidate in-DP (v4.2c).
  SmallVector<RegionGroupingCandidate, 8> AllCands;
  if (ValC > 0.0 && PostGainC > 0.0) {
    RegionGroupingCandidate CC;
    CC.Gain = ValC;
    CC.Plan = PlanA;
    TreePlanStep St;
    St.BB = NodeBB;
    St.Kind = UseOT_C ? TreeStepKind::OpaqueTail : TreeStepKind::TwoWay;
    CC.Plan.push_back(std::move(St));
    CC.MergedAtNode = true;
    CC.ChoiceChar = 'c';
    AllCands.push_back(std::move(CC));
  }
  if (ValB > 0.0) {
    RegionGroupingCandidate CB;
    CB.Gain = ValB;
    TreePlanStep St;
    St.BB = NodeBB;
    St.Kind = UseOT_B ? TreeStepKind::OpaqueTail : TreeStepKind::TwoWay;
    CB.Plan.push_back(std::move(St));
    CB.MergedAtNode = true;
    CB.ChoiceChar = 'b';
    AllCands.push_back(std::move(CB));
  }
  if (ValA > 0.0 && !PlanA.empty()) {
    RegionGroupingCandidate CA;
    CA.Gain = ValA;
    CA.Plan = PlanA;
    CA.MergedAtNode = false;
    CA.ChoiceChar = 'a';
    AllCands.push_back(std::move(CA));
  }
  if (HasMW && HasFlatSol && FlatGain > 0.0) {
    RegionGroupingCandidate CM;
    CM.Gain = FlatGain;
    CM.Plan = std::move(FlatPlan);
    CM.MergedAtNode = true;
    CM.ChoiceChar = 'm';
    AllCands.push_back(std::move(CM));
    for (auto &AC : FlatAltCandidates)
      AllCands.push_back(std::move(AC));
  }
  {
    RegionGroupingCandidate SkipC;
    SkipC.Gain = 0.0;
    SkipC.MergedAtNode = false;
    SkipC.ChoiceChar = 'a';
    AllCands.push_back(std::move(SkipC));
  }

  double NestedBestBeforeSpill =
      std::max({ValA, ValB > 0.0 ? ValB : 0.0, ValC > 0.0 ? ValC : 0.0});
  RegionGroupingNodeResult FinalRes = selectFirstFeasibleCandidate(
      F, AllCands, DirectChildren.size(), TTI, Profile, ForceMerging,
      SkipUniformBranch, NoSimplifyCFG, SpillCheck);
  bool ChoseFlatMW = (FinalRes.ChoiceChar == 'm');

  if (HasMW) {
    Stats.ElseIfCompetes++;
    bool Diff =
        (HasFlatSol && std::abs(FlatGain - NestedBestBeforeSpill) > 1e-6);
    if (Diff)
      Stats.ElseIfDiffs++;
    if (EmitAudit) {
      errs() << "AUDIT_ELSEIF_COMPETE fn=" << F.getName()
             << " BB=" << NodeBB->getName()
             << " n=" << MWPat.Arms.size()
             << " flat=" << format("%.2f", HasFlatSol ? FlatGain : 0.0)
             << " nest=" << format("%.2f", NestedBestBeforeSpill)
             << " winner=" << (ChoseFlatMW ? "flattened" : "nested")
             << " diff=" << (Diff ? 1 : 0) << "\n";
    }
  }

  if (FinalRes.ChoiceChar == 'c')
    Stats.ChoicesC++;
  else if (FinalRes.ChoiceChar == 'b')
    Stats.ChoicesB++;
  else if (FinalRes.ChoiceChar == 'a')
    Stats.ChoicesA++;

  if (EmitAudit && (!DirectChildren.empty() || ValB > 0.0 || ChoseFlatMW)) {
    double PrintB = ChoseFlatMW ? FlatGain : ValB;
    bool PrintMW = ChoseFlatMW ||
                   (FinalRes.ChoiceChar == 'b' && UseOT_B) ||
                   (FinalRes.ChoiceChar == 'c' && UseOT_C);
    char PrintCh = ChoseFlatMW ? 'b' : FinalRes.ChoiceChar;
    errs() << "AUDIT_TREEDP fn=" << F.getName()
           << " BB=" << NodeBB->getName()
           << " n_child=" << DirectChildren.size()
           << " a=" << format("%.2f", ValA)
           << " b=" << format("%.2f", PrintB)
           << " c=" << format("%.2f", (ValC >= 0.0 ? ValC : ValA))
           << " post_u=" << format("%.2f", PostGainC)
           << " chosen=" << PrintCh
           << " mw=" << (PrintMW ? 1 : 0)
           << " reused=" << (ReusedMatch ? 1 : 0)
           << " c_ms=" << format("%.2f", EvalCMs) << "\n";
    if (!HasMW) {
      std::string OpStr =
          (FinalRes.ChoiceChar == 'c') ? KindC
                                       : ((FinalRes.ChoiceChar == 'b') ? KindB : "NONE");
      std::string GrpStr =
          (FinalRes.ChoiceChar == 'a')
              ? "[(0..0),(1..1)]"
              : (FinalRes.ChoiceChar == 'b' ? ("[(0..1:orig:" + OpStr + ")]")
                                            : ("[(0..1:best:" + OpStr + ")]"));
      errs() << "AUDIT_GROUPDP fn=" << F.getName()
             << " BB=" << NodeBB->getName()
             << " kind=2way n=2"
             << " g={0..1=" << format("%.2f", std::max(ValB, ValC >= 0.0 ? ValC : 0.0))
             << "}"
             << " groups=" << GrpStr
             << " gain=" << format("%.2f", FinalRes.BestGain) << "\n";
    }
  }

  auto NodeT1 = std::chrono::steady_clock::now();
  Stats.TotalEvalMs +=
      std::chrono::duration<double, std::milli>(NodeT1 - NodeT0).count();
  return FinalRes;
}
