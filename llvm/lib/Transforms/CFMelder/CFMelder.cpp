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
#include "DARMCostModel.h"
#include "DDGB2BMelder.h"
#include "DispatchPoint.h"
#include "MultiWayMelder.h"
#include "RegionMelder.h"
#include "llvm/ADT/Hashing.h"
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
#include "llvm/IR/Verifier.h"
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
#include <map>
#include <tuple>

using namespace llvm;

#define DEBUG_TYPE "cfmelder"

static cl::opt<bool>
    ForceMerging("force-cf-merging", cl::init(false), cl::Hidden,
                 cl::desc("Always perform merging regardless of target"));

static cl::opt<bool>
    RunCFMelderAnalysisOnly("cfmelder-analysis-only", cl::init(false),
                            cl::Hidden,
                            cl::desc("Run control-melding analysis only"));

static cl::opt<std::string>
    RunCFMeldingOnlyOnFunction("run-cfmelding-on-function", cl::init(""), cl::Hidden,
      cl::desc("Limit CFMelding for this function only"));

static cl::opt<bool>
    NoSimplifyCFGAfterMelding("no-simplifycfg-after-melding", cl::init(false), cl::Hidden,
    cl::desc("Do not simplify the CFG after control-flow melding"));

static cl::opt<bool>
    AuditCascadeIters(
        "darm-audit-cascade", cl::init(false), cl::Hidden,
        cl::desc("Log fixed-point greedy iteration count, commits, and cache "
                 "hit rate per function"));

static cl::opt<bool> DispatchK2Only(
    "darm-dispatch-k2-only", cl::init(false), cl::Hidden,
    cl::desc("Recognize only legacy-compatible two-way branch dispatches"));
static cl::opt<bool> GreedyNoCache(
    "darm-greedy-no-cache", cl::init(false), cl::Hidden,
    cl::desc("Re-evaluate every dispatch candidate after each merge"));
static cl::opt<bool> GreedyVerifyCache(
    "darm-greedy-verify-cache", cl::init(false), cl::Hidden,
    cl::desc("Re-evaluate every cache hit and require identical gain"));
static cl::opt<bool> AuditGain(
    "darm-audit-gain", cl::init(false), cl::Hidden,
    cl::desc("Audit estimated and observed dispatch merge costs"));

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

