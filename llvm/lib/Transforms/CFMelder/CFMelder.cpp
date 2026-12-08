//===- CFMelder.cpp - Greedy control-flow melding ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
#include "llvm/Transforms/CFMelder/CFMelder.h"
#include "CFMelderUtils.h"
#include "DARMCostModel.h"
#include "DDGB2BMelder.h"
#include "DispatchPoint.h"
#include "RegionMelder.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/Hashing.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/DivergenceAnalysis.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/IR/Verifier.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/InstCombine/InstCombine.h"
#include "llvm/Transforms/Scalar.h"
#include <algorithm>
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

static cl::opt<bool> GreedyNoCache(
    "darm-greedy-no-cache", cl::init(false), cl::Hidden,
    cl::desc("Re-evaluate every dispatch candidate after each merge"));
static cl::opt<bool> GreedyVerifyCache(
    "darm-greedy-verify-cache", cl::init(false), cl::Hidden,
    cl::desc("Debug only: copy DDGPassState (including ILPCache) and "
             "re-evaluate every cache hit; this is slow"));
static cl::opt<bool> ReportStaticCost(
    "darm-report-static-cost", cl::init(false), cl::Hidden,
    cl::desc("Report the static IR cost of each function without melding"));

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

namespace {

struct PairEvaluation {
  bool Feasible = false;
  double Gain = 0.0;
  double OuterCredit = 0.0;
  unsigned RegionMatchIdx = 0;
  TemporaryDispatchPair::Cost Cost;
};

// A subtree candidate has the scope of its original branch, even when
// discovered while walking a longer chain rooted above that branch.
static std::pair<BasicBlock *, BasicBlock *>
candidateRegion(const DispatchPoint &DP, const DispatchPoint::Candidate &C,
                const PostDominatorTree &PDT) {
  if (BasicBlock *Branch = C.SubtreeBranch)
    return {Branch, PDT.getNode(Branch)->getIDom()->getBlock()};
  return {DP.DispatchBlocks.front(), DP.Join};
}

class GreedyPairCache {
  struct BlockIdentity {
    WeakVH Handle;
    uint64_t ID;
    BlockIdentity(const BasicBlock *BB, uint64_t ID)
        : Handle(const_cast<BasicBlock *>(BB)), ID(ID) {}
  };
  SmallVector<BlockIdentity, 32> Identities;
  DenseMap<const BasicBlock *, uint64_t> IDs;
  uint64_t NextID = 1;
  uint64_t idFor(const BasicBlock *BB) {
    auto It = IDs.find(BB);
    if (It != IDs.end())
      return It->second;
    uint64_t ID = NextID++;
    IDs[BB] = ID;
    Identities.emplace_back(BB, ID);
    return ID;
  }
  void rebuildIDs() {
    IDs.clear();
    llvm::erase_if(Identities, [](const auto &Record) {
      return !Record.Handle;
    });
    for (const auto &Record : Identities)
      IDs[cast<BasicBlock>(Record.Handle)] = Record.ID;
  }

public:
  using Key = std::tuple<bool, uint64_t, uint64_t, uint64_t, uint64_t>;
  struct Snapshot {
    DenseMap<uint64_t, size_t> Blocks;
    DenseMap<uint64_t, size_t> JoinPhis;
  };
  struct Entry {
    PairEvaluation Evaluation;
    SmallVector<uint64_t, 16> RegionIDs;
    uint64_t JoinID = 0;
  };
  std::map<Key, Entry> Entries;

  Key keyFor(const DispatchPoint &DP, const DispatchPoint::Candidate &C,
             const PostDominatorTree &PDT) {
    auto Scope = candidateRegion(DP, C, PDT);
    uint64_t Join = Scope.second ? idFor(Scope.second) : 0;
    if (C.SubtreeBranch) {
      auto *Term = C.SubtreeBranch->getTerminator();
      return {true, idFor(Scope.first), idFor(Term->getSuccessor(0)),
              idFor(Term->getSuccessor(1)), Join};
    }
    return {false, idFor(Scope.first), idFor(DP.Arms[C.Left].Entry),
            idFor(DP.Arms[C.Right].Entry), Join};
  }

