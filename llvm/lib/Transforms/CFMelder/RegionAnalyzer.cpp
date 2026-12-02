#include "RegionAnalyzer.h"
#include "DDGB2BMelder.h"
#include "SmithWaterman.h"
#include "llvm/Analysis/RegionInfo.h"
#include "llvm/CodeGen/DIE.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/MCA/HardwareUnits/RetireControlUnit.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TableGen/Record.h"
#include <algorithm>
#include <limits>
#include <memory>

using namespace llvm;

static cl::opt<double> SimilarityThreshold(
    "cf-merging-similarity-threshold", cl::init(0.2), cl::Hidden,
    cl::desc(
        "Minimum similarity required to merge two basicblocks or two regions"));

static cl::opt<bool> PerformGreedyRegionMatch(
    "use-greedy-region-match", cl::init(false), cl::Hidden,
    cl::desc("Enable greedy region match in control-flow melding"));

static cl::opt<bool> DisableRegionReplication(
    "disable-region-replication", cl::init(false), cl::Hidden,
    cl::desc("Disable replicating regions in control-flow melding"));

static cl::opt<bool>
    RunBranchFusionOnly("run-branch-fusion-only", cl::init(false), cl::Hidden,
                        cl::desc("Run branch fusion only, no region-melding"));

static cl::opt<bool> EnableBranchFlipR2R(
    "darm-enable-branch-flip-r2r", cl::init(true), cl::Hidden,
    cl::desc("Allow branch-inversion-aware isomorphism in RegionComparator "
             "when running in DDG mode"));

