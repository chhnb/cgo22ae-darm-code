//===- Hello.cpp - Example code from "Writing an LLVM Pass" ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements two versions of the LLVM "Hello World" pass described
// in docs/WritingAnLLVMPass.html
//
//===----------------------------------------------------------------------===//
#include "llvm/Transforms/CFMelder/CFMelder.h"
#include "CFMelderUtils.h"
#include "DARMProfile.h"
#include "DDGB2BMelder.h"
#include "MultiWayMelder.h"
#include "RegionMelder.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/ADT/Triple.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/BasicAliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/DominanceFrontier.h"
#include "llvm/Analysis/DominanceFrontierImpl.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/RegionInfo.h"
#include "llvm/Analysis/RegionInfoImpl.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Frontend/OpenMP/OMP.h.inc"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <sstream>
#include <set>

using namespace llvm;

#define DEBUG_TYPE "cfmelder"

static cl::opt<bool>
    ForceMerging("force-cf-merging", cl::init(false), cl::Hidden,
                 cl::desc("Always perform merging regardless of target"));

static cl::opt<bool>
    RunCFMelderAnalysisOnly("cfmelder-analysis-only", cl::init(false),
                            cl::Hidden,
                            cl::desc("Run control-melding analysis only"));
// static cl::opt<bool>
//     DisableRecursiveMelding("disable-recursive-melding", cl::init(false), cl::Hidden,
//                  cl::desc("Disable recurisve melding"));

static cl::opt<std::string>
    RunCFMeldingOnlyOnFunction("run-cfmelding-on-function", cl::init(""), cl::Hidden,
      cl::desc("Limit CFMelding for this function only"));

static cl::opt<bool>
    NoSimplifyCFGAfterMelding("no-simplifycfg-after-melding", cl::init(false), cl::Hidden,
    cl::desc("Do not simplify the CFG after control-flow melding"));

static cl::opt<bool>
    RunMeldingOnce("run-cfmelding-once", cl::init(false), cl::Hidden,
                 cl::desc("Perform one melding and exit"));

static cl::opt<bool>
    UseBottomUpOrderInDDG(
        "darm-bottom-up", cl::init(true), cl::Hidden,
        cl::desc("Traverse CFG bottom-up (post-order) in DDG mode so inner "
                 "diamonds/regions meld before outer R2R/B2R"));

static cl::opt<bool>
    EnableRegionTreeDP(
        "darm-region-tree-dp", cl::init(false), cl::Hidden,
        cl::desc("Use principled 3-option (a/b/c) bottom-up Tree DP over the "
                 "SESE nesting forest in DDG mode"));

static cl::opt<bool>
    AuditRegionTreeDP(
        "darm-audit-treedp", cl::init(false), cl::Hidden,
        cl::desc("Log per-node (a/b/c) Tree DP values, chosen branches, and "
                 "option-(c) re-evaluation counts/timing to stderr"));

static cl::opt<bool>
    AuditCascadeIters(
        "darm-audit-cascade", cl::init(false), cl::Hidden,
        cl::desc("Log cascade loop iteration count and safety-cap status per "
                 "function"));


    
namespace {

class CFMelderLegacyPass : public FunctionPass {

public:
  static char ID;

