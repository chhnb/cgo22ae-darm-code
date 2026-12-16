#ifndef LLVM_LIB_TRANSFORMS_REGION_REPLICATOR_H
#define LLVM_LIB_TRANSFORMS_REGION_REPLICATOR_H

#include "RegionAnalyzer.h"

namespace llvm {

class RegionReplicator {
private:
  RegionAnalyzer &MA;
  bool IsExpandingLeft;
  // mapping from orig to replicated basic blocks
  DenseMap<BasicBlock *, BasicBlock *> Mapping;
  // instructions belonging to branchless predicated RMW sequences
  // (rr.redun.load, rr.store.sel, store) created by fullPredicateStores
  SmallPtrSet<const Instruction *, 32> PredicatedRMWInsts;

  BasicBlock *replicateCFG(BasicBlock *ExpandedBlock, BasicBlock *MatchedBlock,
                           Region *RegionToReplicate);
  void addPhiNodes(BasicBlock *ExpandedBlock, Region *ReplicatedRegion);
  void concretizeBranchConditions(BasicBlock *ExpandedBlock,
                                  Region *ReplicatedRegion);
  void fullPredicateStores(Region *RToReplicate,
                                              BasicBlock *MatchedBlock);

public:
  RegionReplicator(RegionAnalyzer &MA, bool IsExpandingLeft)
      : MA(MA), IsExpandingLeft(IsExpandingLeft) {}

  // expands SingleBB to have the same control flow as R
  Region *replicate(BasicBlock *ExpandedBlock, BasicBlock *MatchedBlock,
                    Region *RegionToReplicate);
  void getBasicBlockMapping(DenseMap<BasicBlock *, BasicBlock *> &Map,
                            bool IsExpandingLeft);
  const SmallPtrSet<const Instruction *, 32> &getPredicatedRMWInsts() const {
    return PredicatedRMWInsts;
  }

  /// Returns true iff SI can be safely converted into a branchless
  /// load-select-store RMW inside a replicated region: strictly thread-private
  /// (addrspace 5) static alloca with constant in-bounds offset, provably
  /// dereferenceable & aligned at CtxI (DivergentBB) for all lanes (zero data
  /// race, zero OOB/fault risk on inactive lanes).
  static bool isSafeForPredicatedRMW(const StoreInst *SI,
                                     const DominatorTree *DT,
                                     const Instruction *CtxI = nullptr);
  static Value *findLiveValueForPredicatedRMW(const StoreInst *SI,
                                              const DominatorTree *DT,
                                              const Instruction *CtxI = nullptr);

  /// Compute the subset of blocks in RToReplicate (excluding MatchedBlock)
  /// that ExpandedBlock threads can actually traverse (ancestors U descendants
  /// of MatchedBlock inside RToReplicate). Sibling blocks off the path are
  /// unreachable for ExpandedBlock threads and need zero store predication.
  static SmallPtrSet<BasicBlock *, 16>
  computeExpandedReachableBlocks(Region *RToReplicate,
                                 BasicBlock *MatchedBlock);
};

} // namespace llvm

#endif