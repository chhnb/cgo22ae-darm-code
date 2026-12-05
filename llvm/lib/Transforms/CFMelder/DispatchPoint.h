#ifndef LLVM_LIB_TRANSFORMS_CFMELDER_DISPATCHPOINT_H
#define LLVM_LIB_TRANSFORMS_CFMELDER_DISPATCHPOINT_H

#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"

namespace llvm {

class PostDominatorTree;
class DominatorTree;

struct DispatchEdge {
  BasicBlock *From = nullptr;
  unsigned SuccessorIndex = 0;
};

struct DispatchArm {
  BasicBlock *Entry = nullptr;
  SmallVector<DispatchEdge, 4> InEdges;
  SmallVector<BasicBlock *, 8> RegionBlocks;
  SmallVector<ConstantInt *, 4> Values;
  ConstantInt *MinValue = nullptr;
  ConstantInt *MaxValue = nullptr;
  bool IsDefault = false;
};

struct DispatchPoint {
  enum Kind { Chain, Switch } K = Chain;
  SmallVector<BasicBlock *, 8> DispatchBlocks;
  SmallVector<DispatchArm, 8> Arms;
  SmallVector<ConstantInt *, 16> ExplicitCasesSorted;
  BasicBlock *Join = nullptr;

  struct Candidate {
    unsigned Left = 0;
    unsigned Right = 0;
  };

  /// Recognize a dispatch rooted at BB without changing the IR. Switch case
  /// values use signed order for sorting, hulls, and later selector synthesis.
  static bool recognizeAt(BasicBlock *BB, const DominatorTree &DT,
                          PostDominatorTree &PDT,
                          DispatchPoint &Out);

  /// Match v6's two-way merge-location filter in k2-only mode.
  bool isLegacyTwoWayMergeLocation(PostDominatorTree &PDT) const;

  /// Restricting candidates to adjacent arms bounds evaluation to O(K) per
  /// dispatch point. Adjacency is a compile-time search limit, not a
  /// correctness requirement for melding.
  void candidates(SmallVectorImpl<Candidate> &Out) const;

  /// Choose a side whose signed hull contains no values of the other side.
  /// Default has the complement of every explicit switch case value.
  bool selectHull(unsigned Left, unsigned Right, bool &UseLeftHull) const;
};

} // namespace llvm

#endif
