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
#include "DDGB2BMelder.h"
#include "MultiWayMelder.h"
#include "RegionMelder.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/DominanceFrontier.h"
#include "llvm/Analysis/DominanceFrontierImpl.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/RegionInfo.h"
#include "llvm/Analysis/RegionInfoImpl.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Frontend/OpenMP/OMP.h.inc"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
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
        cl::desc("Use exact bottom-up Tree DP over the SESE nesting forest to "
                 "select maximum-gain non-conflicting merges in DDG mode"));


    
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

static bool simplifyFunction(Function& F, TargetTransformInfo& TTI) {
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

  bool Changed = false, LocalChange = false;
  SmallPtrSet<BasicBlock *, 16> RejectedBBs;

  // In DDG mode, first collapse multi-way (N >= 3) divergent ladders and
  // switches via MultiWayMelder (balanced binary tree / cost-guided clustering
  // with Early Stop). Pure 2-way diamond flattening runs AFTER the main
  // B2B/R2R/B2R loop so it never asymmetrically flattens one side of an
  // isomorphic R2R region pair before RegionMelder can merge them.
  if (B2BMeldingMode == CFMelderB2BMode::DDG) {
    if (MultiWayMelder::run(F, DT, PDT, LI, TTI, AA, ForceMerging)) {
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
  do {
    LocalChange = false;
    TreeDPRetry = false;
    size_t RejectedBefore = RejectedBBs.size();

    std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
    if (B2BMeldingMode == CFMelderB2BMode::DDG && TTI.hasBranchDivergence()) {
      GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);
    }

    SmallVector<BasicBlock *, 64> WorkBBs;
    if (B2BMeldingMode == CFMelderB2BMode::DDG && EnableRegionTreeDP) {
      // Exact Region-Level Tree DP over the SESE nesting forest of valid
      // divergent merge locations:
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

      // 2. Exact pruning: isolated singletons have no nesting conflict and need
      //    no dry-run evaluation. Non-trivial nested trees (|T| >= 2) are
      //    solved by exact bottom-up Tree DP:
      //      DP[u] = max(Gain[u], sum_{c in Children[u]} DP[c]).
      SmallVector<std::pair<double, BasicBlock *>, 32> SelectedNested;
      SmallVector<BasicBlock *, 64> IsolatedSingletons;
      for (unsigned R = 0; R < NC; ++R) {
        if (Parent[R] >= 0)
          continue;
        if (Children[R].empty()) {
          IsolatedSingletons.push_back(CandBBs[R]);
          continue;
        }
        // Collect tree nodes in post-order for bottom-up DP
        SmallVector<unsigned, 16> PostNodes;
        std::function<void(unsigned)> collectPost = [&](unsigned U) {
          for (unsigned C : Children[U])
            collectPost(C);
          PostNodes.push_back(U);
        };
        collectPost(R);

        DenseMap<unsigned, double> Gain;
        DenseMap<unsigned, double> DP;
        DenseMap<unsigned, bool> Pick;
        DenseMap<unsigned, bool> IsSymBranchless;
        DenseMap<BasicBlock *, unsigned> BBToIdx;
        for (unsigned U : PostNodes)
          BBToIdx[CandBBs[U]] = U;

        for (unsigned U : PostNodes) {
          RegionAnalyzer MA(CandBBs[U], DT, PDT);
          MA.computeRegionMatch();
          bool TryDDGB2B = (MA.regionMatchSize() == 1 &&
                            !MA.requireRegionReplication() &&
                            !MA.getRegionMatchExitBlocks(0).first &&
                            !MA.getRegionMatchExitBlocks(0).second);
          double TotalG = 0.0;
          bool NodeBranchlessB2B = false;
          DenseMap<BasicBlock *, BasicBlock *> R2RTwin;
          if (MA.hasAnyProfitableMatch() || TryDDGB2B) {
            RegionMelder RM(MA, &TTI, GPUDA.get(), AA, &LI);
            for (unsigned I = 0; I < MA.regionMatchSize(); ++I) {
              if (!TryDDGB2B && !MA.isRegionMatchProfitable(I))
                continue;
              double G = 0.0;
              bool Brless = false;
              if (RM.evaluateMergeGain(I, G, &Brless) && G > 0.0) {
                TotalG += G;
                if (Brless && MA.regionMatchSize() == 1)
                  NodeBranchlessB2B = true;
                auto Ex = MA.getRegionMatchExitBlocks(I);
                if (!MA.requireRegionReplication() && Ex.first && Ex.second) {
                  auto Map = MA.getRegionMatch(I);
                  for (auto &KV : Map) {
                    R2RTwin[KV.first] = KV.second;
                    R2RTwin[KV.second] = KV.first;
                  }
                }
              }
            }
          }
          Gain[U] = TotalG;

          double ChildSum = 0.0;
          bool HasPosChild = false;
          bool AllChildrenSymBranchless = !R2RTwin.empty();
          for (unsigned C : Children[U]) {
            ChildSum += DP[C];
            if (DP[C] > 0.0) {
              HasPosChild = true;
              if (AllChildrenSymBranchless) {
                // Inductive non-conflict condition:
                // - If C is NOT inside U's matched R2R blocks (e.g. its twin
                //   just collapsed on the previous pass), collapsing C if it is
                //   branchless does NOT break U's matched R2R isomorphism.
                // - If C IS inside U's matched R2R blocks, collapsing C
                //   preserves isomorphism iff both C and its R2R twin are
                //   symmetric branchless subtrees (H == 0).
                auto TIt = R2RTwin.find(CandBBs[C]);
                if (!IsSymBranchless[C]) {
                  AllChildrenSymBranchless = false;
                } else if (TIt != R2RTwin.end()) {
                  auto IdxIt = BBToIdx.find(TIt->second);
                  if (IdxIt == BBToIdx.end() ||
                      Parent[IdxIt->second] != static_cast<int>(U) ||
                      !IsSymBranchless[IdxIt->second])
                    AllChildrenSymBranchless = false;
                }
              }
            }
          }

          if (TotalG > 0.0 && HasPosChild && AllChildrenSymBranchless) {
            // Symmetric branchless subtrees preserve U's isomorphism and turn
            // U into a cleaner branchless merge on the next pass: non-conflicting!
            DP[U] = TotalG + ChildSum;
            Pick[U] = false;
            IsSymBranchless[U] = true;
          } else if (TotalG > 0.0 && TotalG >= ChildSum) {
            DP[U] = TotalG;
            Pick[U] = true;
            IsSymBranchless[U] = NodeBranchlessB2B;
          } else {
            DP[U] = ChildSum;
            Pick[U] = false;
            IsSymBranchless[U] = false;
          }
        }

        if (DP[R] <= 0.0) {
          for (unsigned U : PostNodes)
            RejectedBBs.insert(CandBBs[U]);
        } else {
          std::function<void(unsigned)> collectChosen = [&](unsigned U) {
            if (Pick[U]) {
              SelectedNested.push_back({Gain[U], CandBBs[U]});
              return;
            }
            for (unsigned C : Children[U])
              collectChosen(C);
          };
          collectChosen(R);
        }
      }

      std::stable_sort(SelectedNested.begin(), SelectedNested.end(),
                       [](const std::pair<double, BasicBlock *> &A,
                          const std::pair<double, BasicBlock *> &B) {
                         return A.first > B.first;
                       });
      for (const auto &P : SelectedNested)
        WorkBBs.push_back(P.second);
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
             MA.regionMatchSize() == 1 && !MA.requireRegionReplication() &&
             !MA.getRegionMatchExitBlocks(0).first &&
             !MA.getRegionMatchExitBlocks(0).second);

        if (MA.hasAnyProfitableMatch() || TryDDGB2B) {
          INFO << "Melding candidate found\n";

          for (unsigned I = 0; I < MA.regionMatchSize(); I++) {
            // skip unprofitable melding (unless DDG B2B will evaluate NetGain)
            if (!TryDDGB2B && !MA.isRegionMatchProfitable(I))
              continue;
            RegionMelder RM(MA, &TTI, GPUDA.get(), AA, &LI);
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

  // If the main B2B/R2R/B2R loop transformed the CFG (e.g. R2R unified two
  // outer SwitchInst regions), run a post-R2R MultiWayMelder sweep to fold any
  // newly exposed or simplified multi-way patterns before pure-diamond
  // flattening.
  if (B2BMeldingMode == CFMelderB2BMode::DDG && MainLoopChanged &&
      !RunMeldingOnce) {
    if (MultiWayMelder::run(F, DT, PDT, LI, TTI, AA, ForceMerging)) {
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
                                                   ForceMerging)) {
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