  // Interior blocks strictly governed by [Root, Join) (excluding Join and
  // external ancestor definitions) for marking the committed region touched.
  SmallVector<uint64_t, 16> interiorIDs(Function &F, BasicBlock *Root,
                                        BasicBlock *Join, DominatorTree &DT,
                                        PostDominatorTree &PDT) {
    SmallVector<uint64_t, 16> Out;
    for (BasicBlock &B : F)
      if (&B != Join && DT.dominates(Root, &B) &&
          (&B == Root || (Join && PDT.dominates(Join, &B))))
        Out.push_back(idFor(&B));
    return Out;
  }

  SmallVector<uint64_t, 16> regionIDs(Function &F, BasicBlock *Root,
                                      BasicBlock *Join, DominatorTree &DT,
                                      PostDominatorTree &PDT) {
    SmallVector<const BasicBlock *, 16> Blocks;
    SmallPtrSet<const BasicBlock *, 32> Seen;
    auto add = [&](const BasicBlock *BB) {
      if (Seen.insert(BB).second)
        Blocks.push_back(BB);
    };
    for (BasicBlock &B : F)
      if (&B != Join && DT.dominates(Root, &B) &&
          (&B == Root || (Join && PDT.dominates(Join, &B))))
        add(&B);

    // External definitions can change aliasing or operand costs in a region.
    // Join's PHINodes are tracked separately via JoinPhis so unrelated
    // predecessor changes on a shared exit/join block do not wipe the cache.
    SmallVector<uint64_t, 16> Out;
    for (size_t Index = 0; Index < Blocks.size(); ++Index) {
      const BasicBlock *BB = Blocks[Index];
      Out.push_back(idFor(BB));
      for (const Instruction &I : *BB)
        for (const Value *V : I.operands())
          if (auto *Def = dyn_cast<Instruction>(V))
            if (Def->getParent() != Join)
              add(Def->getParent());
    }
    return Out;
  }

  uint64_t joinID(BasicBlock *Join) { return Join ? idFor(Join) : 0; }