  CFMelderLegacyPass() : FunctionPass(ID) {
    initializeCFMelderLegacyPassPass(*PassRegistry::getPassRegistry());
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override;

  bool runOnFunction(Function &F) override;
};
} // namespace

static bool runAnalysisOnly(Function &F, DominatorTree &DT,
                            PostDominatorTree &PDT, LoopInfo &LI,
                            TargetTransformInfo &TTI) {

  auto GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

  INFO << "++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++"
          "+++++++++++++++\n";
  INFO << "Function name : " << F.getName() << "\n";
  INFO << "++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++"
          "+++++++++++++++\n";

  // loop over BBs
  for (auto &BB : F) {
    // check if this BB is the enrty to a diamond shaped control-flow
    Value *BranchI = dyn_cast<Value>(BB.getTerminator());
    if (Utils::isValidMergeLocation(BB, PDT) &&
        (GPUDA->isDivergent(*BranchI) || RunCFMelderAnalysisOnly)) {

      // DebugLoc DebugLocation = BB.begin()->getDebugLoc();
      INFO << "------------------------------------------------------------"
              "-------------------\n";
      INFO << "Valid merge location found at BB ";
      BB.printAsOperand(errs(), false);
      errs() << "\n";
      RegionAnalyzer MA(&BB, DT, PDT);
      MA.computeRegionMatch();
      MA.printAnalysis(INFO);
      INFO << "This merge is : " << (MA.hasAnyProfitableMatch() ? "" : "NOT")
           << " PROFITABLE!\n";
    }
  }

  return false;
}

static void canonicalizePHIIncomingOrder(Function &F) {
  DenseMap<const BasicBlock *, unsigned> BBOrder;
  unsigned Ord = 0;
  for (const BasicBlock &BB : F)
    BBOrder[&BB] = Ord++;
  for (BasicBlock &BB : F) {
    for (PHINode &PN : BB.phis()) {
      unsigned N = PN.getNumIncomingValues();
      if (N <= 1)
        continue;
      SmallVector<std::pair<unsigned, std::pair<Value *, BasicBlock *>>, 4>
          Entries;
      Entries.reserve(N);
      bool Sorted = true;
      for (unsigned I = 0; I < N; ++I) {
        BasicBlock *IBB = PN.getIncomingBlock(I);
        unsigned Key = BBOrder.lookup(IBB);
        if (I > 0 && Key < Entries.back().first)
          Sorted = false;
        Entries.push_back({Key, {PN.getIncomingValue(I), IBB}});
      }
      if (!Sorted) {
        std::stable_sort(Entries.begin(), Entries.end(),
                         [](const auto &A, const auto &B) {
                           return A.first < B.first;
                         });
        for (unsigned I = 0; I < N; ++I) {
          PN.setIncomingValue(I, Entries[I].second.first);
          PN.setIncomingBlock(I, Entries[I].second.second);
        }
      }
    }
  }
}

static bool simplifyFunction(Function& F, TargetTransformInfo& TTI) {
  canonicalizePHIIncomingOrder(F);
  bool Changed = false;
  bool LocalChange = false;
  do {
    LocalChange = false;
    for(auto& BB : make_range(F.begin(), F.end())){
      if(simplifyCFG(&BB, TTI, SimplifyCFGOptions().setSimplifyCondBranch(false).sinkCommonInsts(false).hoistCommonInsts(false))) {
        LocalChange = true;
        break;
      }
    }

    Changed |= LocalChange;

  } while(LocalChange);
  return Changed;
}

static bool runImpl(Function &F, DominatorTree &DT, PostDominatorTree &PDT,
                    LoopInfo &LI, TargetTransformInfo &TTI,
                    AAResults *AA = nullptr) {

  // if the target does not has branch divergence, just exit
  if (!TTI.hasBranchDivergence() && !ForceMerging)
    return false;

  // analysis only
  if (RunCFMelderAnalysisOnly) {
    return runAnalysisOnly(F, DT, PDT, LI, TTI);
  }

  DDGB2BMelder::resetFunctionILPBudget(F.getName());
  INFO << "Function name : " << F.getName() << "\n";

  if (RunCFMeldingOnlyOnFunction.size() > 0) {
    std::stringstream RunOnlyFuncs(RunCFMeldingOnlyOnFunction);
    std::set<string> FuncNames;

    while(RunOnlyFuncs.good()){
      std::string Fs;
      std::getline(RunOnlyFuncs, Fs, ';');
      if (!Fs.empty())
        FuncNames.insert(Fs);
    }

    bool ContainsName = false;
    for (auto FN : FuncNames){
      if (F.getName().contains(FN)){ 
        ContainsName = true;
        break;
      }
    } 
    if (!ContainsName) return false;
  }

  // if (RunCFMeldingOnlyOnFunction.size() > 0 && !F.getName().contains(RunCFMeldingOnlyOnFunction))
  //   return false;

  // Load dynamic wavefront execution profile (if -darm-profile=<file> given)
  // BEFORE any CFMelder transformation mutates the CFG.
  DARMProfileInfo FuncProfile;
  FuncProfile.loadForFunction(F);

  bool Changed = false, LocalChange = false;
  SmallPtrSet<BasicBlock *, 16> RejectedBBs;

  // In DDG mode, first collapse multi-way (N >= 3) divergent ladders and
  // switches via MultiWayMelder (balanced binary tree / cost-guided clustering
  // with Early Stop). Pure 2-way diamond flattening runs AFTER the main
  // B2B/R2R/B2R loop so it never asymmetrically flattens one side of an
  // isomorphic R2R region pair before RegionMelder can merge them.
  if (B2BMeldingMode == CFMelderB2BMode::DDG) {
    if (MultiWayMelder::run(F, DT, PDT, LI, TTI, AA, ForceMerging,
                            &FuncProfile)) {
      Changed = true;
      if (!NoSimplifyCFGAfterMelding) {
        if (simplifyFunction(F, TTI)) {
          DT.recalculate(F);
          PDT.recalculate(F);
          LI.releaseMemory();
          LI.analyze(DT);
        }
      }
    }
  }

  bool MainLoopChanged = false;
  bool TreeDPRetry = false;
  // Tree DP summary counters across all iterations on F (for -darm-audit-treedp)
  unsigned TreeDPClones = 0, TreeDPReevals = 0, TreeDPReused = 0;
  unsigned TreeDPCountA = 0, TreeDPCountB = 0, TreeDPCountC = 0;
  double TreeDPTotalCMs = 0.0;
  const unsigned InitialBBCount = static_cast<unsigned>(F.size());
  const unsigned MaxCascadeIters = std::max(256u, 4u * InitialBBCount);
  unsigned CascadeIters = 0;
  bool HitCascadeCap = false;

  do {
    if (CascadeIters >= MaxCascadeIters) {
      HitCascadeCap = true;
      errs() << "WARNING: CFMelder cascade loop reached safety cap ("
             << MaxCascadeIters << " iters) on function " << F.getName()
             << "; stopping safely.\n";
      break;
    }
    ++CascadeIters;
    LocalChange = false;
    TreeDPRetry = false;
    size_t RejectedBefore = RejectedBBs.size();

    std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
    if (B2BMeldingMode == CFMelderB2BMode::DDG && TTI.hasBranchDivergence()) {
      GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);
    }

    SmallVector<BasicBlock *, 64> WorkBBs;
    if (B2BMeldingMode == CFMelderB2BMode::DDG && EnableRegionTreeDP) {
      //===----------------------------------------------------------------===//
      // Principled 3-Option Bottom-Up Tree DP over the SESE Nesting Forest
      //
      // Optimality scope:
      //   "Optimal" is defined strictly over the 3-option (a)/(b)/(c)
      //   recurrence below with respect to the additive GPU NetGain objective
      //   returned by RegionMelder::evaluateMergeGain() (loop-depth weighted
      //   B2B NetGain, R2R RegionNetGain, and B2R B2RNetGain under the active
      //   Stage-1 matcher). Because option (c) fixes each child to its optimal
      //   subplan rather than enumerating suboptimal child combinations, this
      //   is optimal within the (a)/(b)/(c) policy space, not an exhaustive
      //   search over all child-subplan combinations.
      //   No benchmark-specific or structural-guess heuristics are used.
      //
      // For each SESE merge-location node N in a non-trivial nesting tree
      // (|T| >= 2), let Children(N) be its immediate nested SESE merge
      // locations (pairwise disjoint subtrees). We compute:
      //   (a) Skip N:
      //       Val_a(N) = sum_{c in Children(N)} DP[c],
      //       Plan_a(N) = concat_{c in Children(N)} Plan[c].
      //   (b) Merge N directly on the original CFG (children are skipped):
      //       Val_b(N) = Gain_N(orig CFG),
      //       Plan_b(N) = [N] (if Val_b(N) > 0).
      //   (c) First apply optimal child plans Plan_a(N) on a cloned sandbox
      //       CFG of F (with CFG simplification + DT/PDT/LI/GPUDA/BasicAA),
      //       then re-run RegionAnalyzer + evaluateMergeGain on N in that
      //       post-children CFG:
      //       Val_c(N) = Val_a(N) + Gain_N(post-children CFG),
      //       Plan_c(N) = Plan_a(N) + [N] (if Gain_N(post-children) > 0).
      //       (If Plan_a(N) is empty, post-children CFG == orig CFG so (c)
      //       reduces to (b) with 0 clones. If post-children RegionAnalyzer
      //       produces the exact same matched block pairs and instruction
      //       counts as (b), Gain_N is reused from (b) without re-evaluating.)
      //   DP[N] = max(Val_a(N), Val_b(N), Val_c(N)).
      //===----------------------------------------------------------------===//

      // 1. Collect all non-rejected valid divergent merge locations.
      SmallVector<BasicBlock *, 64> CandBBs;
      SmallVector<BasicBlock *, 64> CandExits;
      for (BasicBlock *BBPtr : post_order(&F)) {
        if (RejectedBBs.count(BBPtr))
          continue;
        if (!Utils::isValidMergeLocation(*BBPtr, PDT))
          continue;
        if (SkipUniformBranchInDDG && GPUDA && !ForceMerging &&
            !GPUDA->isDivergent(*BBPtr->getTerminator())) {
          RejectedBBs.insert(BBPtr);
          continue;
        }
        auto *PNode = PDT.getNode(BBPtr);
        BasicBlock *ExitBB =
            (PNode && PNode->getIDom()) ? PNode->getIDom()->getBlock() : nullptr;
        CandBBs.push_back(BBPtr);
        CandExits.push_back(ExitBB);
      }

      unsigned NC = CandBBs.size();
      SmallVector<int, 64> Parent(NC, -1);
      SmallVector<SmallVector<unsigned, 4>, 64> Children(NC);
      for (unsigned V = 0; V < NC; ++V) {
        int BestP = -1;
        for (unsigned U = 0; U < NC; ++U) {
          if (U == V)
            continue;
          if (!DT.dominates(CandBBs[U], CandBBs[V]))
            continue;
          BasicBlock *ExU = CandExits[U];
          if (ExU && (CandBBs[V] == ExU || !PDT.dominates(ExU, CandBBs[V])))
            continue;
          if (BestP < 0 || DT.dominates(CandBBs[BestP], CandBBs[U]))
            BestP = static_cast<int>(U);
        }
        if (BestP >= 0) {
          Parent[V] = BestP;
          Children[BestP].push_back(V);
        }
      }

      struct MatchSig {
        bool ReqRep = false;
        unsigned NumMatches = 0;
        // Sorted list of ((BL, BR), (SizeL, SizeR)) for structural equality
        SmallVector<std::pair<std::pair<const BasicBlock *, const BasicBlock *>,
                              std::pair<unsigned, unsigned>>,
                    16>
            Pairs;
      };

      auto buildMatchSig = [](RegionAnalyzer &MA,
                              const DenseMap<const BasicBlock *,
                                             const BasicBlock *> *InvMap) {
        MatchSig Sig;
        Sig.ReqRep = MA.requireRegionReplication();
        Sig.NumMatches = MA.regionMatchSize();
        bool TryB2B = (MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
                       !Sig.ReqRep &&
                       !MA.getRegionMatchExitBlocks(0).first &&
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
            Sig.Pairs.push_back(
                {{KeyL, KeyR}, {BL->size(), BR->size()}});
          }
        }
        std::sort(Sig.Pairs.begin(), Sig.Pairs.end());
        return Sig;
      };

      auto sameMatchSig = [](const MatchSig &A, const MatchSig &B) -> bool {
        return A.ReqRep == B.ReqRep && A.NumMatches == B.NumMatches &&
               A.Pairs == B.Pairs;
      };

      // Helper: execute a single merge location BB inside TargetF (real or
      // sandbox), simplifying CFG and updating DT/PDT/LI.
      auto applyMergeOnBB = [&](Function &TargetF, BasicBlock *BB,
                                DominatorTree &TDT, PostDominatorTree &TPDT,
                                LoopInfo &TLI, GPUDivergenceAnalysis *TGPUDA,
                                AAResults *TAA, DARMProfileInfo *TProfile,
                                bool IsSandbox) -> bool {
        if (!BB || BB->getParent() != &TargetF)
          return false;
        if (!Utils::isValidMergeLocation(*BB, TPDT))
          return false;
        if (SkipUniformBranchInDDG && TGPUDA && !ForceMerging &&
            !TGPUDA->isDivergent(*BB->getTerminator()))
          return false;

        RegionAnalyzer MA(BB, TDT, TPDT);
        MA.computeRegionMatch();
        bool TryDDGB2B =
            (MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
             !MA.requireRegionReplication() &&
             !MA.getRegionMatchExitBlocks(0).first &&
             !MA.getRegionMatchExitBlocks(0).second);
        if (!MA.hasAnyProfitableMatch() && !TryDDGB2B)
          return false;

        bool DidMerge = false;
        for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
          if (!TryDDGB2B && !MA.isRegionMatchProfitable(I))
            continue;
          RegionMelder RM(MA, &TTI, TGPUDA, TAA, &TLI, TProfile);
          if (IsSandbox)
            RM.setSandboxDryRun(true, F.getName());
          if (RM.merge(I)) {
            DidMerge = true;
            MA.recomputeControlFlowAnalyses();
            break;
          }
        }
        if (DidMerge) {
          if (!NoSimplifyCFGAfterMelding) {
            if (simplifyFunction(TargetF, TTI)) {
              TDT.recalculate(TargetF);
              TPDT.recalculate(TargetF);
            }
          }
          TLI.releaseMemory();
          TLI.analyze(TDT);
        }
        return DidMerge;
      };