bool RegionComparator::compare() {
  Mapping.clear();
  FlippedLeftBranches.clear();
  AllIsos.clear();
  NumFlippableBranches = 0;
  UsedBudgetFallback = false;

  // Helper: check if two terminators are structurally compatible for R2R
  // melding (either matching BranchInsts or SwitchInsts with identical case
  // types and identical case values in order).
  auto terminatorsCompatible = [](Instruction *T1, Instruction *T2) -> bool {
    if (T1->getOpcode() != T2->getOpcode() ||
        T1->getNumSuccessors() != T2->getNumSuccessors())
      return false;
    if (isa<BranchInst>(T1))
      return true;
    auto *S1 = dyn_cast<SwitchInst>(T1);
    auto *S2 = dyn_cast<SwitchInst>(T2);
    if (!S1 || !S2)
      return false;
    if (S1->getCondition()->getType() != S2->getCondition()->getType() ||
        S1->getNumCases() != S2->getNumCases())
      return false;
    auto It1 = S1->case_begin(), End1 = S1->case_end();
    auto It2 = S2->case_begin();
    for (; It1 != End1; ++It1, ++It2) {
      if (It1->getCaseValue() != It2->getCaseValue() ||
          It1->getSuccessorIndex() != It2->getSuccessorIndex())
        return false;
    }
    return true;
  };

  // Preserve exact original ordered DFS in SW mode or when branch-flip disabled
  if (B2BMeldingMode != CFMelderB2BMode::DDG || !EnableBranchFlipR2R) {
    DenseMap<BasicBlock *, int> LabelMapR1;
    DenseMap<BasicBlock *, int> LabelMapR2;
    SmallVector<BasicBlock *, 0> StackR1;
    SmallVector<BasicBlock *, 0> StackR2;

    StackR1.push_back(R1->getEntry());
    StackR2.push_back(R2->getEntry());
    while (!StackR1.empty()) {
      BasicBlock *CurrBlockR1 = StackR1.pop_back_val();
      BasicBlock *CurrBlockR2 = StackR2.pop_back_val();
      if (!terminatorsCompatible(CurrBlockR1->getTerminator(),
                                 CurrBlockR2->getTerminator()))
        return false;
      LabelMapR1.insert(
          std::pair<BasicBlock *, int>(CurrBlockR1, LabelMapR1.size()));
      LabelMapR2.insert(
          std::pair<BasicBlock *, int>(CurrBlockR2, LabelMapR2.size()));
      Mapping.insert(
          std::pair<BasicBlock *, BasicBlock *>(CurrBlockR1, CurrBlockR2));

      for (unsigned I = 0; I < CurrBlockR1->getTerminator()->getNumSuccessors();
           I++) {
        BasicBlock *SuccR1 = CurrBlockR1->getTerminator()->getSuccessor(I);
        BasicBlock *SuccR2 = CurrBlockR2->getTerminator()->getSuccessor(I);
        auto ItR1 = LabelMapR1.find(SuccR1);
        auto ItR2 = LabelMapR2.find(SuccR2);

        int SuccLabelR1 = (ItR1 != LabelMapR1.end()) ? ItR1->second : -1;
        int SuccLabelR2 = (ItR2 != LabelMapR2.end()) ? ItR2->second : -1;
        if (SuccLabelR1 != SuccLabelR2)
          return false;
        if ((SuccR1 == R1->getExit() && SuccR2 != R2->getExit()) ||
            (SuccR1 != R1->getExit() && SuccR2 == R2->getExit()))
          return false;

        if (SuccR1 != R1->getExit() && SuccLabelR1 == -1 &&
            SuccR2 != R1->getExit() && SuccLabelR2 == -1) {
          StackR1.push_back(SuccR1);
          StackR2.push_back(SuccR2);
        }
      }
    }
    AllIsos.push_back({Mapping, {}});
    return true;
  }

  // Count flippable 2-way conditional branches inside R1 (excluding exit) to
  // decide between exhaustive 2^k enumeration (k <= 6) and bounded search.
  for (BasicBlock *BB : R1->blocks()) {
    if (BB == R1->getExit())
      continue;
    if (auto *BI = dyn_cast<BranchInst>(BB->getTerminator()))
      if (BI->isConditional() && BI->getSuccessor(0) != BI->getSuccessor(1))
        ++NumFlippableBranches;
  }
  const bool Exhaustive = (NumFlippableBranches <= 6);
  UsedBudgetFallback = !Exhaustive;

  // DDG mode: seed with a fast O(N) unflipped DFS first so large regions never
  // fail due to backtracking budget exhaustion, then run branch-inversion-aware
  // recursive isomorphism (exhaustive for k <= 6, bounded fallback for k > 6)
  // collecting ALL valid candidate isomorphisms for exact ILP evaluation.
  DenseMap<BasicBlock *, BasicBlock *> BestMap;
  DenseSet<BasicBlock *> BestFlips;
  double BestScore = -1.0;

  auto recordIso = [&](const DenseMap<BasicBlock *, BasicBlock *> &M,
                       const DenseSet<BasicBlock *> &F) {
    for (const auto &Ex : AllIsos) {
      if (Ex.FlippedLeftBranches.size() == F.size() &&
          Ex.Mapping.size() == M.size()) {
        bool Same = true;
        for (BasicBlock *FB : F) {
          if (!Ex.FlippedLeftBranches.count(FB)) {
            Same = false;
            break;
          }
        }
        if (Same) {
          for (const auto &KV : M) {
            auto It = Ex.Mapping.find(KV.first);
            if (It == Ex.Mapping.end() || It->second != KV.second) {
              Same = false;
              break;
            }
          }
        }
        if (Same)
          return;
      }
    }
    AllIsos.push_back({M, F});
  };

  {
    DenseMap<BasicBlock *, int> Lab1, Lab2;
    DenseMap<BasicBlock *, BasicBlock *> UnflippedMap;
    SmallVector<std::pair<BasicBlock *, BasicBlock *>, 16> UStack;
    UStack.push_back({R1->getEntry(), R2->getEntry()});
    bool UnflippedOk = true;
    while (!UStack.empty() && UnflippedOk) {
      auto Pair = UStack.pop_back_val();
      BasicBlock *B1 = Pair.first;
      BasicBlock *B2 = Pair.second;
      auto It1 = Lab1.find(B1);
      auto It2 = Lab2.find(B2);
      if (It1 != Lab1.end() || It2 != Lab2.end()) {
        if (It1 == Lab1.end() || It2 == Lab2.end() ||
            It1->second != It2->second)
          UnflippedOk = false;
        continue;
      }
      Instruction *T1 = B1->getTerminator();
      Instruction *T2 = B2->getTerminator();
      if (!terminatorsCompatible(T1, T2)) {
        UnflippedOk = false;
        break;
      }
      int Id = static_cast<int>(Lab1.size());
      Lab1[B1] = Id;
      Lab2[B2] = Id;
      UnflippedMap[B1] = B2;
      for (unsigned I = 0; I < T1->getNumSuccessors(); ++I) {
        BasicBlock *S1 = T1->getSuccessor(I);
        BasicBlock *S2 = T2->getSuccessor(I);
        bool IsExit1 = (S1 == R1->getExit());
        bool IsExit2 = (S2 == R2->getExit());
        if (IsExit1 != IsExit2) {
          UnflippedOk = false;
          break;
        }
        if (IsExit1)
          continue;
        auto SIt1 = Lab1.find(S1);
        auto SIt2 = Lab2.find(S2);
        int L1 = (SIt1 != Lab1.end()) ? SIt1->second : -1;
        int L2 = (SIt2 != Lab2.end()) ? SIt2->second : -1;
        if (L1 != L2) {
          UnflippedOk = false;
          break;
        }
        if (L1 == -1)
          UStack.push_back({S1, S2});
      }
    }
    if (UnflippedOk && !UnflippedMap.empty()) {
      BestScore = Utils::computeRegionSimilarity(UnflippedMap, R1->getExit());
      recordIso(UnflippedMap, DenseSet<BasicBlock *>());
      BestMap = std::move(UnflippedMap);
    }
  }

  unsigned Budget = Exhaustive ? std::numeric_limits<unsigned>::max() : 64;

  using StackTy = SmallVector<std::pair<BasicBlock *, BasicBlock *>, 16>;

  std::function<void(StackTy, DenseMap<BasicBlock *, int>,
                     DenseMap<BasicBlock *, int>,
                     DenseMap<BasicBlock *, BasicBlock *>,
                     DenseSet<BasicBlock *>)>
      matchDFS = [&](StackTy Stack, DenseMap<BasicBlock *, int> Lab1,
                     DenseMap<BasicBlock *, int> Lab2,
                     DenseMap<BasicBlock *, BasicBlock *> CurMap,
                     DenseSet<BasicBlock *> CurFlips) {
        if (Budget == 0)
          return;
        while (!Stack.empty()) {
          auto Pair = Stack.pop_back_val();
          BasicBlock *B1 = Pair.first;
          BasicBlock *B2 = Pair.second;

          auto It1 = Lab1.find(B1);
          auto It2 = Lab2.find(B2);
          if (It1 != Lab1.end() || It2 != Lab2.end()) {
            if (It1 == Lab1.end() || It2 == Lab2.end() ||
                It1->second != It2->second)
              return;
            continue;
          }

          Instruction *T1 = B1->getTerminator();
          Instruction *T2 = B2->getTerminator();
          if (!terminatorsCompatible(T1, T2))
            return;
          unsigned NumSuccs = T1->getNumSuccessors();

          int Id = static_cast<int>(Lab1.size());
          Lab1[B1] = Id;
          Lab2[B2] = Id;
          CurMap[B1] = B2;

          bool CanFlip =
              (NumSuccs == 2 && isa<BranchInst>(T1) && isa<BranchInst>(T2) &&
               (T1->getSuccessor(0) != T1->getSuccessor(1) ||
                T2->getSuccessor(0) != T2->getSuccessor(1)));

          auto tryOrientation = [&](bool Flip, StackTy &OutStack) -> bool {
            OutStack = Stack;
            for (unsigned I = 0; I < NumSuccs; ++I) {
              unsigned J = (Flip && NumSuccs == 2) ? (1 - I) : I;
              BasicBlock *S1 = T1->getSuccessor(I);
              BasicBlock *S2 = T2->getSuccessor(J);

              bool IsExit1 = (S1 == R1->getExit());
              bool IsExit2 = (S2 == R2->getExit());
              if (IsExit1 != IsExit2)
                return false;
              if (IsExit1)
                continue;

              auto SIt1 = Lab1.find(S1);
              auto SIt2 = Lab2.find(S2);
              int L1 = (SIt1 != Lab1.end()) ? SIt1->second : -1;
              int L2 = (SIt2 != Lab2.end()) ? SIt2->second : -1;
              if (L1 != L2)
                return false;
              if (L1 == -1)
                OutStack.push_back({S1, S2});
            }
            return true;
          };

          if (!CanFlip) {
            StackTy NextStack;
            if (!tryOrientation(false, NextStack))
              return;
            Stack = std::move(NextStack);
            continue;
          }

          // Two-way conditional branch: check both normal and flipped orders,
          // trying the higher-local-similarity orientation first.
          StackTy NormStack, FlipStack;
          bool NormOk = tryOrientation(false, NormStack);
          bool FlipOk = tryOrientation(true, FlipStack);
          if (!NormOk && !FlipOk)
            return;
          if (NormOk && !FlipOk) {
            Stack = std::move(NormStack);
            continue;
          }
          if (!NormOk && FlipOk) {
            CurFlips.insert(B1);
            Stack = std::move(FlipStack);
            continue;
          }

          // Both orientations are locally valid: order by immediate BB
          // similarity so the best match is explored within budget.
          BasicBlock *S1_0 = T1->getSuccessor(0), *S1_1 = T1->getSuccessor(1);
          BasicBlock *S2_0 = T2->getSuccessor(0), *S2_1 = T2->getSuccessor(1);
          double NormSim =
              (S1_0 != R1->getExit() ? Utils::computeBBSimilarty(S1_0, S2_0) : 0.0) +
              (S1_1 != R1->getExit() ? Utils::computeBBSimilarty(S1_1, S2_1) : 0.0);
          double FlipSim =
              (S1_0 != R1->getExit() ? Utils::computeBBSimilarty(S1_0, S2_1) : 0.0) +
              (S1_1 != R1->getExit() ? Utils::computeBBSimilarty(S1_1, S2_0) : 0.0);

          if (FlipSim > NormSim + 1e-6) {
            if (Budget > 0) {
              --Budget;
              DenseSet<BasicBlock *> FlipsCopy = CurFlips;
              FlipsCopy.insert(B1);
              matchDFS(std::move(FlipStack), Lab1, Lab2, CurMap,
                       std::move(FlipsCopy));
            }
            if (Budget > 0) {
              --Budget;
              matchDFS(std::move(NormStack), std::move(Lab1), std::move(Lab2),
                       std::move(CurMap), std::move(CurFlips));
            }
          } else {
            if (Budget > 0) {
              --Budget;
              matchDFS(std::move(NormStack), Lab1, Lab2, CurMap, CurFlips);
            }
            if (Budget > 0) {
              --Budget;
              DenseSet<BasicBlock *> FlipsCopy = std::move(CurFlips);
              FlipsCopy.insert(B1);
              matchDFS(std::move(FlipStack), std::move(Lab1), std::move(Lab2),
                       std::move(CurMap), std::move(FlipsCopy));
            }
          }
          return;
        }

        // Complete isomorphism found: record for exact ILP scoring and update
        // similarity-based default mapping.
        recordIso(CurMap, CurFlips);
        double Sim = Utils::computeRegionSimilarity(CurMap, R1->getExit()) -
                     0.001 * static_cast<double>(CurFlips.size());
        if (Sim > BestScore) {
          BestScore = Sim;
          BestMap = std::move(CurMap);
          BestFlips = std::move(CurFlips);
        }
      };

  StackTy InitStack;
  InitStack.push_back({R1->getEntry(), R2->getEntry()});
  matchDFS(std::move(InitStack), DenseMap<BasicBlock *, int>(),
           DenseMap<BasicBlock *, int>(), DenseMap<BasicBlock *, BasicBlock *>(),
           DenseSet<BasicBlock *>());

  if (BestMap.empty())
    return false;
  Mapping = std::move(BestMap);
  FlippedLeftBranches = std::move(BestFlips);
  return true;
}