  Snapshot capture(Function &F, const GPUDivergenceAnalysis *DA) {
    DenseMap<const Instruction *, unsigned> Positions;
    for (const BasicBlock &BB : F) {
      unsigned Index = 0;
      for (const Instruction &I : BB)
        Positions[&I] = Index++;
    }
    auto operandHash = [&](const auto &Hash, const Value *V) -> hash_code {
      hash_code H = hash_combine(V->getValueID(), V->getType());
      if (auto *BB = dyn_cast<BasicBlock>(V))
        return hash_combine(H, idFor(BB));
      if (auto *I = dyn_cast<Instruction>(V))
        return hash_combine(H, idFor(I->getParent()),
                            Positions.lookup(I));
      if (auto *A = dyn_cast<Argument>(V))
        return hash_combine(H, A->getArgNo());
      if (auto *Int = dyn_cast<ConstantInt>(V))
        return hash_combine(H, Int->getValue());
      if (auto *FP = dyn_cast<ConstantFP>(V))
        return hash_combine(H, FP->getValueAPF().bitcastToAPInt());
      if (auto *Data = dyn_cast<ConstantDataSequential>(V))
        return hash_combine(H, Data->getRawDataValues());
      // Pointer hashes only compare snapshots within this process. They
      // must not determine ordering or be compared across processes.
      if (isa<GlobalValue>(V))
        return hash_combine(H, V->getName(), V);
      if (auto *Expr = dyn_cast<ConstantExpr>(V))
        H = hash_combine(H, Expr->getOpcode(),
                         Expr->getRawSubclassOptionalData());
      if (auto *C = dyn_cast<Constant>(V)) {
        for (const Value *Op : C->operands())
          H = hash_combine(H, Hash(Hash, Op));
        return H;
      }
      return hash_combine(H, V);
    };
    Snapshot Snaps;
    for (BasicBlock &BB : F) {
      hash_code H = hash_combine(BB.size(), pred_size(&BB));
      hash_code PhiH = hash_combine(0u);
      unsigned NumPhis = 0;
      for (Instruction &I : BB) {
        hash_code IH = hash_combine(I.getOpcode(), I.getType(),
                                    I.getNumOperands(),
                                    I.getRawSubclassOptionalData(),
                                    DA && DA->isDivergent(I));
        for (Value *V : I.operands())
          IH = hash_combine(IH, operandHash(operandHash, V));
        SmallVector<std::pair<unsigned, MDNode *>, 4> Metadata;
        I.getAllMetadataOtherThanDebugLoc(Metadata);
        for (const auto &Entry : Metadata)
          IH = hash_combine(IH, Entry.first, Entry.second);
        if (auto *PN = dyn_cast<PHINode>(&I)) {
          for (BasicBlock *Pred : PN->blocks())
            IH = hash_combine(IH, idFor(Pred));
          PhiH = hash_combine(PhiH, IH);
          ++NumPhis;
        }
        if (auto *Cmp = dyn_cast<CmpInst>(&I))
          IH = hash_combine(IH, Cmp->getPredicate());
        if (auto *Load = dyn_cast<LoadInst>(&I))
          IH = hash_combine(IH, Load->isVolatile(), Load->getOrdering(),
                            Load->getAlign().value());
        if (auto *Store = dyn_cast<StoreInst>(&I))
          IH = hash_combine(IH, Store->isVolatile(), Store->getOrdering(),
                            Store->getAlign().value());
        H = hash_combine(H, IH);
      }
      for (BasicBlock *Succ : successors(&BB))
        H = hash_combine(H, idFor(Succ));
      uint64_t ID = idFor(&BB);
      Snaps.Blocks[ID] = H;
      Snaps.JoinPhis[ID] = hash_combine(NumPhis, PhiH);
    }
    return Snaps;
  }

  void invalidate(Function &F, const GPUDivergenceAnalysis *DA,
                  const Snapshot &Before, ArrayRef<uint64_t> TouchedInterior) {
    rebuildIDs();
    auto After = capture(F, DA);
    DenseSet<uint64_t> Affected(TouchedInterior.begin(), TouchedInterior.end());
    for (const auto &KV : Before.Blocks) {
      auto It = After.Blocks.find(KV.first);
      if (It == After.Blocks.end() || It->second != KV.second)
        Affected.insert(KV.first);
    }
    DenseSet<uint64_t> AffectedJoins;
    for (const auto &KV : Before.JoinPhis) {
      auto It = After.JoinPhis.find(KV.first);
      if (It == After.JoinPhis.end() || It->second != KV.second)
        AffectedJoins.insert(KV.first);
    }
    for (auto It = Entries.begin(); It != Entries.end();) {
      bool StaleJoin = It->second.JoinID != 0 &&
                       (AffectedJoins.count(It->second.JoinID) ||
                        !After.JoinPhis.count(It->second.JoinID));
      if (StaleJoin ||
          llvm::any_of(It->second.RegionIDs, [&](uint64_t ID) {
            return Affected.count(ID) || !After.Blocks.count(ID);
          }))
        It = Entries.erase(It);
      else
        ++It;
    }
  }
};

struct StaticCost {
  double Instructions = 0.0;
  double Phis = 0.0;
  double Dispatch = 0.0;
  double total() const { return Instructions + Phis + Dispatch; }
};
static StaticCost staticCost(const Function &Fn) {
  const DARMCostModel CM = getDARMCostModel();
  const DataLayout &DL = Fn.getParent()->getDataLayout();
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
}

static double composeGain(double MeldGain, double OuterCredit,
                          const TemporaryDispatchPair::Cost &Cost) {
  return (MeldGain - (OuterCredit + Cost.Selector + Cost.Bridge)) +
         Cost.Dispatch;
}

} // namespace