      // 2. Exact pruning: isolated singletons have no nesting conflict and need
      //    no DP evaluation. Solve every non-trivial nested tree (|T| >= 2).
      SmallVector<std::pair<double, SmallVector<BasicBlock *, 16>>, 8>
          ChosenTreePlans;
      SmallVector<BasicBlock *, 64> IsolatedSingletons;
      for (unsigned R = 0; R < NC; ++R) {
        if (Parent[R] >= 0)
          continue;
        if (Children[R].empty()) {
          IsolatedSingletons.push_back(CandBBs[R]);
          continue;
        }
        SmallVector<unsigned, 16> PostNodes;
        std::function<void(unsigned)> collectPost = [&](unsigned U) {
          for (unsigned C : Children[U])
            collectPost(C);
          PostNodes.push_back(U);
        };
        collectPost(R);

        DenseMap<unsigned, double> DP;
        DenseMap<unsigned, SmallVector<BasicBlock *, 16>> BestPlan;

        auto evalSandboxChildPlan =
            [&](unsigned U, const SmallVector<BasicBlock *, 16> &ChildPlan,
                double ValB, const MatchSig &SigB, bool &OutReused,
                double &OutMs) -> double {
          double PostGain = 0.0;
          OutReused = false;
          OutMs = 0.0;
          if (ChildPlan.empty())
            return 0.0;
          auto T0 = std::chrono::steady_clock::now();
          TreeDPClones++;
          ValueToValueMapTy VMap;
          Function *TmpF = CloneFunction(&F, VMap);
          DARMProfileInfo TmpProfile = FuncProfile.cloneViaVMap(VMap);
          DenseMap<const BasicBlock *, const BasicBlock *> InvBBMap;
          for (const BasicBlock &OrigBB : F) {
            auto It = VMap.find(&OrigBB);
            if (It != VMap.end())
              if (auto *TmpBB = dyn_cast_or_null<BasicBlock>(
                      static_cast<Value *>(It->second)))
                InvBBMap[TmpBB] = &OrigBB;
          }
          WeakTrackingVH TmpUVH = VMap[CandBBs[U]];
          SmallVector<WeakTrackingVH, 16> TmpChildVHs;
          TmpChildVHs.reserve(ChildPlan.size());
          for (BasicBlock *OrigC : ChildPlan)
            TmpChildVHs.push_back(VMap[OrigC]);

          DominatorTree TmpDT(*TmpF);
          PostDominatorTree TmpPDT(*TmpF);
          LoopInfo TmpLI(TmpDT);
          TargetLibraryInfoImpl TLII(
              Triple(TmpF->getParent()->getTargetTriple()));
          TargetLibraryInfo TmpTLI(TLII);

          for (WeakTrackingVH &VH : TmpChildVHs) {
            auto *TmpBB =
                dyn_cast_or_null<BasicBlock>(static_cast<Value *>(VH));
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
            applyMergeOnBB(*TmpF, TmpBB, TmpDT, TmpPDT, TmpLI,
                           TmpGPUDA.get(), &TmpAA, &TmpProfile,
                           /*IsSandbox=*/true);
          }

          if (auto *TmpU = dyn_cast_or_null<BasicBlock>(
                  static_cast<Value *>(TmpUVH))) {
            if (TmpU->getParent() == TmpF &&
                Utils::isValidMergeLocation(*TmpU, TmpPDT)) {
              AssumptionCache TmpAC(*TmpF);
              BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF,
                                   TmpTLI, TmpAC, &TmpDT);
              AAResults TmpAA(TmpTLI);
              TmpAA.addAAResult(TmpBAA);
              std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
              if (TTI.hasBranchDivergence())
                TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(
                    *TmpF, TmpDT, TmpPDT, TmpLI, TTI);
              if (!SkipUniformBranchInDDG || !TmpGPUDA || ForceMerging ||
                  TmpGPUDA->isDivergent(*TmpU->getTerminator())) {
                RegionAnalyzer PostMA(TmpU, TmpDT, TmpPDT);
                PostMA.computeRegionMatch();
                bool TryB2B = (PostMA.regionMatchSize() == 1 &&
                               !PostMA.hasB2RCandidates() &&
                               !PostMA.requireRegionReplication() &&
                               !PostMA.getRegionMatchExitBlocks(0).first &&
                               !PostMA.getRegionMatchExitBlocks(0).second);
                if (PostMA.hasAnyProfitableMatch() || TryB2B) {
                  MatchSig SigC = buildMatchSig(PostMA, &InvBBMap);
                  if (ValB > 0.0 && sameMatchSig(SigB, SigC)) {
                    PostGain = ValB;
                    OutReused = true;
                    TreeDPReused++;
                  } else {
                    TreeDPReevals++;
                    RegionMelder PostRM(PostMA, &TTI, TmpGPUDA.get(), &TmpAA,
                                        &TmpLI, &TmpProfile);
                    PostRM.setSandboxDryRun(true, F.getName());
                    for (unsigned I = 0; I < PostMA.regionMatchSize(); ++I) {
                      if (!TryB2B && !PostMA.isRegionMatchProfitable(I))
                        continue;
                      double G = 0.0;
                      if (PostRM.evaluateMergeGain(I, G) && G > 0.0)
                        PostGain += G;
                    }
                  }
                }
              }
            }
          }
          TmpF->eraseFromParent();
          auto T1 = std::chrono::steady_clock::now();
          OutMs = std::chrono::duration<double, std::milli>(T1 - T0).count();
          TreeDPTotalCMs += OutMs;
          return PostGain;
        };

