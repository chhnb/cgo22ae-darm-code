#ifndef LLVM_LIB_TRANSFORMS_REGION_ANALYZER_H
#define LLVM_LIB_TRANSFORMS_REGION_ANALYZER_H

#include "CFMelderUtils.h"
#include "SeqAlignmentUtils.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/Analysis/DominanceFrontier.h"
#include "llvm/Analysis/RegionInfo.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"


namespace llvm {

struct RegionIsomorphism {
  DenseMap<BasicBlock *, BasicBlock *> Mapping;
  DenseSet<BasicBlock *> FlippedLeftBranches;
};

class RegionComparator {
private:
  const Region *R1;
  const Region *R2;
  DenseMap<BasicBlock *, BasicBlock *> Mapping;
  DenseSet<BasicBlock *> FlippedLeftBranches;
  SmallVector<RegionIsomorphism, 8> AllIsos;
  unsigned NumFlippableBranches = 0;
  bool UsedBudgetFallback = false;

public:
  RegionComparator(const Region *R1, const Region *R2) : R1(R1), R2(R2) {}
  // compare two regions, return true if they have equal (or branch-flipped
  // isomorphic in DDG mode) control flow
  bool compare();
  // get the region mapping if exists
  void getMapping(DenseMap<BasicBlock *, BasicBlock *> &Result);
  void getFlippedBranches(DenseSet<BasicBlock *> &Result) const {
    Result = FlippedLeftBranches;
  }
  const SmallVectorImpl<RegionIsomorphism> &getAllIsomorphisms() const {
    return AllIsos;
  }
  unsigned getNumFlippableBranches() const { return NumFlippableBranches; }
  bool usedBudgetFallback() const { return UsedBudgetFallback; }
};

class MergeableRegionPair {
private:
  // Region *R1, *R2; // R1 == left, R2 == right
  BasicBlock* LEntry = nullptr, *LExit = nullptr;
  BasicBlock* REntry = nullptr, *RExit = nullptr;
  double SimilarityScore{0.0};
  DenseMap<BasicBlock *, BasicBlock *> Mapping;
  DenseSet<BasicBlock *> FlippedLeftBranches;
  SmallVector<RegionIsomorphism, 8> CandidateIsos;
  unsigned NumFlippableBranches = 0;
  bool UsedBudgetFallback = false;

  // void CalculateSimilarityScore();

public:
  MergeableRegionPair(Region &R1, Region &R2, RegionComparator &Comparator);

  double getSimilarityScore() const { return SimilarityScore; }
  const DenseSet<BasicBlock *> &getFlippedBranches() const {
    return FlippedLeftBranches;
  }
  const SmallVectorImpl<RegionIsomorphism> &getCandidateIsomorphisms() const {
    return CandidateIsos;
  }
  unsigned getNumFlippableBranches() const { return NumFlippableBranches; }
  bool usedBudgetFallback() const { return UsedBudgetFallback; }
  void selectIsomorphism(unsigned IsoIdx) {
    if (IsoIdx < CandidateIsos.size()) {
      Mapping = CandidateIsos[IsoIdx].Mapping;
      FlippedLeftBranches = CandidateIsos[IsoIdx].FlippedLeftBranches;
    }
  }

  bool operator<(const MergeableRegionPair &RegionPair) {
    return this->SimilarityScore < RegionPair.getSimilarityScore();
  }

  bool operator>(const MergeableRegionPair &RegionPair) {
    return this->SimilarityScore > RegionPair.getSimilarityScore();
  }

  bool operator==(const MergeableRegionPair &RegionPair) {
    return this->SimilarityScore == RegionPair.getSimilarityScore();
  }

  friend llvm::raw_ostream &operator<<(llvm::raw_ostream &OS,
                                       MergeableRegionPair &MRP) {
    OS << "[ Left entry : " << MRP.getLeftEntry()->getName()
       << ", Left exit : " << MRP.getLeftExit()->getName()
       << ", Right entry : " << MRP.getRightEntry()->getName()
       << ", Right exit : " << MRP.getRightExit()->getName()
       << " ]";
    return OS;
  }

  // returns true if R1 dominates other.R1 and R2 dominates other.R2
  // i.e. this and other can be independantly mergeable
  bool dominates(std::shared_ptr<MergeableRegionPair> &Other,
                 DominatorTree &DT);

  // Region *getLeftRegion() const { return R1; }
  // Region *getRightRegion() const { return R2; }
  BasicBlock* getLeftEntry() {return LEntry;}
  BasicBlock* getLeftExit() {return LExit;}

  BasicBlock* getRightEntry() {return REntry;}
  BasicBlock* getRightExit() {return RExit;}

  DenseMap<BasicBlock *, BasicBlock *>::iterator begin() {
    return Mapping.begin();
  }
  DenseMap<BasicBlock *, BasicBlock *>::iterator end() { return Mapping.end(); }