static bool runDispatchGreedy(Function &F, DominatorTree &DT,
                              PostDominatorTree &PDT, LoopInfo &LI,
                              TargetTransformInfo &TTI, AAResults *AA,
                              DDGPassState &PassState) {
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
  GreedyPairCache Cache;
  using Key = GreedyPairCache::Key;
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
                         const DispatchPoint::Candidate &C) {
    if (ForceMerging || !GPUDA)
      return true;
    if (BasicBlock *Branch = C.SubtreeBranch)
      return GPUDA->isDivergent(
          *cast<BranchInst>(Branch->getTerminator())->getCondition());
    if (DP.K == DispatchPoint::Switch)
      return GPUDA->isDivergent(*cast<SwitchInst>(
          DP.DispatchBlocks[0]->getTerminator())->getCondition());
    return DP.hasDivergentChainPrefix(
        C.Left, [&](const Value &V) { return GPUDA->isDivergent(V); });
  };

  auto evaluate = [&](const DispatchPoint &DP,
                      const DispatchPoint::Candidate &C, DDGPassState &State,
                      PairEvaluation &Out) -> bool {
    double &OutGain = Out.Gain;
    OutGain = 0.0;
    bool Divergent = isDivergent(DP, C);
    if (SkipUniformBranchInDDG && !Divergent)
      return false;
    BasicBlock *Gate = C.SubtreeBranch ? C.SubtreeBranch
                                      : DP.reusableBranch(C.Left, C.Right);
    TemporaryDispatchPair Prepared(DT, PDT, LI, &State);
    if (!Gate) {
      if (!Prepared.prepare(DP, C.Left, C.Right, Divergent))
        return false;
      Gate = Prepared.getGate();
    }
    bool Feasible = false;
    double MeldGain = 0.0, OuterCredit = 0.0;
    unsigned BestMatchIdx = 0;
    {
      RegionAnalyzer RA(Gate, DT, PDT);
      RA.computeRegionMatch();
      if (RA.hasAnyProfitableMatch()) {
        RegionMelder RM(RA, GPUDA.get(), AA, &LI, &State);
        if (Prepared.getGate())
          RM.setAllowNegativeGain(true);
        unsigned NumMatches = RA.regionMatchSize();
        for (unsigned Idx = 0; Idx < NumMatches; ++Idx) {
          double CandGain = 0.0, CandOuter = 0.0;
          if (!RM.evaluateMergeGain(Idx, CandGain, &CandOuter))
            continue;
          if (!Feasible || CandGain > MeldGain + 1e-9) {
            Feasible = true;
            MeldGain = CandGain;
            OuterCredit = CandOuter;
            BestMatchIdx = Idx;
          }
        }
      }
    }
    if (Feasible) {
      OutGain = MeldGain;
      Out.RegionMatchIdx = BestMatchIdx;
      if (Prepared.getGate()) {
        auto Cost = Prepared.getCost(F.getParent()->getDataLayout());
        Out.OuterCredit = OuterCredit;
        Out.Cost = Cost;
        OutGain = composeGain(MeldGain, OuterCredit, Cost);
      }
    }
    Prepared.rollback();
    return Feasible;
  };

  struct BestPair {
    DispatchPoint DP;
    DispatchPoint::Candidate Candidate;
    Key CacheKey;
    PairEvaluation Evaluation;
  };

  auto findBest = [&]() -> Optional<BestPair> {
    Optional<BestPair> Best;
    std::set<Key> SeenSubtreePairs;
    ReversePostOrderTraversal<Function *> RPO(&F);
    for (BasicBlock *BB : RPO) {
      DispatchPoint DP;
      if (!DispatchPoint::recognizeAt(BB, DT, PDT, DP))
        continue;
      SmallVector<DispatchPoint::Candidate, 16> Candidates;
      DP.candidates(Candidates);
      for (const auto &C : Candidates) {
        Key K = Cache.keyFor(DP, C, PDT);
        if (FailedCommits.count(K) ||
            (C.SubtreeBranch && !SeenSubtreePairs.insert(K).second))
          continue;

        PairEvaluation Local;
        const PairEvaluation *E = &Local;
        auto It = Cache.Entries.find(K);
        if (GreedyNoCache || It == Cache.Entries.end()) {
          ++CacheMisses;
          Local.Feasible = evaluate(DP, C, PassState, Local);
          if (!GreedyNoCache) {
            auto Scope = candidateRegion(DP, C, PDT);
            auto Region = Cache.regionIDs(F, Scope.first, Scope.second, DT, PDT);
            uint64_t JID = Cache.joinID(Scope.second);
            E = &Cache.Entries
                     .emplace(K, GreedyPairCache::Entry{Local, Region, JID})
                     .first->second.Evaluation;
          }
        } else {
          ++CacheHits;
          E = &It->second.Evaluation;
          if (GreedyVerifyCache) {
            DDGPassState CheckState = PassState;
            PairEvaluation Check;
            Check.Feasible = evaluate(DP, C, CheckState, Check);
            if (Check.Feasible != E->Feasible ||
                (Check.Feasible && (Check.Gain != E->Gain ||
                                    Check.RegionMatchIdx != E->RegionMatchIdx)))
              report_fatal_error("CFMelder v7 cache gain mismatch on '" +
                                 F.getName() + "'");
          }
        }
        if (E->Feasible && getDARMCostModel().isProfitableGain(E->Gain) &&
            (!Best || E->Gain > Best->Evaluation.Gain + 1e-9))
          Best = BestPair{DP, C, K, *E};
      }
    }
    return Best;
  };

  auto commit = [&](const BestPair &Best) {
    const DispatchPoint &DP = Best.DP;
    const DispatchPoint::Candidate &C = Best.Candidate;
    const auto &Expected = Best.Evaluation;
    BasicBlock *Gate = C.SubtreeBranch ? C.SubtreeBranch
                                      : DP.reusableBranch(C.Left, C.Right);
    bool Divergent = isDivergent(DP, C);
    unsigned BeforeInstCount = AuditGain ? instructionCount(F) : 0;
    unsigned BeforeSwitchTargets =
        AuditGain && DP.K == DispatchPoint::Switch
            ? switchTargetCount(*cast<SwitchInst>(
                  DP.DispatchBlocks[0]->getTerminator()))
            : 0;
    TemporaryDispatchPair Prepared(DT, PDT, LI, &PassState);
    if (!Gate) {
      if (!Prepared.prepare(DP, C.Left, C.Right, Divergent))
        report_fatal_error("CFMelder v7 selected pair could not prepare");
      Gate = Prepared.getGate();
    }
    if (AuditGain && Prepared.getGate()) {
      const auto Actual = Prepared.getCost(F.getParent()->getDataLayout());
      auto equal = [](double A, double B) { return std::abs(A - B) <= 1e-9; };
      if (!Gate->getUniquePredecessor() ||
          instructionCount(F) - BeforeInstCount !=
              Prepared.netInstructionIncrease() ||
          (DP.K == DispatchPoint::Switch &&
           switchTargetCount(*cast<SwitchInst>(
               DP.DispatchBlocks[0]->getTerminator())) + 1 !=
               BeforeSwitchTargets) ||
          !equal(Actual.Selector, Expected.Cost.Selector) ||
          !equal(Actual.Bridge, Expected.Cost.Bridge) ||
          !equal(Actual.Dispatch, Expected.Cost.Dispatch))
        report_fatal_error("CFMelder v7 dispatch cost audit mismatch");
    }
    if (AuditGain && Prepared.getGate() && TTI.hasBranchDivergence() &&
        !ForceMerging) {
      GPUDivergenceAnalysis PreparedDA(F, DT, PDT, LI, TTI);
      if (PreparedDA.isDivergent(*Gate->getTerminator()) != Divergent)
        report_fatal_error("CFMelder v7 prepared gate divergence mismatch on '" +
                           F.getName() + "'");
    }
    bool Applied = false;
    {
      RegionAnalyzer RA(Gate, DT, PDT);
      RA.computeRegionMatch();
      if (RA.hasAnyProfitableMatch()) {
        RegionMelder RM(RA, GPUDA.get(), AA, &LI, &PassState);
        if (Prepared.getGate())
          RM.setAllowNegativeGain(true);
        if (AuditGain) {
          double MeldGain = 0.0, OuterCredit = 0.0;
          if (!RM.evaluateMergeGain(Expected.RegionMatchIdx, MeldGain,
                                    &OuterCredit))
            report_fatal_error("CFMelder v7 selected pair lost feasibility");
          double RecomputedGain = MeldGain;
          if (Prepared.getGate()) {
            auto C = Prepared.getCost(F.getParent()->getDataLayout());
            RecomputedGain = composeGain(MeldGain, OuterCredit, C);
            if (std::abs(OuterCredit - Expected.OuterCredit) > 1e-9)
              report_fatal_error("CFMelder v7 outer branch credit audit mismatch");
          }
          if (std::abs(RecomputedGain - Expected.Gain) > 1e-9)
            report_fatal_error("CFMelder v7 evaluated and committed gains differ");
        }
        Applied = RM.merge(Expected.RegionMatchIdx);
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
      return false;
    }
    Prepared.releaseAfterCommit();
    return true;
  };

  for (unsigned Iter = 0;; ++Iter) {
    if (Iter >= MaxCascadeIters)
      report_fatal_error("CFMelder v7 exceeded MaxCascadeIters on function '" +
                         F.getName() + "'");
    auto Best = findBest();
    if (!Best)
      break;

    const DispatchPoint &DP = Best->DP;
    const auto &Expected = Best->Evaluation;
    auto Before = GreedyNoCache ? GreedyPairCache::Snapshot()
                                : Cache.capture(F, GPUDA.get());
    SmallVector<uint64_t, 16> Touched;
    if (!GreedyNoCache) {
      auto Scope = candidateRegion(DP, Best->Candidate, PDT);
      Touched = Cache.interiorIDs(F, Scope.first, Scope.second, DT, PDT);
    }
    StaticCost BeforeCost;
    if (AuditGain)
      BeforeCost = staticCost(F);
    if (!commit(*Best)) {
      FailedCommits.insert(Best->CacheKey);
      ++CommitFailures;
      continue;
    }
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
      double Error = Expected.Gain - Actual;
      AuditErrorSum += Error;
      AuditErrorMax = std::max(AuditErrorMax, std::abs(Error));
      AuditSignFlips += Actual <= 0.0;
      AuditOverestimates += Error > 1e-9;
      errs() << "AUDIT_GAIN fn=" << F.getName() << " estimate=" << Expected.Gain
             << " actual=" << Actual << " error=" << Error
             << " delta_insts=" << BeforeCost.Instructions - AfterCost.Instructions
             << " delta_phis=" << BeforeCost.Phis - AfterCost.Phis
             << " delta_dispatch=" << BeforeCost.Dispatch - AfterCost.Dispatch
             << "\n";
    }
    if (!GreedyNoCache)
      Cache.invalidate(F, GPUDA.get(), Before, Touched);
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

  if (ReportStaticCost) {
    if (!F.isDeclaration())
      errs() << "DARM_STATIC_COST fn=" << F.getName()
             << " cost=" << format("%.17g", staticCost(F).total()) << "\n";
    return false;
  }

  // if the target does not has branch divergence, just exit
  if (!TTI.hasBranchDivergence() && !ForceMerging)
    return false;

  bool Changed = false;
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

  Changed |= runDispatchGreedy(F, DT, PDT, LI, TTI, AA, PassState);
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