        for (unsigned U : PostNodes) {
          // (a) Skip U: sum of optimal child solutions
          double ValA = 0.0;
          SmallVector<BasicBlock *, 16> PlanA;
          for (unsigned C : Children[U]) {
            ValA += DP[C];
            const auto &CP = BestPlan[C];
            PlanA.append(CP.begin(), CP.end());
          }

          // (b) Merge U directly on original CFG (children skipped)
          double ValB = 0.0;
          MatchSig SigB;
          {
            RegionAnalyzer MA(CandBBs[U], DT, PDT);
            MA.computeRegionMatch();
            bool TryB2B = (MA.regionMatchSize() == 1 &&
                           !MA.hasB2RCandidates() &&
                           !MA.requireRegionReplication() &&
                           !MA.getRegionMatchExitBlocks(0).first &&
                           !MA.getRegionMatchExitBlocks(0).second);
            if (MA.hasAnyProfitableMatch() || TryB2B) {
              SigB = buildMatchSig(MA, nullptr);
              RegionMelder RM(MA, &TTI, GPUDA.get(), AA, &LI, &FuncProfile);
              for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
                if (!TryB2B && !MA.isRegionMatchProfitable(I))
                  continue;
                double G = 0.0;
                if (RM.evaluateMergeGain(I, G) && G > 0.0)
                  ValB += G;
              }
            }
          }