  BasicBlock *getMatchingRightBb(BasicBlock *BB);
};

struct RegionMeldingProfitabilityModel : public ScoringFunction<Region*> {
  public:
  int operator() (Region* R1, Region* R2) override {
    RegionComparator RC(R1, R2);
    if(!RC.compare()) 
      return 0;
    DenseMap<BasicBlock*, BasicBlock*> Mapping;
    RC.getMapping(Mapping);
    double Score = Utils::computeRegionSimilarity(Mapping, R1->getExit());

    return (int)(Score * 100);
    
  }
  int gap(int K) override { return 0; }

};



// class to analyze merebale control-flow
class RegionAnalyzer {
private:
  BasicBlock *DivergentBB;
  Value *DivergentCondition;
  DominatorTree &DT;
  std::shared_ptr<RegionInfo> RI;
  PostDominatorTree &PDT;
  // DominanceFrontier DF;

  // left path and right path regions
  SmallVector<Region *, 0> LeftRegions;
  SmallVector<Region *, 0> RightRegions;

  // best matching of regions
  SmallVector<std::shared_ptr<MergeableRegionPair>, 0> BestRegionMatch;
  // best mathcing basic blocks, if regions do not exist
  std::pair<BasicBlock *, BasicBlock *> BestBbMatch{nullptr, nullptr};
  bool HasBbMatch = false;
  double BestBbMatchSimilarityScore = 0.0;
  // B2R exact candidate enumeration (DDG mode): all MergeableBlocks on the
  // region side when one arm is a single BB and the other contains regions.
  SmallVector<BasicBlock *, 16> B2RCandidates;
  bool B2RExpandingLeft = false;

  void findMergeableRegions(BasicBlock &BB);
  BasicBlock *findMostSimilarBb(BasicBlock *BB, BasicBlock *PathEntry,
                                SmallVectorImpl<BasicBlock *> &Candidates);
  // find mergeable BBs such that no additional divergence is introduced
  // i.e. any BB such that BB post domintes 'From' but not equal to 'To'
  void findMergeableBBsInPath(BasicBlock *From, BasicBlock *To,
                              SmallVectorImpl<BasicBlock *> &MeregeableBBs);

  void computeGreedyRegionMatch();
  void computeSARegionMatch();

public:
  RegionAnalyzer(BasicBlock *BB, DominatorTree &DT,
                PostDominatorTree &PDT);

  void computeRegionMatch();


  // region analyzer's result
  DenseMap<BasicBlock *, BasicBlock *> getRegionMatch(unsigned Index);
  DenseSet<BasicBlock *> getFlippedBranches(unsigned Index) const;
  const SmallVectorImpl<RegionIsomorphism> &
  getCandidateIsomorphisms(unsigned Index) const;
  unsigned getR2RNumFlippableBranches(unsigned Index) const;
  bool r2rUsedBudgetFallback(unsigned Index) const;
  void selectRegionIsomorphism(unsigned Index, unsigned IsoIdx);
  bool hasB2RCandidates() const { return HasBbMatch && !B2RCandidates.empty(); }
  const SmallVectorImpl<BasicBlock *> &getB2RCandidateBlocks() const {
    return B2RCandidates;
  }
  bool isB2RExpandingLeft() const { return B2RExpandingLeft; }
  void selectB2RMatchBlock(BasicBlock *MatchedBB) {
    if (!MatchedBB)
      return;
    if (B2RExpandingLeft)
      BestBbMatch.second = MatchedBB;
    else
      BestBbMatch.first = MatchedBB;
    BestBbMatchSimilarityScore =
        Utils::computeBBSimilarty(BestBbMatch.first, BestBbMatch.second);
  }
  std::pair<BasicBlock *, BasicBlock *> getRegionMatchEntryBlocks(unsigned Index);
  std::pair<BasicBlock *, BasicBlock *> getRegionMatchExitBlocks(unsigned Index);
  // bool isInsideRegionMatch(BasicBlock *BB, unsigned Index);
  bool hasAnyProfitableMatch();
  bool isRegionMatchProfitable(unsigned Index);
  unsigned regionMatchSize() const;
  
  // region replication, only applicable for BB-region melding
  bool requireRegionReplication();

  bool requireRegionSimplification(Region* R);

  // region alignment has shared basic blocks
  // i.e. R's Exit is the entry of the next region in the alignment
  // bool regionAlignmentHasSharedBB(Region* R);

  // infomation about divergent region
  // Function *getFunction() const { return TopBb->getParent(); }
  Value *getDivergentCondition() const {return DivergentCondition;}
  BasicBlock *getDivergentBlock() const { return DivergentBB; }
  Function* getParentFunction() const {return getDivergentBlock()->getParent();}
  // Region *getTopRegion() { return RI.getRegionFor(TopBb); }
  // Region *getRegionFor(BasicBlock *BB) { return RI.getRegionFor(BB); }
  
  // control-flow analysis
  PostDominatorTree *getPDT() { return &PDT; }
  DominatorTree *getDT() { return &DT; }
  std::shared_ptr<RegionInfo> getRI() {return RI;}
  // DominanceFrontier *getDF() {return &DF;}
  void recomputeControlFlowAnalyses();
  
  void printAnalysis(llvm::raw_ostream &OS);
};

} // namespace llvm

#endif