void RegionComparator::getMapping(
    DenseMap<BasicBlock *, BasicBlock *> &Result) {
  Result.clear();
  Result.insert(Mapping.begin(), Mapping.end());
}

MergeableRegionPair::MergeableRegionPair(Region &R1, Region &R2,
                                         RegionComparator &Comparator) {
  LEntry = R1.getEntry();
  LExit = R1.getExit();
  REntry = R2.getEntry();
  RExit = R2.getExit();
  Comparator.getMapping(this->Mapping);
  Comparator.getFlippedBranches(this->FlippedLeftBranches);
  const auto &Isos = Comparator.getAllIsomorphisms();
  CandidateIsos.assign(Isos.begin(), Isos.end());
  NumFlippableBranches = Comparator.getNumFlippableBranches();
  UsedBudgetFallback = Comparator.usedBudgetFallback();
  // CalculateSimilarityScore();
  SimilarityScore = Utils::computeRegionSimilarity(Mapping, LExit);
  // errs() << "Similarity score : " << similarityScore << "\n";
}

BasicBlock *MergeableRegionPair::getMatchingRightBb(BasicBlock *BB) {
  auto It = Mapping.find(BB);
  assert(It != Mapping.end() && "Matching Right BB is not found for BB");
  return It->second;
}

bool MergeableRegionPair::dominates(std::shared_ptr<MergeableRegionPair> &Other,
                                    DominatorTree &DT) {
  if (!DT.dominates(getLeftEntry(), Other->getLeftEntry()))
    return false;

  if (!DT.dominates(getRightEntry(), Other->getRightEntry()))
    return false;

  return true;
}