          // (c) Apply optimal child plans (k=1; U1c ablation of k=2 showed 0/33
          //     wins at 3.7x compile time) on a cloned sandbox CFG, then re-run
          //     RegionAnalyzer + evaluateMergeGain on U in that CFG.
          double PostGainU = 0.0;
          double ValC = -1.0;
          bool ReusedMatch = false;
          double EvalCMs = 0.0;
          if (!PlanA.empty()) {
            PostGainU = evalSandboxChildPlan(U, PlanA, ValB, SigB, ReusedMatch,
                                             EvalCMs);
            if (PostGainU > 0.0)
              ValC = ValA + PostGainU;
          }

          // Pick argmax{(a), (b), (c)}
          char Chosen = 'a';
          if (ValC > 0.0 && ValC >= ValB && ValC > ValA) {
            Chosen = 'c';
            DP[U] = ValC;
            BestPlan[U] = PlanA;
            BestPlan[U].push_back(CandBBs[U]);
            TreeDPCountC++;
          } else if (ValB > 0.0 && ValB >= ValA) {
            Chosen = 'b';
            DP[U] = ValB;
            BestPlan[U].push_back(CandBBs[U]);
            TreeDPCountB++;
          } else {
            Chosen = 'a';
            DP[U] = ValA;
            BestPlan[U] = PlanA;
            TreeDPCountA++;
          }