static bool runDispatchGreedy(Function &F, DominatorTree &DT,
                              PostDominatorTree &PDT, LoopInfo &LI,
                              TargetTransformInfo &TTI, AAResults *AA,
                              DDGPassState &PassState) {
  struct BlockIdentity {
    WeakTrackingVH Handle;
    uint64_t ID;
    BlockIdentity(BasicBlock *BB, uint64_t ID) : Handle(BB), ID(ID) {}
  };
  struct CachedPair {
    bool Feasible = false;
    double Gain = 0.0;
    double OuterCredit = 0.0;
    TemporaryDispatchPair::Cost Cost;
    SmallVector<uint64_t, 16> RegionIDs;
  };
  struct StaticCost {
    double Instructions = 0.0;
    double Phis = 0.0;
    double Dispatch = 0.0;
    double total() const { return Instructions + Phis + Dispatch; }
  };
  auto staticCost = [&](const Function &Fn) {
    const DARMCostModel CM = getDARMCostModel();
    const DataLayout &DL = F.getParent()->getDataLayout();
    StaticCost Cost;
    for (const BasicBlock &BB : Fn)
      for (const Instruction &I : BB) {
        if (auto *PN = dyn_cast<PHINode>(&I)) {
          if (PN->getNumIncomingValues() > 1)
            for (unsigned J = 1; J < PN->getNumIncomingValues(); ++J)
              Cost.Phis += CM.getSelectCost(PN->getIncomingValue(0),
                                            PN->getIncomingValue(J), DL);
        } else if (auto *BI = dyn_cast<BranchInst>(&I)) {
          if (BI->isConditional())
            Cost.Dispatch += CM.CostSplit2Way;
        } else if (auto *SI = dyn_cast<SwitchInst>(&I)) {
          Cost.Dispatch += SI->getNumCases() * CM.CostSplit2Way;
        } else if (!I.isTerminator()) {
          Cost.Instructions += CM.getInstructionWeight(&I, DL);
        }
      }
    return Cost;
  };
  auto instructionCount = [](const Function &Fn) {
    unsigned Count = 0;
    for (const BasicBlock &BB : Fn)
      Count += BB.size();
    return Count;
  };
  auto switchTargetCount = [](const SwitchInst &SI) {
    SmallPtrSet<const BasicBlock *, 16> Targets;
    for (const BasicBlock *Succ : successors(SI.getParent()))
      Targets.insert(Succ);
    return Targets.size();
  };
  double AuditErrorSum = 0.0, AuditErrorMax = 0.0;
  unsigned AuditSignFlips = 0, AuditOverestimates = 0;
  using Key = std::tuple<uint64_t, uint64_t, uint64_t>;
  std::vector<std::unique_ptr<BlockIdentity>> Identities;
  DenseMap<BasicBlock *, uint64_t> IDs;
  uint64_t NextID = 1;
  auto idFor = [&](BasicBlock *BB) -> uint64_t {
    auto It = IDs.find(BB);
    if (It != IDs.end())
      return It->second;
    uint64_t ID = NextID++;
    IDs[BB] = ID;
    Identities.emplace_back(new BlockIdentity(BB, ID));
    return ID;
  };
  auto rebuildIDs = [&]() {
    IDs.clear();
    for (const auto &Record : Identities) {
      Value *V = Record->Handle;
      if (auto *BB = dyn_cast_or_null<BasicBlock>(V))
        IDs[BB] = Record->ID;
    }
  };
  auto collectRegionIDs = [&](BasicBlock *Root, BasicBlock *Join,
                              SmallVectorImpl<uint64_t> &Out) {
    Out.clear();
    for (BasicBlock &B : F)
      if (DT.dominates(Root, &B) &&
          (&B == Root || &B == Join ||
           (Join && PDT.dominates(Join, &B))))
        Out.push_back(idFor(&B));
    if (Join)
      Out.push_back(idFor(Join));
  };
  auto captureSnaps = [&](const GPUDivergenceAnalysis *DA) {
    DenseMap<const Instruction *, unsigned> Positions;
    for (const BasicBlock &BB : F) {
      unsigned Index = 0;
      for (const Instruction &I : BB)
        Positions[&I] = Index++;
    }
    auto operandHash = [&](Value *V) -> hash_code {
      if (auto *BB = dyn_cast<BasicBlock>(V))
        return hash_combine(V->getValueID(), idFor(BB));
      if (auto *I = dyn_cast<Instruction>(V))
        return hash_combine(V->getValueID(), idFor(I->getParent()),
                            Positions.lookup(I));
      if (auto *A = dyn_cast<Argument>(V))
        return hash_combine(V->getValueID(), A->getArgNo());
      // LLVM constants are uniqued by their type and value in this context.
      return hash_value(V);
    };
    DenseMap<uint64_t, size_t> Snaps;
    for (BasicBlock &BB : F) {
      hash_code H = hash_combine(BB.size(), pred_size(&BB));
      for (Instruction &I : BB) {
        H = hash_combine(H, I.getOpcode(), I.getType(), I.getNumOperands(),
                         I.getRawSubclassOptionalData(),
                         DA && DA->isDivergent(I));
        for (Value *V : I.operands())
          H = hash_combine(H, operandHash(V));
        if (auto *PN = dyn_cast<PHINode>(&I))
          for (BasicBlock *Pred : PN->blocks())
            H = hash_combine(H, idFor(Pred));
        if (auto *Cmp = dyn_cast<CmpInst>(&I))
          H = hash_combine(H, Cmp->getPredicate());
        if (auto *Load = dyn_cast<LoadInst>(&I))
          H = hash_combine(H, Load->isVolatile(), Load->getOrdering(),
                           Load->getAlignment());
        if (auto *Store = dyn_cast<StoreInst>(&I))
          H = hash_combine(H, Store->isVolatile(), Store->getOrdering(),
                           Store->getAlignment());
      }
      for (BasicBlock *Succ : successors(&BB))
        H = hash_combine(H, idFor(Succ));
      Snaps[idFor(&BB)] = H;
    }
    return Snaps;
  };
  std::map<Key, CachedPair> Cache;
  std::set<Key> FailedCommits;
  uint64_t CacheHits = 0, CacheMisses = 0;
  unsigned Commits = 0, CommitFailures = 0;
  const unsigned InitialBBCount = F.size();
  const unsigned MaxCascadeIters = std::max(256u, 4u * InitialBBCount);
  bool Changed = false;
  std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
  if (TTI.hasBranchDivergence())
    GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

  auto isDivergent = [&](const DispatchPoint &DP,
                         unsigned Left) -> bool {
    if (ForceMerging || !GPUDA)
      return true;
    if (DispatchK2Only)
      return GPUDA->isDivergent(*DP.DispatchBlocks[0]->getTerminator());
    if (DP.K == DispatchPoint::Switch)
      return GPUDA->isDivergent(*cast<SwitchInst>(
          DP.DispatchBlocks[0]->getTerminator())->getCondition());
    return DP.hasDivergentChainPrefix(
        Left, [&](const Value &V) { return GPUDA->isDivergent(V); });
  };

  auto evaluate = [&](const DispatchPoint &DP, unsigned Left, unsigned Right,
                      DDGPassState &State, CachedPair &Out) -> bool {
    double &OutGain = Out.Gain;
    OutGain = 0.0;
    bool Divergent = isDivergent(DP, Left);
    if (SkipUniformBranchInDDG && !Divergent)
      return false;
    BasicBlock *Gate = DP.reusableBranch(Left, Right);
    TemporaryDispatchPair Prepared(DT, PDT, LI, &State);
    if (!Gate) {
      if (!Prepared.prepare(DP, Left, Right, Divergent))
        return false;
      Gate = Prepared.getGate();
    }
    bool Feasible = false;
    double MeldGain = 0.0, OuterCredit = 0.0;
    {
      RegionAnalyzer RA(Gate, DT, PDT);
      RA.computeRegionMatch();
      if (RA.hasAnyProfitableMatch()) {
        RegionMelder RM(RA, &TTI, GPUDA.get(), AA, &LI, &State);
        RM.setSandboxDryRun(true, F.getName());
        if (Prepared.getGate())
          RM.setAllowNegativeGain(true);
        Feasible = RM.evaluateMergeGain(0, MeldGain, &OuterCredit);
      }
    }
    if (Feasible) {
      OutGain = MeldGain;
      if (Prepared.getGate()) {
        auto Cost = Prepared.getCost(F.getParent()->getDataLayout());
        Out.OuterCredit = OuterCredit;
        Out.Cost = Cost;
        OutGain -= OuterCredit + Cost.Selector + Cost.Bridge;
        OutGain += Cost.Dispatch;
        if (DP.K == DispatchPoint::Switch)
          OutGain += getDARMCostModel().CostSplit2Way;
      }
    }
    Prepared.rollback();
    return Feasible;
  };

  for (unsigned Iter = 0;; ++Iter) {
    if (Iter >= MaxCascadeIters)
      report_fatal_error("CFMelder v7 exceeded MaxCascadeIters on function '" +
                         F.getName() + "'");
    ReversePostOrderTraversal<Function *> RPOT(&F);
    SmallVector<BasicBlock *, 64> RPO;
    for (BasicBlock *BB : RPOT) {
      idFor(BB);
      RPO.push_back(BB);
    }
    struct BestPair {
      BasicBlock *Root = nullptr;
      BasicBlock *LeftEntry = nullptr;
      BasicBlock *RightEntry = nullptr;
      unsigned Left = 0, Right = 0;
      double Gain = 0.0;
      Key CacheKey;
      CachedPair Audit;
    } Best;
    bool HasBest = false;
    for (BasicBlock *BB : RPO) {
      DispatchPoint DP;
      if (!DispatchPoint::recognizeAt(BB, DT, PDT, DP, DispatchK2Only))
        continue;
      if (DispatchK2Only && !DP.isLegacyTwoWayMergeLocation(PDT))
        continue;
      SmallVector<DispatchPoint::Candidate, 16> Candidates;
      DP.candidates(Candidates);
      for (const auto &C : Candidates) {
        Key K(idFor(BB), idFor(DP.Arms[C.Left].Entry),
              idFor(DP.Arms[C.Right].Entry));
        if (FailedCommits.count(K))
          continue;
        auto It = Cache.find(K);
        if (GreedyNoCache || It == Cache.end()) {
          ++CacheMisses;
          CachedPair E;
          collectRegionIDs(BB, DP.Join, E.RegionIDs);
          E.Feasible = evaluate(DP, C.Left, C.Right, PassState, E);
          if (GreedyNoCache)
            It = Cache.end();
          else
            It = Cache.insert({K, std::move(E)}).first;
          if (GreedyNoCache) {
            if (!E.Feasible || !getDARMCostModel().isProfitableGain(E.Gain))
              continue;
            if (!HasBest || E.Gain > Best.Gain + 1e-9) {
              Best = {BB, DP.Arms[C.Left].Entry, DP.Arms[C.Right].Entry,
                      C.Left, C.Right, E.Gain, K, CachedPair{}};
              Best.Audit = E;
              HasBest = true;
            }
            continue;
          }
        } else {
          ++CacheHits;
          if (GreedyVerifyCache) {
            DDGPassState CheckState = PassState;
            CachedPair Check;
            bool CheckFeasible =
                evaluate(DP, C.Left, C.Right, CheckState, Check);
            if (CheckFeasible != It->second.Feasible ||
                (CheckFeasible && Check.Gain != It->second.Gain))
              report_fatal_error("CFMelder v7 cache gain mismatch on '" +
                                 F.getName() + "'");
          }
        }
        const CachedPair &E = It->second;
        if (!E.Feasible || !getDARMCostModel().isProfitableGain(E.Gain))
          continue;
        if (!HasBest || E.Gain > Best.Gain + 1e-9) {
          Best = {BB, DP.Arms[C.Left].Entry, DP.Arms[C.Right].Entry,
                  C.Left, C.Right, E.Gain, K, CachedPair{}};
          Best.Audit = E;
          HasBest = true;
        }
      }
    }
    if (!HasBest)
      break;

    auto Before = captureSnaps(GPUDA.get());
    SmallVector<uint64_t, 32> Touched;
    DispatchPoint DP;
    if (!DispatchPoint::recognizeAt(Best.Root, DT, PDT, DP,
                                    DispatchK2Only))
      report_fatal_error("CFMelder v7 lost selected dispatch point");
    collectRegionIDs(Best.Root, DP.Join, Touched);
    StaticCost BeforeCost;
    if (AuditGain) {
      ValueToValueMapTy VMap;
      Function *AuditBefore = CloneFunction(&F, VMap);
      BeforeCost = staticCost(*AuditBefore);
      AuditBefore->eraseFromParent();
    }
    std::set<uint64_t> Affected(Touched.begin(), Touched.end());
    BasicBlock *Gate = DP.reusableBranch(Best.Left, Best.Right);
    bool Divergent = isDivergent(DP, Best.Left);
    unsigned BeforeInstCount = AuditGain ? instructionCount(F) : 0;
    unsigned BeforeSwitchTargets =
        AuditGain && DP.K == DispatchPoint::Switch
            ? switchTargetCount(*cast<SwitchInst>(
                  DP.DispatchBlocks[0]->getTerminator()))
            : 0;
    TemporaryDispatchPair Prepared(DT, PDT, LI, &PassState);
    if (!Gate) {
      if (!Prepared.prepare(DP, Best.Left, Best.Right, Divergent)) {
        if (AuditGain)
          report_fatal_error("CFMelder v7 selected pair could not prepare");
        FailedCommits.insert(Best.CacheKey);
        ++CommitFailures;
        continue;
      }
      Gate = Prepared.getGate();
    }
    if (AuditGain && Prepared.getGate()) {
      const auto Actual = Prepared.getCost(F.getParent()->getDataLayout());
      const auto &Expected = Best.Audit;
      auto equal = [](double A, double B) { return std::abs(A - B) <= 1e-9; };
      if (instructionCount(F) - BeforeInstCount !=
              Prepared.createdInstructionCount() ||
          (DP.K == DispatchPoint::Switch &&
           switchTargetCount(*cast<SwitchInst>(
               DP.DispatchBlocks[0]->getTerminator())) + 1 !=
               BeforeSwitchTargets) ||
          !equal(Actual.Selector, Expected.Cost.Selector) ||
          !equal(Actual.Bridge, Expected.Cost.Bridge) ||
          !equal(Actual.Dispatch, Expected.Cost.Dispatch) ||
          Prepared.isMarkedDivergent() !=
              (Divergent && PassState.FreshDivergentBBs.count(Gate)))
        report_fatal_error("CFMelder v7 dispatch cost or divergence audit mismatch");
    }
    bool Applied = false;
    {
      RegionAnalyzer RA(Gate, DT, PDT);
      RA.computeRegionMatch();
      if (RA.hasAnyProfitableMatch()) {
        RegionMelder RM(RA, &TTI, GPUDA.get(), AA, &LI, &PassState);
        if (Prepared.getGate())
          RM.setAllowNegativeGain(true);
        if (AuditGain) {
          double MeldGain = 0.0, OuterCredit = 0.0;
          if (!RM.evaluateMergeGain(0, MeldGain, &OuterCredit))
            report_fatal_error("CFMelder v7 selected pair lost feasibility");
          double RecomputedGain = MeldGain;
          if (Prepared.getGate()) {
            auto C = Prepared.getCost(F.getParent()->getDataLayout());
            RecomputedGain -= OuterCredit + C.Selector + C.Bridge;
            RecomputedGain += C.Dispatch;
            if (DP.K == DispatchPoint::Switch)
              RecomputedGain += getDARMCostModel().CostSplit2Way;
            if (std::abs(OuterCredit - Best.Audit.OuterCredit) > 1e-9)
              report_fatal_error("CFMelder v7 outer branch credit audit mismatch");
          }
          if (std::abs(RecomputedGain - Best.Gain) > 1e-9)
            report_fatal_error("CFMelder v7 evaluated and committed gains differ");
        }
        Applied = RM.merge(0);
      }
    }
    if (!Applied) {
#ifndef NDEBUG
      report_fatal_error("CFMelder v7 selected pair failed to commit");
#else
      if (AuditGain)
        report_fatal_error("CFMelder v7 selected pair failed to commit");
      Prepared.rollback();
      if (verifyFunction(F, &errs()))
        report_fatal_error("CFMelder v7 invalid IR after failed merge");
#endif
      FailedCommits.insert(Best.CacheKey);
      ++CommitFailures;
      continue;
    }
    Prepared.releaseAfterCommit();
    ++Commits;
    Changed = true;
    FailedCommits.clear();
    if (!NoSimplifyCFGAfterMelding)
      Utils::simplifyFunction(F, TTI);
    DT.recalculate(F);
    PDT.recalculate(F);
    LI.releaseMemory();
    LI.analyze(DT);
    if (TTI.hasBranchDivergence())
      GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);
    if (AuditGain) {
      StaticCost AfterCost = staticCost(F);
      double Actual = BeforeCost.total() - AfterCost.total();
      double Error = Best.Gain - Actual;
      AuditErrorSum += Error;
      AuditErrorMax = std::max(AuditErrorMax, std::abs(Error));
      AuditSignFlips += Actual <= 0.0;
      AuditOverestimates += Error > 1e-9;
      errs() << "AUDIT_GAIN fn=" << F.getName() << " estimate=" << Best.Gain
             << " actual=" << Actual << " error=" << Error
             << " delta_insts=" << BeforeCost.Instructions - AfterCost.Instructions
             << " delta_phis=" << BeforeCost.Phis - AfterCost.Phis
             << " delta_dispatch=" << BeforeCost.Dispatch - AfterCost.Dispatch
             << "\n";
    }
    rebuildIDs();
    auto After = captureSnaps(GPUDA.get());
    for (const auto &KV : Before) {
      auto It = After.find(KV.first);
      if (It == After.end() || It->second != KV.second)
        Affected.insert(KV.first);
    }
    for (auto It = Cache.begin(); It != Cache.end();) {
      bool Invalid = false;
      for (uint64_t ID : It->second.RegionIDs)
        if (Affected.count(ID) || !After.count(ID)) {
          Invalid = true;
          break;
        }
      if (Invalid) {
        It = Cache.erase(It);
      } else {
        ++It;
      }
    }
  }
  if (AuditCascadeIters || AuditGain)
    errs() << "AUDIT_CASCADE fn=" << F.getName()
           << " commits=" << Commits << " commit_failures=" << CommitFailures
           << " cache_hits=" << CacheHits << " cache_misses=" << CacheMisses
           << " cap=" << MaxCascadeIters << "\n";
  if (AuditGain)
    errs() << "AUDIT_GAIN_SUMMARY fn=" << F.getName()
           << " commits=" << Commits << " sign_flips=" << AuditSignFlips
           << " overestimates=" << AuditOverestimates
           << " mean_error=" << (Commits ? AuditErrorSum / Commits : 0.0)
           << " max_abs_error=" << AuditErrorMax << "\n";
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

  bool Changed = false, LocalChange = false;
  if (EnablePreCanonicalize) {
    if (canonicalizeBeforeCFMelder(F)) {
      Changed = true;
      DT.recalculate(F);
      PDT.recalculate(F);
      LI.releaseMemory();
      LI.analyze(DT);
    }
  }

  DDGPassState PassState;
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

  if (getDARMCostModel().Mode == DARMCostMode::Cycles) {
    StringRef TargetCPU = "gfx906";
    if (F.hasFnAttribute("target-cpu"))
      TargetCPU = F.getFnAttribute("target-cpu").getValueAsString();
    if (TargetCPU != "gfx906") {
      report_fatal_error(
          "CFMelder: cycle cost model (-darm-cost-mode=cycles) is only "
          "calibrated for gfx906, got target-cpu='" +
          TargetCPU + "' on function '" + F.getName() +
          "' (use -darm-cost-mode=insts for non-gfx906 targets)");
    }
  }

  // The legacy driver remains below until commit C removes its dead code.
  Changed |= runDispatchGreedy(F, DT, PDT, LI, TTI, AA, PassState);
  if (Changed)
    Utils::canonicalizePHIIncomingOrder(F);
  return Changed;

  // Fixed-point greedy driver with structural invalidation caching.
  enum class GreedyCandKind {
    TwoWay,
    OpaqueTail,
    GreedyFallback,
    IntervalGroup,
  };

  struct GreedyCandidate {
    BasicBlock *BB = nullptr;
    BasicBlock *ExitBB = nullptr;
    GreedyCandKind Kind = GreedyCandKind::TwoWay;
    double Gain = 0.0;
    SmallVector<IntervalGroupSpec, 8> Groups;
    SmallVector<std::pair<unsigned, unsigned>, 16> GreedyReplayPairs;
  };

  struct BBSnap {
    size_t InstCount = 0;
    unsigned PredCount = 0;
    SmallVector<BasicBlock *, 4> Succs;
    bool Divergent = true;
    bool operator==(const BBSnap &O) const {
      return InstCount == O.InstCount && PredCount == O.PredCount &&
             Divergent == O.Divergent && Succs == O.Succs;
    }
    bool operator!=(const BBSnap &O) const { return !(*this == O); }
  };

  struct CachedEval {
    bool Profitable = false;
    GreedyCandidate Cand;
    BasicBlock *ExitBB = nullptr;
    uint64_t Version = 0;
    SmallVector<BasicBlock *, 16> RegionBlocks;
  };

  auto captureSnaps = [&](const GPUDivergenceAnalysis *CurGPUDA) {
    DenseMap<BasicBlock *, BBSnap> Snaps;
    for (BasicBlock &B : F) {
      BBSnap S;
      S.InstCount = B.size();
      S.PredCount = pred_size(&B);
      for (BasicBlock *Succ : successors(&B))
        S.Succs.push_back(Succ);
      S.Divergent = CurGPUDA ? CurGPUDA->isDivergent(*B.getTerminator()) : true;
      Snaps[&B] = std::move(S);
    }
    return Snaps;
  };

  auto computeExitBB = [&](BasicBlock *BB,
                           const GPUDivergenceAnalysis *CurGPUDA,
                           bool &OutIsMW) -> BasicBlock * {
    BasicBlock *MWExit = nullptr;
    OutIsMW = MultiWayMelder::hasCandidateAt(BB, DT, PDT, LI, CurGPUDA,
                                             ForceMerging, MWExit);
    auto *PNode = PDT.getNode(BB);
    BasicBlock *IDomExit =
        (PNode && PNode->getIDom()) ? PNode->getIDom()->getBlock() : nullptr;
    return (OutIsMW && MWExit && PDT.dominates(MWExit, BB)) ? MWExit : IDomExit;
  };

  auto collectRegionBlocks = [&](BasicBlock *EntryBB, BasicBlock *ExitBB,
                                 SmallVectorImpl<BasicBlock *> &Out) {
    Out.clear();
    for (BasicBlock &B : F) {
      if (!DT.dominates(EntryBB, &B))
        continue;
      if (ExitBB && (&B == ExitBB || !PDT.dominates(ExitBB, &B)))
        continue;
      Out.push_back(&B);
    }
  };

  auto evaluateAt = [&](BasicBlock *BB, BasicBlock *ExitBB, bool IsMWValid,
                        const GPUDivergenceAnalysis *CurGPUDA,
                        GreedyCandidate &BestAtBB) -> bool {
    bool Found = false;
    BestAtBB = GreedyCandidate();
    BestAtBB.BB = BB;
    BestAtBB.ExitBB = ExitBB;

    auto consider = [&](GreedyCandidate &&C) {
      if (!ForceMerging && C.Gain <= 1e-9)
        return;
      if (!Found || C.Gain > BestAtBB.Gain + 1e-9 ||
          (std::abs(C.Gain - BestAtBB.Gain) <= 1e-9 &&
           static_cast<int>(C.Kind) > static_cast<int>(BestAtBB.Kind))) {
        BestAtBB = std::move(C);
        Found = true;
      }
    };

    if (IsMWValid) {
      MultiWayPattern Pat;
      if (MultiWayMelder::recognizePatternAt(BB, DT, PDT, LI, CurGPUDA,
                                             ForceMerging, Pat,
                                             /*AllowOverMaxArms=*/true)) {
        if (Pat.ExceededMaxArms) {
          double G = 0.0;
          SmallVector<std::pair<unsigned, unsigned>, 16> Replay;
          if (MultiWayMelder::evaluateGreedyFallbackAt(
                  BB, DT, PDT, LI, TTI, CurGPUDA, AA, ForceMerging, G, &Replay,
                  F.getName(), &PassState)) {
            GreedyCandidate C;
            C.BB = BB;
            C.ExitBB = ExitBB;
            C.Kind = GreedyCandKind::GreedyFallback;
            C.Gain = G;
            C.GreedyReplayPairs = std::move(Replay);
            consider(std::move(C));
          }
        } else {
          double G = 0.0;
          SmallVector<IntervalGroupSpec, 8> Groups;
          if (MultiWayMelder::evaluateIntervalGroupingAt(
                  F, BB, DT, PDT, LI, TTI, CurGPUDA, AA, ForceMerging, G,
                  Groups, &PassState)) {
            GreedyCandidate C;
            C.BB = BB;
            C.ExitBB = ExitBB;
            C.Kind = GreedyCandKind::IntervalGroup;
            C.Gain = G;
            C.Groups = std::move(Groups);
            consider(std::move(C));
          }
        }
      }

      double OTGain = 0.0;
      if (MultiWayMelder::evaluateOpaqueTailAt(BB, DT, LI, TTI, CurGPUDA, AA,
                                               ForceMerging, OTGain,
                                               F.getName(), &PassState)) {
        GreedyCandidate C;
        C.BB = BB;
        C.ExitBB = ExitBB;
        C.Kind = GreedyCandKind::OpaqueTail;
        C.Gain = OTGain;
        consider(std::move(C));
      }
    }

    if (Utils::isValidMergeLocation(*BB, PDT)) {
      if (!SkipUniformBranchInDDG || !CurGPUDA || ForceMerging ||
          CurGPUDA->isDivergent(*BB->getTerminator())) {
        RegionAnalyzer RA(BB, DT, PDT);
        RA.computeRegionMatch();
        if (RA.hasAnyProfitableMatch()) {
          RegionMelder RM(RA, &TTI, CurGPUDA, AA, &LI, &PassState);
          RM.setSandboxDryRun(true, F.getName());
          double G = 0.0;
          if (RM.evaluateMergeGain(0, G) && (ForceMerging || G > 1e-9)) {
            GreedyCandidate C;
            C.BB = BB;
            C.ExitBB = ExitBB;
            C.Kind = GreedyCandKind::TwoWay;
            C.Gain = G;
            consider(std::move(C));
          }
        }
      }
    }

    return Found;
  };

  auto applyCandidate = [&](const GreedyCandidate &C,
                            const GPUDivergenceAnalysis *CurGPUDA) -> bool {
    bool Applied = false;
    switch (C.Kind) {
    case GreedyCandKind::IntervalGroup: {
      MultiWayPattern Pat;
      if (MultiWayMelder::recognizePatternAt(C.BB, DT, PDT, LI, CurGPUDA,
                                             ForceMerging, Pat,
                                             /*AllowOverMaxArms=*/false)) {
        Applied = MultiWayMelder::applyIntervalGrouping(
            Pat, C.Groups, DT, PDT, LI, TTI, CurGPUDA, AA, ForceMerging,
            /*IsSandbox=*/false, F.getName(), &PassState);
      }
      break;
    }
    case GreedyCandKind::GreedyFallback:
      Applied = MultiWayMelder::applyGreedyFallbackAt(
          C.BB, DT, PDT, LI, TTI, CurGPUDA, AA, ForceMerging,
          &C.GreedyReplayPairs, /*IsSandbox=*/false, F.getName(), &PassState);
      break;
    case GreedyCandKind::OpaqueTail:
      Applied = MultiWayMelder::applyOpaqueTailAt(
          C.BB, DT, PDT, LI, TTI, CurGPUDA, AA, ForceMerging,
          /*IsSandbox=*/false, F.getName(), &PassState);
      break;
    case GreedyCandKind::TwoWay: {
      if (Utils::isValidMergeLocation(*C.BB, PDT)) {
        RegionAnalyzer RA(C.BB, DT, PDT);
        RA.computeRegionMatch();
        if (RA.hasAnyProfitableMatch()) {
          RegionMelder RM(RA, &TTI, CurGPUDA, AA, &LI, &PassState);
          Applied = RM.merge(0);
        }
      }
      break;
    }
    }
    if (Applied) {
      if (!NoSimplifyCFGAfterMelding)
        Utils::simplifyFunction(F, TTI);
      DT.recalculate(F);
      PDT.recalculate(F);
      LI.releaseMemory();
      LI.analyze(DT);
    }
    return Applied;
  };

  SmallPtrSet<BasicBlock *, 16> RejectedBBs;
  DenseMap<BasicBlock *, CachedEval> CandCache;
  uint64_t IRVersion = 1;
  uint64_t CacheHits = 0;
  uint64_t CacheMisses = 0;
  unsigned Commits = 0;

  const unsigned InitialBBCount = static_cast<unsigned>(F.size());
  const unsigned MaxCascadeIters = std::max(256u, 4u * InitialBBCount);
  unsigned CascadeIters = 0;

  std::unique_ptr<GPUDivergenceAnalysis> GPUDA;
  if (TTI.hasBranchDivergence())
    GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

  do {
    if (CascadeIters >= MaxCascadeIters) {
      report_fatal_error(
          "CFMelder fixed-point greedy loop exceeded MaxCascadeIters (" +
          Twine(MaxCascadeIters) + ") on function '" + F.getName() + "'");
    }
    ++CascadeIters;
    LocalChange = false;

    // Assign deterministic RPO indices for tie-breaking equal gains.
    ReversePostOrderTraversal<Function *> RPOT(&F);
    DenseMap<BasicBlock *, unsigned> RPOIndex;
    SmallVector<BasicBlock *, 64> RPOOrder;
    for (BasicBlock *BB : RPOT) {
      RPOIndex[BB] = static_cast<unsigned>(RPOOrder.size());
      RPOOrder.push_back(BB);
    }

    bool HasBest = false;
    GreedyCandidate BestCand;
    unsigned BestRPO = std::numeric_limits<unsigned>::max();

    for (BasicBlock *BB : RPOOrder) {
      if (RejectedBBs.count(BB))
        continue;

      bool IsRMValid = Utils::isValidMergeLocation(*BB, PDT);
      bool IsMWValid = false;
      BasicBlock *ExitBB = computeExitBB(BB, GPUDA.get(), IsMWValid);
      if (!IsRMValid && !IsMWValid)
        continue;
      if (!IsMWValid && SkipUniformBranchInDDG && GPUDA && !ForceMerging &&
          !GPUDA->isDivergent(*BB->getTerminator())) {
        RejectedBBs.insert(BB);
        continue;
      }

      auto It = CandCache.find(BB);
      if (It != CandCache.end()) {
        ++CacheHits;
      } else {
        ++CacheMisses;
        CachedEval Entry;
        Entry.ExitBB = ExitBB;
        Entry.Version = IRVersion;
        collectRegionBlocks(BB, ExitBB, Entry.RegionBlocks);
        Entry.Profitable =
            evaluateAt(BB, ExitBB, IsMWValid, GPUDA.get(), Entry.Cand);
        It = CandCache.insert({BB, std::move(Entry)}).first;
      }

      if (!It->second.Profitable)
        continue;

      const GreedyCandidate &C = It->second.Cand;
      unsigned CurRPO = RPOIndex[BB];
      if (!HasBest || C.Gain > BestCand.Gain + 1e-9 ||
          (std::abs(C.Gain - BestCand.Gain) <= 1e-9 && CurRPO < BestRPO)) {
        HasBest = true;
        BestCand = C;
        BestRPO = CurRPO;
      }
    }

    if (!HasBest)
      break;

    // Snapshot pre-commit CFG/instructions and identify modified region +
    // ancestor candidates so untouched candidates stay cached.
    auto PreSnaps = captureSnaps(GPUDA.get());
    SmallPtrSet<BasicBlock *, 32> PreModifiedRegion;
    {
      SmallVector<BasicBlock *, 16> RegBBs;
      collectRegionBlocks(BestCand.BB, BestCand.ExitBB, RegBBs);
      for (BasicBlock *B : RegBBs)
        PreModifiedRegion.insert(B);
      PreModifiedRegion.insert(BestCand.BB);
      if (BestCand.ExitBB)
        PreModifiedRegion.insert(BestCand.ExitBB);
    }

    SmallPtrSet<BasicBlock *, 32> InvalidateSet;
    InvalidateSet.insert(BestCand.BB);
    for (const auto &KV : CandCache) {
      BasicBlock *CandBB = KV.first;
      const CachedEval &E = KV.second;
      if (PreModifiedRegion.count(CandBB) ||
          (E.ExitBB && PreModifiedRegion.count(E.ExitBB)) ||
          DT.dominates(CandBB, BestCand.BB)) {
        InvalidateSet.insert(CandBB);
        continue;
      }
      for (BasicBlock *RB : E.RegionBlocks) {
        if (PreModifiedRegion.count(RB)) {
          InvalidateSet.insert(CandBB);
          break;
        }
      }
    }

    if (applyCandidate(BestCand, GPUDA.get())) {
      LocalChange = true;
      Changed = true;
      ++Commits;
      ++IRVersion;
      if (ForceMerging)
        RejectedBBs.insert(BestCand.BB);

      if (TTI.hasBranchDivergence())
        GPUDA = std::make_unique<GPUDivergenceAnalysis>(F, DT, PDT, LI, TTI);

      auto PostSnaps = captureSnaps(GPUDA.get());
      SmallPtrSet<BasicBlock *, 32> LiveBBs;
      SmallPtrSet<BasicBlock *, 32> ChangedBBs;
      for (BasicBlock &B : F) {
        LiveBBs.insert(&B);
        auto ItPre = PreSnaps.find(&B);
        if (ItPre == PreSnaps.end() || ItPre->second != PostSnaps[&B])
          ChangedBBs.insert(&B);
      }

      // Drop invalidated, erased, or CFG-modified entries from CandCache.
      SmallVector<BasicBlock *, 32> ToErase;
      for (const auto &KV : CandCache) {
        BasicBlock *CandBB = KV.first;
        const CachedEval &E = KV.second;
        if (!LiveBBs.count(CandBB) || InvalidateSet.count(CandBB) ||
            ChangedBBs.count(CandBB)) {
          ToErase.push_back(CandBB);
          continue;
        }
        bool CurMW = false;
        BasicBlock *CurExit = computeExitBB(CandBB, GPUDA.get(), CurMW);
        if (CurExit != E.ExitBB || (E.ExitBB && !LiveBBs.count(E.ExitBB))) {
          ToErase.push_back(CandBB);
          continue;
        }
        for (BasicBlock *RB : E.RegionBlocks) {
          if (!LiveBBs.count(RB) || ChangedBBs.count(RB)) {
            ToErase.push_back(CandBB);
            break;
          }
        }
      }
      for (BasicBlock *BB : ToErase)
        CandCache.erase(BB);

      // Re-allow previously rejected blocks if their CFG changed.
      SmallVector<BasicBlock *, 16> Unreject;
      for (BasicBlock *RBB : RejectedBBs) {
        if (!LiveBBs.count(RBB) || ChangedBBs.count(RBB))
          Unreject.push_back(RBB);
      }
      for (BasicBlock *RBB : Unreject)
        RejectedBBs.erase(RBB);
    } else {
      RejectedBBs.insert(BestCand.BB);
      CandCache.erase(BestCand.BB);
      LocalChange = true; // Continue evaluating remaining candidates.
    }
  } while (LocalChange);

  if (AuditCascadeIters) {
    uint64_t TotalLookups = CacheHits + CacheMisses;
    double HitRate = TotalLookups > 0
                         ? (100.0 * static_cast<double>(CacheHits) /
                            static_cast<double>(TotalLookups))
                         : 0.0;
    errs() << "AUDIT_CASCADE fn=" << F.getName()
           << " init_bbs=" << InitialBBCount
           << " iters=" << CascadeIters
           << " commits=" << Commits
           << " cache_hits=" << CacheHits
           << " cache_misses=" << CacheMisses
           << " hit_rate=" << format("%.2f", HitRate)
           << " cap=" << MaxCascadeIters
           << " hit_cap=0\n";
  }

  // Canonicalize PHI incoming-block order deterministically by Function BB
  // list order so repeated runs produce byte-identical IR (eliminating LLVM
  // pointer-hash ordering in RegionReplicator/RegionMelder PHI updates).
  if (Changed)
    Utils::canonicalizePHIIncomingOrder(F);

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