RegionAnalyzer::RegionAnalyzer(BasicBlock *BB, DominatorTree &DT,
                               PostDominatorTree &PDT)
    : DivergentBB(BB), DT(DT), PDT(PDT) {

  BranchInst *Bi = dyn_cast<BranchInst>(DivergentBB->getTerminator());
  assert(Bi && Bi->isConditional() &&
         "Top BB needs to have a conditional branch");
  DivergentCondition = Bi->getCondition();
  // calculate regions for the function
  DominanceFrontier DF;
  DF.analyze(DT);
  RI = make_shared<RegionInfo>();
  RI->recalculate(*BB->getParent(), &DT, &PDT, &DF);
}

void RegionAnalyzer::computeSARegionMatch() {
  RegionMeldingProfitabilityModel ScoringFunc;
  auto SMSA =
      SmithWaterman<Region *, SmallVectorImpl<Region *>, nullptr>(ScoringFunc);

  auto Result = SMSA.compute(LeftRegions, RightRegions);
  int AlignedReginPairs = 0;
  for (auto Entry : Result) {
    Region *L = Entry.getLeft();
    Region *R = Entry.getRight();
    if (Entry.match()) {
      RegionComparator RC(L, R);
      bool Check = RC.compare();
      assert(Check && "Aligned regions are not similar!");
      std::shared_ptr<MergeableRegionPair> RegionPair =
          std::make_shared<MergeableRegionPair>(*L, *R, RC);

      BestRegionMatch.push_back(RegionPair);
      AlignedReginPairs++;
    }
  }

  INFO << "Number of aligned region pairs : " << AlignedReginPairs << "\n";
}

void RegionAnalyzer::computeGreedyRegionMatch() {
  SmallVector<std::shared_ptr<MergeableRegionPair>, 0> MergeableRegionPairs;
  // case 3 : do a N*N region simlarty check
  DEBUG << "Performing a N*N region similarity check\n";
  for (Region *LRegion : LeftRegions) {
    for (Region *RRegion : RightRegions) {
      RegionComparator RC(LRegion, RRegion);
      if (RC.compare()) {
        std::shared_ptr<MergeableRegionPair> RegionPair =
            std::make_shared<MergeableRegionPair>(*LRegion, *RRegion, RC);

        // DEBUG << "Regions are similar\n";
        // DEBUG << *regionPair << "\n";
        // DEBUG << "Similarity score is " << regionPair->GetSimilarityScore()
        //       << "\n";

        MergeableRegionPairs.push_back(RegionPair);
      } else {
        // DEBUG << "Regions are not similar\n";
      }
    }
  }

  // Sort the mergeable region pairs based on their simlarity
  auto Comparator = [&](std::shared_ptr<MergeableRegionPair> &RP1,
                        std::shared_ptr<MergeableRegionPair> &RP2) {
    if (*RP1 == *RP2) {
      return RP1->dominates(RP2, DT);
    }
    return *RP1 > *RP2;
  };
  std::sort(MergeableRegionPairs.begin(), MergeableRegionPairs.end(),
            Comparator);

  // add the most profitable match first
  if (MergeableRegionPairs.size() > 0) {
    BestRegionMatch.push_back(MergeableRegionPairs[0]);
  }

  // then add next best mergeable pair given that prev best dominates
  // next best in L and R paths
  for (unsigned I = 1; I < MergeableRegionPairs.size(); I++) {
    auto &MRPair = MergeableRegionPairs[I];

    auto &CurrBest = BestRegionMatch[BestRegionMatch.size() - 1];

    if (CurrBest->dominates(MRPair, DT))
      BestRegionMatch.push_back(MRPair);
  }
}

