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
#include "RegionGroupingDP.h"
#include "RegionMelder.h"
#include "SpillChecker.h"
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
#include "llvm/Transforms/InstCombine/InstCombine.h"
#include "llvm/Transforms/Scalar.h"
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

static cl::opt<bool>
    EnablePreCanonicalize(
        "darm-pre-canonicalize", cl::init(true), cl::Hidden,
        cl::desc("Run pre-CFMelder SSA canonicalization (SROA -> EarlyCSE -> "
                 "NewGVN -> InstCombine) so semantically equivalent values "
                 "share SSA Value* before select cost modeling"));


    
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

static bool canonicalizeBeforeCFMelder(Function &F) {
  Module *M = F.getParent();
  if (!M || F.isDeclaration())
    return false;
  legacy::FunctionPassManager FPM(M);
  FPM.add(createSROAPass());
  FPM.add(createEarlyCSEPass());
  FPM.add(createNewGVNPass());
  FPM.add(createInstructionCombiningPass());
  FPM.doInitialization();
  bool Changed = FPM.run(F);
  FPM.doFinalization();
  return Changed;
}

static bool checkStepsFeasibleInSandbox(
    Function &F, ArrayRef<TreePlanStep> Steps, unsigned PrefixLen,
    const TargetTransformInfo &TTI, DARMProfileInfo *Profile,
    bool ForceMerging, bool SkipUniformBranch, bool NoSimplifyCFG,
    SpillChecker &SpillCheck, uint64_t *OutSpill = nullptr) {
  if (!SpillCheck.isActive() || PrefixLen == 0)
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
  AssumptionCache TmpAC(*TmpF);
  BasicAAResult TmpBAA(TmpF->getParent()->getDataLayout(), *TmpF, TmpTLI,
                       TmpAC, &TmpDT);
  AAResults TmpAA(TmpTLI);
  TmpAA.addAAResult(TmpBAA);

  SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 16> ExecSteps;
  ExecSteps.reserve(PrefixLen);
  for (unsigned I = 0; I < PrefixLen; ++I) {
    auto *MappedBB = dyn_cast_or_null<BasicBlock>(VMap.lookup(Steps[I].BB));
    if (MappedBB)
      ExecSteps.push_back({MappedBB, &Steps[I]});
  }

  bool AnyApplied = false;
  for (auto &ES : ExecSteps) {
    auto *BB = dyn_cast_or_null<BasicBlock>(static_cast<Value *>(ES.first));
    if (!BB || BB->getParent() != TmpF)
      continue;
    std::unique_ptr<GPUDivergenceAnalysis> TmpGPUDA;
    if (TTI.hasBranchDivergence())
      TmpGPUDA = std::make_unique<GPUDivergenceAnalysis>(*TmpF, TmpDT, TmpPDT,
                                                         TmpLI, TTI);
    if (RegionGroupingDP::applyStep(
            *TmpF, *ES.second, BB, TmpDT, TmpPDT, TmpLI, TTI, TmpGPUDA.get(),
            &TmpAA, &TmpProfile, ForceMerging, SkipUniformBranch, NoSimplifyCFG,
            /*IsSandbox=*/true, F.getName())) {
      AnyApplied = true;
    }
  }

  bool Feasible = true;
  if (AnyApplied) {
    canonicalizePHIIncomingOrder(*TmpF);
    Feasible = SpillCheck.isFeasible(*TmpF, F.getName(), OutSpill);
  }
  TmpF->eraseFromParent();
  return Feasible;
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

  bool Changed = false, LocalChange = false;
  if (EnablePreCanonicalize && B2BMeldingMode == CFMelderB2BMode::DDG) {
    if (canonicalizeBeforeCFMelder(F)) {
      Changed = true;
      DT.recalculate(F);
      PDT.recalculate(F);
      LI.releaseMemory();
      LI.analyze(DT);
    }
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

  // Initialize sandbox llc scratch-spill hard constraint (v4.2b) on the
  // pre-merge (post-canonicalization) baseline function.
  SpillChecker SpillCheck;
  if (B2BMeldingMode == CFMelderB2BMode::DDG)
    SpillCheck.initForFunction(F);

  SmallPtrSet<BasicBlock *, 16> RejectedBBs;

  // In DDG Greedy mode (!EnableRegionTreeDP), collapse multi-way (N >= 3)
  // divergent ladders and switches via standalone MultiWayMelder before the
  // greedy loop. When EnableRegionTreeDP is active (default), multi-way
  // patterns are unified directly inside TreeDP so outer R2R/B2R and inner
  // multi-way clusterings compete under the exact same evaluate() objective.
  if (B2BMeldingMode == CFMelderB2BMode::DDG && !EnableRegionTreeDP) {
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
  // Unified RegionGroupingDP summary counters across all iterations on F
  RegionGroupingDPStats GroupDPStats;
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

      // 1. Collect all non-rejected valid divergent merge locations (both
      //    2-way B2B/R2R/B2R entries and multi-way switch/ladder/opaque-tail
      //    entries unified under the same SESE nesting forest).
      SmallVector<BasicBlock *, 64> CandBBs;
      SmallVector<BasicBlock *, 64> CandExits;
      for (BasicBlock *BBPtr : post_order(&F)) {
        if (RejectedBBs.count(BBPtr))
          continue;
        bool IsRMValid = Utils::isValidMergeLocation(*BBPtr, PDT);
        BasicBlock *MWExit = nullptr;
        bool IsMWValid = MultiWayMelder::hasCandidateAt(
            BBPtr, DT, PDT, LI, GPUDA.get(), ForceMerging, MWExit);
        if (!IsRMValid && !IsMWValid)
          continue;
        if (!IsMWValid && SkipUniformBranchInDDG && GPUDA && !ForceMerging &&
            !GPUDA->isDivergent(*BBPtr->getTerminator())) {
          RejectedBBs.insert(BBPtr);
          continue;
        }
        auto *PNode = PDT.getNode(BBPtr);
        BasicBlock *IDomExit =
            (PNode && PNode->getIDom()) ? PNode->getIDom()->getBlock() : nullptr;
        BasicBlock *ExitBB =
            (IsMWValid && MWExit && PDT.dominates(MWExit, BBPtr)) ? MWExit
                                                                  : IDomExit;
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

      // Build BB-keyed children map so RegionGroupingDP can query direct
      // children and per-arm descendants cleanly.
      DenseMap<BasicBlock *, SmallVector<BasicBlock *, 4>> AllChildrenMap;
      for (unsigned U = 0; U < NC; ++U) {
        auto &Vec = AllChildrenMap[CandBBs[U]];
        for (unsigned C : Children[U])
          Vec.push_back(CandBBs[C]);
      }

      // 2. Exact pruning: isolated singletons have no nesting conflict and are
      //    solved directly by RegionGroupingDP without tree overhead. Solve
      //    every non-trivial nested tree (|T| >= 2) bottom-up via RegionGroupingDP.
      SmallVector<std::pair<double, SmallVector<TreePlanStep, 16>>, 8>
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

        DenseMap<BasicBlock *, double> NodeDP;
        DenseMap<BasicBlock *, SmallVector<TreePlanStep, 16>> NodeBestPlan;

        for (unsigned U : PostNodes) {
          BasicBlock *UBB = CandBBs[U];
          const auto &DirCh = AllChildrenMap[UBB];
          RegionGroupingNodeResult NRes = RegionGroupingDP::solveNode(
              F, UBB, DT, PDT, LI, TTI, GPUDA.get(), AA, &FuncProfile,
              ForceMerging, SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
              AuditRegionTreeDP, NodeDP, NodeBestPlan, DirCh, AllChildrenMap,
              GroupDPStats);
          NodeDP[UBB] = NRes.BestGain;
          NodeBestPlan[UBB] = std::move(NRes.BestPlan);
        }

        BasicBlock *RBB = CandBBs[R];
        if (NodeDP[RBB] <= 0.0 || NodeBestPlan[RBB].empty()) {
          for (unsigned U : PostNodes)
            RejectedBBs.insert(CandBBs[U]);
        } else {
          ChosenTreePlans.push_back(
              {NodeDP[RBB], std::move(NodeBestPlan[RBB])});
        }
      }

      // 3. Execute the highest-value nested tree's optimal ordered plan on F
      //    (applying its steps in bottom-up order via RegionGroupingDP::applyStep).
      if (!ChosenTreePlans.empty()) {
        std::stable_sort(
            ChosenTreePlans.begin(), ChosenTreePlans.end(),
            [](const std::pair<double, SmallVector<TreePlanStep, 16>> &A,
               const std::pair<double, SmallVector<TreePlanStep, 16>> &B) {
              return A.first > B.first;
            });
        for (auto &Entry : ChosenTreePlans) {
          unsigned CommitCount = static_cast<unsigned>(Entry.second.size());
          if (SpillCheck.isActive() && CommitCount > 0) {
            if (!checkStepsFeasibleInSandbox(
                    F, Entry.second, CommitCount, TTI, &FuncProfile,
                    ForceMerging, SkipUniformBranchInDDG,
                    NoSimplifyCFGAfterMelding, SpillCheck)) {
              // Binary-search largest non-spilling prefix (falls back to
              // inner child steps / Option (a) if outer step spills).
              unsigned Lo = 0, Hi = CommitCount - 1, BestP = 0;
              while (Lo <= Hi) {
                unsigned Mid = Lo + (Hi - Lo) / 2;
                if (Mid == 0 ||
                    checkStepsFeasibleInSandbox(
                        F, Entry.second, Mid, TTI, &FuncProfile, ForceMerging,
                        SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
                        SpillCheck)) {
                  BestP = Mid;
                  Lo = Mid + 1;
                } else {
                  if (Mid == 0)
                    break;
                  Hi = Mid - 1;
                }
              }
              SpillCheck.recordRejection(CommitCount - BestP);
              for (unsigned I = BestP; I < CommitCount; ++I) {
                if (Entry.second[I].BB)
                  RejectedBBs.insert(Entry.second[I].BB);
              }
              CommitCount = BestP;
            }
          }
          if (CommitCount == 0)
            continue;

          SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 16>
              ExecSteps;
          ExecSteps.reserve(CommitCount);
          for (unsigned I = 0; I < CommitCount; ++I)
            ExecSteps.push_back({Entry.second[I].BB, &Entry.second[I]});
          bool TreeMergedAny = false;
          for (auto &ES : ExecSteps) {
            auto *BB =
                dyn_cast_or_null<BasicBlock>(static_cast<Value *>(ES.first));
            if (!BB || BB->getParent() != &F)
              continue;
            if (TreeMergedAny && TTI.hasBranchDivergence())
              GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI,
                                                              TTI);
            if (RegionGroupingDP::applyStep(
                    F, *ES.second, BB, DT, PDT, LI, TTI, GPUDA.get(), AA,
                    &FuncProfile, ForceMerging, SkipUniformBranchInDDG,
                    NoSimplifyCFGAfterMelding, /*IsSandbox=*/false,
                    F.getName())) {
              TreeMergedAny = true;
              LocalChange = true;
              if (RunMeldingOnce)
                break;
            } else {
              RejectedBBs.insert(BB);
            }
          }
          if (TreeMergedAny) {
            if (!SpillCheck.isActive())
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

      // No nested tree merged; execute isolated singletons through the exact
      // same RegionGroupingDP (handles n=2, 3<=n<=16 interval DP, and n>16
      // greedy fallback uniformly).
      DenseMap<BasicBlock *, double> EmptyDP;
      DenseMap<BasicBlock *, SmallVector<TreePlanStep, 16>> EmptyPlans;
      SmallVector<BasicBlock *, 0> NoChildren;
      if (SpillCheck.isActive() && !RunMeldingOnce) {
        // Solve all non-rejected disjoint singletons and batch-check scratch
        // spill via sandbox llc (1 call when feasible; O(log M) binary search
        // on descending-gain prefix if register ceiling is hit).
        SmallVector<std::pair<double, TreePlanStep>, 32> ProfSingletons;
        for (BasicBlock *BBPtr : IsolatedSingletons) {
          if (RejectedBBs.count(BBPtr))
            continue;
          RegionGroupingNodeResult SRes = RegionGroupingDP::solveNode(
              F, BBPtr, DT, PDT, LI, TTI, GPUDA.get(), AA, &FuncProfile,
              ForceMerging, SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
              AuditRegionTreeDP, EmptyDP, EmptyPlans, NoChildren,
              AllChildrenMap, GroupDPStats);
          if (SRes.MergedAtNode && SRes.BestGain > 0.0 &&
              !SRes.BestPlan.empty()) {
            ProfSingletons.push_back({SRes.BestGain, SRes.BestPlan.back()});
          } else {
            RejectedBBs.insert(BBPtr);
          }
        }
        if (!ProfSingletons.empty()) {
          std::stable_sort(
              ProfSingletons.begin(), ProfSingletons.end(),
              [](const std::pair<double, TreePlanStep> &A,
                 const std::pair<double, TreePlanStep> &B) {
                return A.first > B.first;
              });
          SmallVector<TreePlanStep, 32> Steps;
          Steps.reserve(ProfSingletons.size());
          for (auto &P : ProfSingletons)
            Steps.push_back(P.second);

          unsigned M = static_cast<unsigned>(Steps.size());
          unsigned BestP = M;
          if (!checkStepsFeasibleInSandbox(
                  F, Steps, M, TTI, &FuncProfile, ForceMerging,
                  SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
                  SpillCheck)) {
            unsigned Lo = 0, Hi = M - 1;
            BestP = 0;
            while (Lo <= Hi) {
              unsigned Mid = Lo + (Hi - Lo) / 2;
              if (Mid == 0 ||
                  checkStepsFeasibleInSandbox(
                      F, Steps, Mid, TTI, &FuncProfile, ForceMerging,
                      SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
                      SpillCheck)) {
                BestP = Mid;
                Lo = Mid + 1;
              } else {
                if (Mid == 0)
                  break;
                Hi = Mid - 1;
              }
            }
          }

          if (BestP == 0) {
            // Even the highest-gain singleton alone spills: reject it and
            // allow the next cascade iteration to consider remaining ones.
            SpillCheck.recordRejection(1);
            RejectedBBs.insert(Steps[0].BB);
            TreeDPRetry = true;
          } else {
            SmallVector<std::pair<WeakTrackingVH, const TreePlanStep *>, 32>
                ExecSteps;
            ExecSteps.reserve(BestP);
            for (unsigned I = 0; I < BestP; ++I)
              ExecSteps.push_back({Steps[I].BB, &Steps[I]});
            bool AnyCommitted = false;
            for (auto &ES : ExecSteps) {
              auto *BB =
                  dyn_cast_or_null<BasicBlock>(static_cast<Value *>(ES.first));
              if (!BB || BB->getParent() != &F)
                continue;
              if (AnyCommitted && TTI.hasBranchDivergence())
                GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI,
                                                                TTI);
              if (RegionGroupingDP::applyStep(
                      F, *ES.second, BB, DT, PDT, LI, TTI, GPUDA.get(), AA,
                      &FuncProfile, ForceMerging, SkipUniformBranchInDDG,
                      NoSimplifyCFGAfterMelding, /*IsSandbox=*/false,
                      F.getName())) {
                AnyCommitted = true;
                LocalChange = true;
              } else {
                RejectedBBs.insert(BB);
              }
            }
            if (BestP < M) {
              SpillCheck.recordRejection(1);
              RejectedBBs.insert(Steps[BestP].BB);
              // Check if even the smallest remaining singleton fits on top of
              // the newly committed state; if not, we have reached the register
              // ceiling and reject the remaining suffix cleanly.
              if (BestP + 1 < M) {
                TreePlanStep TailStep = Steps[M - 1];
                if (!checkStepsFeasibleInSandbox(
                        F, ArrayRef<TreePlanStep>(&TailStep, 1), 1, TTI,
                        &FuncProfile, ForceMerging, SkipUniformBranchInDDG,
                        NoSimplifyCFGAfterMelding, SpillCheck)) {
                  SpillCheck.recordRejection(M - BestP - 1);
                  for (unsigned I = BestP + 1; I < M; ++I)
                    RejectedBBs.insert(Steps[I].BB);
                }
              }
            }
          }
        }
      } else {
        for (BasicBlock *BBPtr : IsolatedSingletons) {
          if (RejectedBBs.count(BBPtr))
            continue;
          RegionGroupingNodeResult SRes = RegionGroupingDP::solveNode(
              F, BBPtr, DT, PDT, LI, TTI, GPUDA.get(), AA, &FuncProfile,
              ForceMerging, SkipUniformBranchInDDG, NoSimplifyCFGAfterMelding,
              AuditRegionTreeDP, EmptyDP, EmptyPlans, NoChildren,
              AllChildrenMap, GroupDPStats);
          if (SRes.MergedAtNode && SRes.BestGain > 0.0 &&
              !SRes.BestPlan.empty() &&
              RegionGroupingDP::applyStep(
                  F, SRes.BestPlan.back(), BBPtr, DT, PDT, LI, TTI, GPUDA.get(),
                  AA, &FuncProfile, ForceMerging, SkipUniformBranchInDDG,
                  NoSimplifyCFGAfterMelding, /*IsSandbox=*/false,
                  F.getName())) {
            LocalChange = true;
            RejectedBBs.clear();
            break;
          }
          RejectedBBs.insert(BBPtr);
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
  if (B2BMeldingMode == CFMelderB2BMode::DDG && !EnableRegionTreeDP &&
      MainLoopChanged && !RunMeldingOnce) {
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
    bool AllowFlatten = true;
    if (SpillCheck.isActive()) {
      ValueToValueMapTy VMap;
      Function *TmpF = CloneFunction(&F, VMap);
      DARMProfileInfo TmpProfile;
      if (FuncProfile.hasProfile())
        TmpProfile = FuncProfile.cloneViaVMap(VMap);
      DominatorTree TmpDT(*TmpF);
      PostDominatorTree TmpPDT(*TmpF);
      LoopInfo TmpLI(TmpDT);
      if (DDGB2BMelder::flattenDivergentPureDiamonds(
              *TmpF, TmpDT, TmpPDT, TmpLI, TTI, ForceMerging, &TmpProfile)) {
        canonicalizePHIIncomingOrder(*TmpF);
        if (!SpillCheck.isFeasible(*TmpF, F.getName())) {
          AllowFlatten = false;
          SpillCheck.recordRejection(1);
        }
      }
      TmpF->eraseFromParent();
    }
    if (AllowFlatten &&
        DDGB2BMelder::flattenDivergentPureDiamonds(F, DT, PDT, LI, TTI,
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

  if (SpillChecker::isAuditEnabledByFlag() && SpillCheck.isActive()) {
    const SpillCheckStats &SS = SpillCheck.getStats();
    errs() << "AUDIT_SPILL fn=" << F.getName()
           << " baseline=" << SS.BaselineSpill
           << " calls=" << SS.Calls
           << " cache_hits=" << SS.CacheHits
           << " rejected=" << SS.RejectedPlans
           << " ms=" << format("%.2f", SS.TotalMs) << "\n";
  }

  if (AuditRegionTreeDP && EnableRegionTreeDP &&
      (GroupDPStats.TotalNodes > 0 || GroupDPStats.Sandboxes > 0)) {
    std::string HistStr;
    raw_string_ostream HOS(HistStr);
    SmallVector<std::pair<unsigned, unsigned>, 8> HItems(
        GroupDPStats.ArmCountHist.begin(), GroupDPStats.ArmCountHist.end());
    std::sort(HItems.begin(), HItems.end());
    HOS << "{";
    for (unsigned I = 0; I < HItems.size(); ++I) {
      if (I > 0)
        HOS << ",";
      HOS << HItems[I].first << ":" << HItems[I].second;
    }
    HOS << "}";
    errs() << "AUDIT_TREEDP_SUMMARY fn=" << F.getName()
           << " nodes=" << GroupDPStats.TotalNodes
           << " clones=" << GroupDPStats.Sandboxes
           << " op_calls=" << GroupDPStats.OpCalls
           << " reeval=" << GroupDPStats.Reevals
           << " reused=" << GroupDPStats.Reused
           << " mw_nodes=" << GroupDPStats.MultiWayNodes
           << " greedy_fb=" << GroupDPStats.GreedyFallbacks
           << " elseif_cmp=" << GroupDPStats.ElseIfCompetes
           << " elseif_diff=" << GroupDPStats.ElseIfDiffs
           << " n_hist=" << HOS.str()
           << " total_ms=" << format("%.2f", GroupDPStats.TotalEvalMs)
           << " choices_a=" << GroupDPStats.ChoicesA
           << " choices_b=" << GroupDPStats.ChoicesB
           << " choices_c=" << GroupDPStats.ChoicesC << "\n";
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