          if (AuditRegionTreeDP && (!Children[U].empty() || ValB > 0.0)) {
            errs() << "AUDIT_TREEDP fn=" << F.getName()
                   << " BB=" << CandBBs[U]->getName()
                   << " n_child=" << Children[U].size()
                   << " a=" << format("%.2f", ValA)
                   << " b=" << format("%.2f", ValB)
                   << " c=" << format("%.2f", (ValC >= 0.0 ? ValC : ValA))
                   << " post_u=" << format("%.2f", PostGainU)
                   << " chosen=" << Chosen
                   << " reused=" << (ReusedMatch ? 1 : 0)
                   << " c_ms=" << format("%.2f", EvalCMs) << "\n";
          }
        }

        if (DP[R] <= 0.0 || BestPlan[R].empty()) {
          for (unsigned U : PostNodes)
            RejectedBBs.insert(CandBBs[U]);
        } else {
          ChosenTreePlans.push_back({DP[R], BestPlan[R]});
        }
      }

      // 3. Execute the highest-value nested tree's optimal ordered plan on F
      //    (applying its steps in bottom-up order without re-cloning per leaf).
      if (!ChosenTreePlans.empty()) {
        std::stable_sort(
            ChosenTreePlans.begin(), ChosenTreePlans.end(),
            [](const std::pair<double, SmallVector<BasicBlock *, 16>> &A,
               const std::pair<double, SmallVector<BasicBlock *, 16>> &B) {
              return A.first > B.first;
            });
        for (auto &Entry : ChosenTreePlans) {
          SmallVector<WeakTrackingVH, 16> ExecVHs;
          ExecVHs.reserve(Entry.second.size());
          for (BasicBlock *BB : Entry.second)
            ExecVHs.push_back(BB);
          bool TreeMergedAny = false;
          for (WeakTrackingVH &VH : ExecVHs) {
            auto *BB = dyn_cast_or_null<BasicBlock>(static_cast<Value *>(VH));
            if (!BB || BB->getParent() != &F)
              continue;
            if (TreeMergedAny && TTI.hasBranchDivergence())
              GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI,
                                                              TTI);
            if (applyMergeOnBB(F, BB, DT, PDT, LI, GPUDA.get(), AA,
                               &FuncProfile, /*IsSandbox=*/false)) {
              TreeMergedAny = true;
              LocalChange = true;
              if (RunMeldingOnce)
                break;
            } else {
              RejectedBBs.insert(BB);
            }
          }
          if (TreeMergedAny) {
            RejectedBBs.clear();
            break;
          }
        }
        if (LocalChange) {
          if (RunMeldingOnce) {
            Changed |= LocalChange;
            MainLoopChanged |= LocalChange;
            break;
          }
          Changed |= LocalChange;
          MainLoopChanged |= LocalChange;
          continue;
        }
      }

      // No nested tree merged; fall through to isolated singletons.
      for (BasicBlock *BBPtr : IsolatedSingletons)
        WorkBBs.push_back(BBPtr);
    } else if (B2BMeldingMode == CFMelderB2BMode::DDG && UseBottomUpOrderInDDG) {
      for (BasicBlock *BBPtr : post_order(&F))
        WorkBBs.push_back(BBPtr);
    } else {
      for (auto &BBRef : F)
        WorkBBs.push_back(&BBRef);
    }

    for (BasicBlock *BBPtr : WorkBBs) {
      BasicBlock &BB = *BBPtr;
      if (RejectedBBs.count(&BB))
        continue;

      // check if this BB is the enrty to a diamond shaped control-flow
      if (Utils::isValidMergeLocation(BB, PDT)) {
        // In DDG mode, skip branches proven uniform by GPUDivergenceAnalysis
        if (B2BMeldingMode == CFMelderB2BMode::DDG && SkipUniformBranchInDDG &&
            GPUDA && !ForceMerging &&
            !GPUDA->isDivergent(*BB.getTerminator())) {
          INFO << "DDG-B2B skipping uniform branch at BB ";
          BB.printAsOperand(errs(), false);
          errs() << "\n";
          RejectedBBs.insert(&BB);
          continue;
        }

        INFO << "Valid merge location found at BB ";
        BB.printAsOperand(errs(), false);
        errs() << "\n";

        RegionAnalyzer MA(&BB, DT, PDT);
        MA.computeRegionMatch();

        // In DDG mode, allow single-BB pairs to be gated by DDG NetGain model
        // directly instead of DARM's coarse opcode-frequency heuristic.
        bool TryDDGB2B =
            (B2BMeldingMode == CFMelderB2BMode::DDG &&
             MA.regionMatchSize() == 1 && !MA.hasB2RCandidates() &&
             !MA.requireRegionReplication() &&
             !MA.getRegionMatchExitBlocks(0).first &&
             !MA.getRegionMatchExitBlocks(0).second);

        if (MA.hasAnyProfitableMatch() || TryDDGB2B) {
          INFO << "Melding candidate found\n";

          for (unsigned I = 0; I < MA.regionMatchSize(); I++) {
            // skip unprofitable melding (unless DDG B2B will evaluate NetGain)
            if (!TryDDGB2B && !MA.isRegionMatchProfitable(I))
              continue;
            RegionMelder RM(MA, &TTI, GPUDA.get(), AA, &LI, &FuncProfile);
            if (RM.merge(I)) {
              LocalChange = true;
              MA.recomputeControlFlowAnalyses();
              // Recompute LI/GPUDA and re-run RegionAnalyzer on the updated CFG
              // before attempting any further merges.
              break;
            }
          }
          if (LocalChange) {
            if(!NoSimplifyCFGAfterMelding){
              INFO << "Running CFG simplification\n";
              if(simplifyFunction(F, TTI)) {
                DT.recalculate(F);
                PDT.recalculate(F);
              }
            }
            if (B2BMeldingMode == CFMelderB2BMode::DDG) {
              LI.releaseMemory();
              LI.analyze(DT);
            }
            // Clear rejected set so blocks affected by this CFG change can be
            // re-evaluated and erased BB pointers cannot alias reused memory.
            RejectedBBs.clear();
            break;
          } else {
            RejectedBBs.insert(&BB);
          }
        }
      }
    }
    // if one melding is requested, exit (debugging)
    if(RunMeldingOnce) {
      break;
    }

    Changed |= LocalChange;
    MainLoopChanged |= LocalChange;
    if (!LocalChange && B2BMeldingMode == CFMelderB2BMode::DDG &&
        EnableRegionTreeDP && RejectedBBs.size() > RejectedBefore) {
      TreeDPRetry = true;
    }

  } while (LocalChange || TreeDPRetry);

  if (AuditCascadeIters) {
    errs() << "AUDIT_CASCADE fn=" << F.getName()
           << " init_bbs=" << InitialBBCount
           << " iters=" << CascadeIters
           << " cap=" << MaxCascadeIters
           << " hit_cap=" << (HitCascadeCap ? 1 : 0) << "\n";
  }

  // If the main B2B/R2R/B2R loop transformed the CFG (e.g. R2R unified two
  // outer SwitchInst regions), run a post-R2R MultiWayMelder sweep to fold any
  // newly exposed or simplified multi-way patterns before pure-diamond
  // flattening.
  if (B2BMeldingMode == CFMelderB2BMode::DDG && MainLoopChanged &&
      !RunMeldingOnce) {
    if (MultiWayMelder::run(F, DT, PDT, LI, TTI, AA, ForceMerging,
                            &FuncProfile)) {
      Changed = true;
      if (!NoSimplifyCFGAfterMelding) {
        if (simplifyFunction(F, TTI)) {
          DT.recalculate(F);
          PDT.recalculate(F);
          LI.releaseMemory();
          LI.analyze(DT);
        }
      }
    }
  }

  if (B2BMeldingMode == CFMelderB2BMode::DDG && !RunMeldingOnce) {
    if (DDGB2BMelder::flattenDivergentPureDiamonds(F, DT, PDT, LI, TTI,
                                                   ForceMerging,
                                                   &FuncProfile)) {
      Changed = true;
      if (!NoSimplifyCFGAfterMelding) {
        if (simplifyFunction(F, TTI)) {
          DT.recalculate(F);
          PDT.recalculate(F);
          LI.releaseMemory();
          LI.analyze(DT);
        }
      }
    }
  }

  if (AuditRegionTreeDP && EnableRegionTreeDP &&
      (TreeDPCountA + TreeDPCountB + TreeDPCountC > 0 || TreeDPClones > 0)) {
    errs() << "AUDIT_TREEDP_SUMMARY fn=" << F.getName()
           << " clones=" << TreeDPClones
           << " reeval=" << TreeDPReevals
           << " reused=" << TreeDPReused
           << " total_c_ms=" << format("%.2f", TreeDPTotalCMs)
           << " choices_a=" << TreeDPCountA
           << " choices_b=" << TreeDPCountB
           << " choices_c=" << TreeDPCountC << "\n";
  }

  // Canonicalize PHI incoming-block order deterministically by Function BB
  // list order so repeated runs produce byte-identical IR (eliminating LLVM
  // pointer-hash ordering in RegionReplicator/RegionMelder PHI updates).
  if (Changed)
    canonicalizePHIIncomingOrder(F);

  return Changed;
}