void RegionAnalyzer::computeRegionMatch() {

  BasicBlock *LeftEntry = DivergentBB->getTerminator()->getSuccessor(0);
  BasicBlock *RightEntry = DivergentBB->getTerminator()->getSuccessor(1);

  // running branch fusion only
  if (RunBranchFusionOnly) {
    BasicBlock *LeftUniqueSucc = LeftEntry->getUniqueSuccessor();
    BasicBlock *RightUniqueSucc = RightEntry->getUniqueSuccessor();
    if (LeftUniqueSucc && RightUniqueSucc &&
        LeftUniqueSucc == RightUniqueSucc) {
      BestBbMatchSimilarityScore =
          Utils::computeBBSimilarty(LeftEntry, RightEntry);
      DEBUG << "Branch fusion can be applied to basic blocks ";
      LeftEntry->printAsOperand(errs(), false);
      errs() << ", ";
      RightEntry->printAsOperand(errs(), false);
      errs() << ", similarity score" << BestBbMatchSimilarityScore << "\n";
      BestBbMatch.first = LeftEntry;
      BestBbMatch.second = RightEntry;
      HasBbMatch = true;
    }
    return;
  }

  // find the regions on left and right paths
  findMergeableRegions(*DivergentBB);

  // Case 1 : No regions found. L and R paths have single BB
  if (LeftRegions.empty() && RightRegions.empty()) {
    BestBbMatchSimilarityScore =
        Utils::computeBBSimilarty(LeftEntry, RightEntry);
    DEBUG << "Basic blocks ";
    LeftEntry->printAsOperand(errs(), false);
    errs() << ", ";
    RightEntry->printAsOperand(errs(), false);
    errs() << " can be melded, similarity score " << BestBbMatchSimilarityScore
           << "\n";

    BestBbMatch.first = LeftEntry;
    BestBbMatch.second = RightEntry;
    HasBbMatch = true;
    return;
  }

  // Case 2 : L or R path has single BB
  if (LeftRegions.empty() || RightRegions.empty()) {

    if (LeftRegions.empty()) {
      BestBbMatch.first = LeftEntry;
    }
    if (RightRegions.empty()) {
      BestBbMatch.second = RightEntry;
    }

    SmallVector<BasicBlock *, 8> MergeableBlocks;
    BasicBlock *IPDom = PDT.getNode(DivergentBB)->getIDom()->getBlock();

    assert(IPDom && "No IPDOM for divergent branch! This case is not handled");

    if (!BestBbMatch.first) {
      assert(LeftRegions.size() > 0 && BestBbMatch.second);
      findMergeableBBsInPath(LeftEntry, IPDom, MergeableBlocks);
      if (MergeableBlocks.size()) {
        B2RCandidates.assign(MergeableBlocks.begin(), MergeableBlocks.end());
        B2RExpandingLeft = false;
        BestBbMatch.first =
            findMostSimilarBb(BestBbMatch.second, LeftEntry, MergeableBlocks);
      }
    }

    if (!BestBbMatch.second) {
      assert(RightRegions.size() > 0 && BestBbMatch.first);
      MergeableBlocks.clear();
      findMergeableBBsInPath(RightEntry, IPDom, MergeableBlocks);
      if (MergeableBlocks.size()) {
        B2RCandidates.assign(MergeableBlocks.begin(), MergeableBlocks.end());
        B2RExpandingLeft = true;
        BestBbMatch.second =
            findMostSimilarBb(BestBbMatch.first, RightEntry, MergeableBlocks);
      }
    }

    // if profitable match is found
    if (BestBbMatch.first && BestBbMatch.second) {
      BestBbMatchSimilarityScore =
          Utils::computeBBSimilarty(BestBbMatch.first, BestBbMatch.second);
      DEBUG << "BB to region merge detected for basic blocks ";
      BestBbMatch.first->printAsOperand(errs(), false);
      errs() << " ,";
      BestBbMatch.second->printAsOperand(errs(), false);
      errs();
      errs() << ", similarity score " << BestBbMatchSimilarityScore << "\n";
      HasBbMatch = true;
    }

    return;
  }
  if (PerformGreedyRegionMatch)
    computeGreedyRegionMatch();
  else
    computeSARegionMatch();

  DEBUG << "Region pairs in profitabilty order  \n";
  for (unsigned I = 0; I < BestRegionMatch.size(); ++I) {
    auto BestPair = BestRegionMatch[I];
    DEBUG << *BestPair
          << ", similarity score = " << BestPair->getSimilarityScore() << "\n";
  }
}

// bool RegionAnalyzer::regionAlignmentHasSharedBB(Region *R) {

//   // only can happen if you have more than 1 pairs in the alignment
//   if (BestRegionMatch.size() < 2)
//     return false;

//   BasicBlock *Exit = R->getExit();
//   // iterate over the alignment and check if some region shared exit as its
//   // entry
//   for (unsigned I = 0; I < BestRegionMatch.size() - 1; ++I) {
//     auto Pair = BestRegionMatch[I];
//     auto NextPair = BestRegionMatch[I + 1];
//     if ((Pair->getLeftExit() == Exit && NextPair->getLeftEntry() == Exit) ||
//         (Pair->getRightExit() == Exit && NextPair->getRightEntry() == Exit))
//         {
//       return true;
//     }
//   }
//   return false;
// }

