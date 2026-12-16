#include "CFMelderUtils.h"
#include "InstructionMatch.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Transforms/Utils/Local.h"
#include "llvm/Transforms/Utils/SimplifyCFGOptions.h"
#include <algorithm>
using namespace llvm;

std::pair<unsigned, unsigned> Utils::computeLatReductionAtBest(BasicBlock *BB1,
                                            BasicBlock *BB2) {
  DenseMap<unsigned, std::pair<unsigned, unsigned>> FreqMap;
  unsigned LatReducedAtBest = 0;
  unsigned TotalLatency = 0;
  for (auto It = BB1->begin(); It != BB1->end(); ++It) {
    if (FreqMap.find(It->getOpcode()) == FreqMap.end())
      FreqMap[It->getOpcode()] = std::make_pair(0, 0);

    FreqMap[It->getOpcode()].first += InstructionMatch::getInstructionCost(&(*It));
    TotalLatency += InstructionMatch::getInstructionCost(&(*It));
  }

  for (auto It = BB2->begin(); It != BB2->end(); ++It) {
    if (FreqMap.find(It->getOpcode()) == FreqMap.end())
      FreqMap[It->getOpcode()] = std::make_pair(0, 0);

    FreqMap[It->getOpcode()].second += InstructionMatch::getInstructionCost(&(*It));
    TotalLatency += InstructionMatch::getInstructionCost(&(*It));
  }

  for (auto It : FreqMap) {
    std::pair<unsigned, unsigned> &Counts = It.second;
    // PHI nodes are not melded
    if(It.first == Instruction::PHI){
      continue;
    }
    
    LatReducedAtBest += std::min(Counts.first, Counts.second);
  }

  return std::pair<unsigned, unsigned>(LatReducedAtBest, TotalLatency);
}

double Utils::computeBBSimilarty(BasicBlock *BB1, BasicBlock *BB2) {
  // double NMergeableAtBest = (double)computeMaxNumMergeableInsts(BB1, BB2);
  // double TotalInsts = (double)(BB1->size() + BB2->size());
  // return NMergeableAtBest / TotalInsts;
  auto LatInfo = computeLatReductionAtBest(BB1,BB2);
  double LatReductionAtBest = (double)LatInfo.first;
  double TotalLat = (double)LatInfo.second;
  // errs() << "latency reduction at best in bb : " << LatReductionAtBest << "\n";
  // errs() << "total latency in bb: " << TotalLat << "\n";
  return LatReductionAtBest/TotalLat;
}

double Utils::computeRegionSimilarity(
    const DenseMap<BasicBlock *, BasicBlock *> &Mapping, BasicBlock* LExit) {
  unsigned LatReductionAtBest = 0, TotalLat = 0;
  for (auto It : Mapping) {
    // exit is not melded, ignore it's profitablity
    if (It.first == LExit)
      continue;
    auto LatInfo = computeLatReductionAtBest(It.first, It.second);
    
    // NMergeableAtBest += computeMaxNumMergeableInsts(It.first, It.second);
    // TotalInsts += (unsigned)(It.first->size() + It.second->size());
    LatReductionAtBest += LatInfo.first;
    TotalLat += LatInfo.second;
    // errs() << "BB left : " << It.first->getName() << ", BB right : " << It.second->getName() << "\n";
    // errs() << "Lat reduction in bb  : " << LatInfo.first << "\n";
    // errs() << "Total lat in bb: " << LatInfo.second << "\n";
  }
  // errs() << "latency reduction at best in region: " << LatReductionAtBest << "\n";
  // errs() << "total latency in region: " << TotalLat << "\n";
  return (double)LatReductionAtBest / (double)TotalLat;
}

void Utils::canonicalizePHIIncomingOrder(Function &F) {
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

bool Utils::simplifyFunction(Function &F, const TargetTransformInfo &TTI) {
  canonicalizePHIIncomingOrder(F);
  bool Changed = false;
  bool LocalChange = false;
  do {
    LocalChange = false;
    for (BasicBlock &BB : F) {
      if (simplifyCFG(&BB, TTI, /*DTU=*/nullptr,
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