bool CFMelderLegacyPass::runOnFunction(Function &F) {
  auto &DT = getAnalysis<DominatorTreeWrapperPass>().getDomTree();
  auto &PDT = getAnalysis<PostDominatorTreeWrapperPass>().getPostDomTree();
  auto &TTI = getAnalysis<TargetTransformInfoWrapperPass>().getTTI(F);
  auto &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  auto &AA = getAnalysis<AAResultsWrapperPass>().getAAResults();
  return runImpl(F, DT, PDT, LI, TTI, &AA);
}

void CFMelderLegacyPass::getAnalysisUsage(AnalysisUsage &AU) const {
  AU.addRequired<PostDominatorTreeWrapperPass>();
  AU.addRequired<DominatorTreeWrapperPass>();
  AU.addRequired<TargetTransformInfoWrapperPass>();
  AU.addRequired<LoopInfoWrapperPass>();
  AU.addRequired<AAResultsWrapperPass>();
}

PreservedAnalyses CFMelderPass::run(Function &F, FunctionAnalysisManager &AM) {

  auto &DT = AM.getResult<DominatorTreeAnalysis>(F);
  auto &PDT = AM.getResult<PostDominatorTreeAnalysis>(F);
  auto &TTI = AM.getResult<TargetIRAnalysis>(F);
  auto &LI = AM.getResult<LoopAnalysis>(F);
  auto &AA = AM.getResult<AAManager>(F);

  if (!runImpl(F, DT, PDT, LI, TTI, &AA)) {
    // No changes, all analyses are preserved.
    return PreservedAnalyses::all();
  }

  PreservedAnalyses PA;
  return PA;
}