BasicBlock *
RegionAnalyzer::findMostSimilarBb(BasicBlock *BB, BasicBlock *PathEntry,
                                  SmallVectorImpl<BasicBlock *> &Candidates) {
  assert(Candidates.size() > 0 && "empty basicblock candidate list!");
  auto scoreCand = [&](BasicBlock *Cand) -> double {
    double S = Utils::computeBBSimilarty(BB, Cand);
    // In DDG mode, prefer post-dominating B2R targets (zero region replication)
    // when similarity already meets threshold and terminator arity matches
    // (avoiding matching an unconditional BB with a branching region header).
    if (B2BMeldingMode == CFMelderB2BMode::DDG && PathEntry &&
        S >= SimilarityThreshold && PDT.dominates(Cand, PathEntry) &&
        Cand->getTerminator()->getNumSuccessors() ==
            BB->getTerminator()->getNumSuccessors())
      S += 0.05;
    return S;
  };
  BasicBlock *MostSimilar = Candidates[0];
  double BestScore = scoreCand(MostSimilar);
  for (BasicBlock *Candidate : Candidates) {
    double Score = scoreCand(Candidate);
    if (Score > BestScore) {
      MostSimilar = Candidate;
      BestScore = Score;
    }
  }

  return MostSimilar;
}

// check if region list is in dominance order
bool verifyRegionList(SmallVectorImpl<Region *> &Regions, DominatorTree &DT) {
  for (auto It = Regions.begin(); It != Regions.end(); It++) {
    // check if the list is in dominance order
    if ((It + 1) != Regions.end()) {
      Region *Curr = *It;
      Region *Next = *(It + 1);
      if (!DT.dominates(Curr->getEntry(), Next->getEntry()))
        return false;
    }
  }
  return true;
}

void printRegionList(SmallVectorImpl<Region *> &Regions, DominatorTree &DT) {
  for (auto It = Regions.begin(); It != Regions.end(); It++) {

    errs() << "[ ";
    (*It)->getEntry()->printAsOperand(errs(), false);
    errs() << " : ";
    (*It)->getExit()->printAsOperand(errs(), false);
    errs() << " ]";
  }
}

void RegionAnalyzer::findMergeableBBsInPath(
    BasicBlock *From, BasicBlock *To,
    SmallVectorImpl<BasicBlock *> &MeregeableBBs) {
  // errs() << "From : " << From->getName() << "\n";
  // errs() << "To : " << To->getName() << "\n";

  SmallVector<BasicBlock *, 16> WorkList;
  SmallVector<BasicBlock *, 16> Visited;
  WorkList.push_back(From);

  while (!WorkList.empty()) {
    BasicBlock *Cand = WorkList.pop_back_val();
    Visited.push_back(Cand);
    // if region replication is not allowed, basic blocks that post dominates
    // From can be a meld candidate
    if (DisableRegionReplication) {
      if (PDT.dominates(Cand, From))
        MeregeableBBs.push_back(Cand);
    } else {
      MeregeableBBs.push_back(Cand);
    }

    for (auto It = succ_begin(Cand); It != succ_end(Cand); ++It) {
      BasicBlock *Succ = *It;
      // add all univisted successors of current BB that are not equal to 'To'
      if (Succ != To &&
          std::find(Visited.begin(), Visited.end(), Succ) == Visited.end())
        WorkList.push_back(Succ);
    }
  }
  // errs() << "hello\n";

  // for (BasicBlock *BB : meregeableBBs)
  //   errs() << "cand : " << BB->getName() << "\n";
}

void RegionAnalyzer::findMergeableRegions(BasicBlock &BB) {
  Region *R = RI->getRegionFor(&BB);

  assert(BB.getTerminator()->getNumSuccessors() == 2 &&
         "CFMelder : Entry block must have 2 successors!");

  BasicBlock *LeftEntry = BB.getTerminator()->getSuccessor(0);
  BasicBlock *RightEntry = BB.getTerminator()->getSuccessor(1);

  SmallVector<Region *, 0> VisitedRegions;

  // get all direct children of R and split them L and R paths
  // regions are added to L  and R lists based on dominance order
  for (auto It = R->begin(); It != R->end(); It++) {
    Region &SubR = **It;

    // if sub region is not direct child of R skip
    if (SubR.getParent() != R)
      continue;

    BasicBlock *EntryBb = SubR.getEntry();

    // Insert region into dominance-ordered list only if comparable with all
    // existing entries (unstructured/multi-exit CFGs can have sibling direct
    // child regions under the same branch arm that do not dominate each other).
    auto tryInsertDominanceOrdered = [&](SmallVectorImpl<Region *> &List,
                                         Region *Cand) {
      BasicBlock *CandEntry = Cand->getEntry();
      auto InsertPos = List.end();
      for (auto It = List.begin(); It != List.end(); ++It) {
        BasicBlock *ExistingEntry = (*It)->getEntry();
        if (DT.dominates(CandEntry, ExistingEntry)) {
          if (InsertPos == List.end())
            InsertPos = It;
        } else if (!DT.dominates(ExistingEntry, CandEntry)) {
          // Incomparable sibling sub-regions: cannot form a linear dominance
          // chain; skip Cand so RegionAnalyzer falls back safely instead of
          // triggering an assertion failure.
          return;
        }
      }
      List.insert(InsertPos, Cand);
    };

    // check if this region belongs to left or right paths
    if (DT.dominates(LeftEntry, EntryBb))
      tryInsertDominanceOrdered(LeftRegions, &SubR);

    if (DT.dominates(RightEntry, EntryBb))
      tryInsertDominanceOrdered(RightRegions, &SubR);
  }

  // verify dominance order
  assert(verifyRegionList(LeftRegions, DT) &&
         "Left regions are not in dominance order!");
  assert(verifyRegionList(RightRegions, DT) &&
         "Right regions are not in dominance order!");

#ifdef CFMELDER_DEBUG
  DEBUG << "Left regions : ";
  printRegionList(LeftRegions, DT);
  errs() << "\n";
  DEBUG << "Right regions : ";
  printRegionList(RightRegions, DT);
  errs() << "\n";
#endif
}

