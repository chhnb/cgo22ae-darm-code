#ifndef LLVM_LIB_TRANSFORMS_CFMELDER_UTILS_H
#define LLVM_LIB_TRANSFORMS_CFMELDER_UTILS_H

#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/RegionInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/raw_ostream.h"

#define CFMELDER_DEBUG

#ifdef CFMELDER_DEBUG

#define INFO errs() << "INFO   : "
#define DEBUG errs() << "DEBUG  : "

#endif

#ifdef CFMELDER_INFO

#define INFO errs() << "INFO   : "
#define DEBUG

#endif

namespace llvm {


// utility functions
class Utils {
public:
  static std::pair<unsigned, unsigned> computeLatReductionAtBest(BasicBlock *BB1,
                                              BasicBlock *BB2) ;
  static double computeBBSimilarty(BasicBlock *BB1,
                                   BasicBlock *BB2);
  static double
  computeRegionSimilarity(const DenseMap<BasicBlock *, BasicBlock *> &Mapping, BasicBlock* LExit);

  /// Sort every PHI node's incoming list by function block order so downstream
  /// passes and SimplifyCFG observe a canonical, deterministic order.
  static void canonicalizePHIIncomingOrder(Function &F);

  /// Canonicalize PHI order and run SimplifyCFG (without sinking/hoisting or
  /// folding conditional branches) to a fixed point.
  static bool simplifyFunction(Function &F, const TargetTransformInfo &TTI);
};



} // namespace llvm

#endif