char CFMelderLegacyPass::ID = 0;
// static RegisterPass<CFMelderLegacyPass>
//     Y("cfmelder_", "Merge similar control flow for divergence reduction");

INITIALIZE_PASS_BEGIN(CFMelderLegacyPass, "cfmelder",
                      "Meld similar control-flow", false, false)
INITIALIZE_PASS_DEPENDENCY(PostDominatorTreeWrapperPass)
INITIALIZE_PASS_DEPENDENCY(DominatorTreeWrapperPass)
INITIALIZE_PASS_DEPENDENCY(TargetTransformInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(LoopInfoWrapperPass)
INITIALIZE_PASS_DEPENDENCY(AAResultsWrapperPass)
INITIALIZE_PASS_END(CFMelderLegacyPass, "cfmelder", "Meld similar control-flow",
                    false, false)

// Initialization Routines
void llvm::initializeCFMelder(PassRegistry &Registry) {
  initializeCFMelderLegacyPassPass(Registry);
}

// void LLVMInitializeAggressiveInstCombiner(LLVMPassRegistryRef R) {
//   initializeAggressiveInstCombinerLegacyPassPass(*unwrap(R));
// }

FunctionPass *llvm::createCFMelderPass() { return new CFMelderLegacyPass(); }

// void LLVMAddAggressiveInstCombinerPass(LLVMPassManagerRef PM) {
//   unwrap(PM)->add(createAggressiveInstCombinerPass());
// }