unsigned RegionAnalyzer::regionMatchSize() const {
  if (HasBbMatch)
    return 1;
  return BestRegionMatch.size();
}

std::pair<BasicBlock *, BasicBlock *>
RegionAnalyzer::getRegionMatchEntryBlocks(unsigned I) {

  if (HasBbMatch)
    return BestBbMatch;
  std::shared_ptr<MergeableRegionPair> RP = BestRegionMatch[I];

  return std::pair<BasicBlock *, BasicBlock *>(RP->getLeftEntry(),
                                               RP->getRightEntry());
}

std::pair<BasicBlock *, BasicBlock *>
RegionAnalyzer::getRegionMatchExitBlocks(unsigned I) {
  // for single BB match exit block is null
  if (HasBbMatch)
    return std::pair<BasicBlock *, BasicBlock *>(nullptr, nullptr);
  std::shared_ptr<MergeableRegionPair> RP = BestRegionMatch[I];

  return std::pair<BasicBlock *, BasicBlock *>(RP->getLeftExit(),
                                               RP->getRightExit());
}

DenseMap<BasicBlock *, BasicBlock *>
RegionAnalyzer::getRegionMatch(unsigned I) {
  DenseMap<BasicBlock *, BasicBlock *> BbMap;

  if (HasBbMatch) {
    assert(I == 0 && "only one basicblock match is expected");
    BbMap.insert(BestBbMatch);
    return BbMap;
  }

  assert(I < BestRegionMatch.size() &&
         "requested list index is greater than its size!");

  std::shared_ptr<MergeableRegionPair> RP = BestRegionMatch[I];

  SmallVector<BasicBlock *, 0> WorkList;
  SmallVector<BasicBlock *, 0> VisitedBBs;
  WorkList.push_back(RP->getLeftEntry());

  while (!WorkList.empty()) {
    BasicBlock *CurrLeftBb = WorkList.pop_back_val();
    BasicBlock *MatchingRightBb = RP->getMatchingRightBb(CurrLeftBb);

    // add to map
    BbMap.insert(
        std::pair<BasicBlock *, BasicBlock *>(CurrLeftBb, MatchingRightBb));

    // this block is visited
    VisitedBBs.push_back(CurrLeftBb);
    // add all in-region successors to worklist
    for (unsigned I = 0; I < CurrLeftBb->getTerminator()->getNumSuccessors();
         I++) {
      BasicBlock *Succ = CurrLeftBb->getTerminator()->getSuccessor(I);
      if (Succ != RP->getLeftExit() &&
          std::find(VisitedBBs.begin(), VisitedBBs.end(), Succ) ==
              VisitedBBs.end())
        WorkList.push_back(Succ);
    }
  }

  // add matching exit blocks
  BbMap.insert(std::pair<BasicBlock *, BasicBlock *>(RP->getLeftExit(),
                                                     RP->getRightExit()));

  return BbMap;
}

DenseSet<BasicBlock *>
RegionAnalyzer::getFlippedBranches(unsigned Index) const {
  if (HasBbMatch || Index >= BestRegionMatch.size())
    return {};
  return BestRegionMatch[Index]->getFlippedBranches();
}

const SmallVectorImpl<RegionIsomorphism> &
RegionAnalyzer::getCandidateIsomorphisms(unsigned Index) const {
  static const SmallVector<RegionIsomorphism, 1> Empty;
  if (HasBbMatch || Index >= BestRegionMatch.size())
    return Empty;
  return BestRegionMatch[Index]->getCandidateIsomorphisms();
}

unsigned RegionAnalyzer::getR2RNumFlippableBranches(unsigned Index) const {
  if (HasBbMatch || Index >= BestRegionMatch.size())
    return 0;
  return BestRegionMatch[Index]->getNumFlippableBranches();
}

bool RegionAnalyzer::r2rUsedBudgetFallback(unsigned Index) const {
  if (HasBbMatch || Index >= BestRegionMatch.size())
    return false;
  return BestRegionMatch[Index]->usedBudgetFallback();
}

void RegionAnalyzer::selectRegionIsomorphism(unsigned Index, unsigned IsoIdx) {
  if (!HasBbMatch && Index < BestRegionMatch.size())
    BestRegionMatch[Index]->selectIsomorphism(IsoIdx);
}

// if the region's exit has predecessors from outside the region
// region needs a simplification
bool RegionAnalyzer::requireRegionSimplification(Region *R) {
  BasicBlock *Exit = R->getExit();
  for (auto PredIt = pred_begin(Exit); PredIt != pred_end(Exit); ++PredIt) {
    BasicBlock *Pred = *PredIt;
    if (!R->contains(Pred))
      return true;
  }
  return false;
}

// this function checks if the melding requires a region replication
// this occurs when we have to do a BB-Region meld.
// The matching basic block is inside the region but it does not post-dominate
// the entry.
bool RegionAnalyzer::requireRegionReplication() {
  if (!HasBbMatch)
    return false;
  BasicBlock *L = BestBbMatch.first;
  BasicBlock *R = BestBbMatch.second;
  BasicBlock *LeftEntry = DivergentBB->getTerminator()->getSuccessor(0);
  BasicBlock *RightEntry = DivergentBB->getTerminator()->getSuccessor(1);

  return !getPDT()->dominates(L, LeftEntry) ||
         !getPDT()->dominates(R, RightEntry);
}

bool RegionAnalyzer::hasAnyProfitableMatch() {
  if (HasBbMatch) {
    // FIXME : if this requires region replication we need to be careful about
    // store instructions. avoid doing RR is stroe instructions are present in
    // other blocks for now
    // if (requireRegionReplication()) {
    //   Region *ReplicateR = nullptr;
    //   BasicBlock* BBInsideRegion = nullptr;
    //   BasicBlock *L = BestBbMatch.first;
    //   BasicBlock *R = BestBbMatch.second;
    //   BasicBlock *LeftEntry = DivergentBB->getTerminator()->getSuccessor(0);
    //   BasicBlock *RightEntry = DivergentBB->getTerminator()->getSuccessor(1);

    //   if (getPDT()->dominates(L, LeftEntry)) {
    //     ReplicateR = getRI()->getRegionFor(R);
    //     BBInsideRegion = R;
    //   }
    //   else {
    //     ReplicateR = getRI()->getRegionFor(L);
    //     BBInsideRegion = L;

    //   }

    //   // check if replicated region contains store instructions outside the melded blocks
    //   // if it does don't meld for now
    //   for(auto *BB : ReplicateR->blocks()){
    //     if (BB == BBInsideRegion) continue;
    //     for (auto &I : *BB) {
    //       if(isa<StoreInst>(&I)) {
    //         DEBUG << "Replicated region contains store instructions outside melded block, no melding performed!\n";
    //         return false;
    //       }
    //     }
    //   }

    // }

    // In DDG mode, profitability is decided solely by DARMCostModel::evaluate()
    // > 0 (U1c ablation showed similarity >= 0.2 blocked a genuine -582 ISA
    // profitable merge on hydro_cal). SW mode retains SimilarityThreshold.
    if (B2BMeldingMode == CFMelderB2BMode::DDG) {
      if (!B2RCandidates.empty()) {
        BasicBlock *FixedBB =
            B2RExpandingLeft ? BestBbMatch.first : BestBbMatch.second;
        if (!FixedBB || FixedBB->size() <= 1)
          return false;
        for (BasicBlock *C : B2RCandidates)
          if (C->size() > 1)
            return true;
        return false;
      }
      return BestBbMatch.first && BestBbMatch.second &&
             BestBbMatch.first->size() > 1 && BestBbMatch.second->size() > 1;
    }
    return BestBbMatchSimilarityScore >= SimilarityThreshold &&
           (BestBbMatch.first->size() > 1 && BestBbMatch.second->size() > 1);
  }

  if (BestRegionMatch.size() > 0) {
    if (B2BMeldingMode == CFMelderB2BMode::DDG)
      return true;
    return BestRegionMatch[0]->getSimilarityScore() >= SimilarityThreshold;
  }

  return false;
}

bool RegionAnalyzer::isRegionMatchProfitable(unsigned Index) {
  assert(Index < regionMatchSize() && "Region match index out of bounds!");
  if (HasBbMatch) {
    return hasAnyProfitableMatch();
  }
  if (B2BMeldingMode == CFMelderB2BMode::DDG)
    return true;
  return BestRegionMatch[Index]->getSimilarityScore() >= SimilarityThreshold;
}

void RegionAnalyzer::recomputeControlFlowAnalyses() {
  DT.recalculate(*getParentFunction());
  PDT.recalculate(*getParentFunction());

  DominanceFrontier DF;
  DF.analyze(DT);

  RI = std::make_shared<RegionInfo>();
  RI->recalculate(*getParentFunction(), &DT, &PDT, &DF);
}

void RegionAnalyzer::printAnalysis(llvm::raw_ostream &Os) {
  if (HasBbMatch) {
    Os << "Similarity Score : " << BestBbMatchSimilarityScore << "\n";
    Os << "Merge at BB level : \n"
       << "   merging BB ";
    BestBbMatch.first->printAsOperand(Os, false);
    Os << " with  ";
    BestBbMatch.second->printAsOperand(errs(), false);
    Os << "   requires " << (requireRegionReplication() ? "" : " no ")
       << "region replication\n";

  } else if (BestRegionMatch.size() > 0) {
    Os << "Merge at REGION level : \n";
    for (unsigned I = 0; I < BestRegionMatch.size(); I++) {
      Os << "Index : " << I << "\n";
      Os << "Similarity Score : " << BestRegionMatch[I]->getSimilarityScore()
         << "\n"
         << "   merging region entry ";
      BestRegionMatch[I]->getLeftEntry()->printAsOperand(errs(), false);
      Os << " with "
         << " region entry ";
      BestRegionMatch[I]->getRightEntry()->printAsOperand(errs(), false);
      Os << "\n"
         << "   merging region exit ";
      BestRegionMatch[I]->getLeftExit()->printAsOperand(errs(), false);
      Os << " with "
         << " region exit ";
      BestRegionMatch[I]->getRightExit()->printAsOperand(errs(), false);
      Os << "\n";
    }
  }
}