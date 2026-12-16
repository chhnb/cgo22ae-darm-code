#ifndef LLVM_LIB_TRANSFORMS_CFMELDER_DISPATCHPOINT_H
#define LLVM_LIB_TRANSFORMS_CFMELDER_DISPATCHPOINT_H

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"

namespace llvm {

class PostDominatorTree;
class DominatorTree;
class Loop;
class LoopInfo;
struct DDGPassState;
class PHINode;
class BranchInst;
class MDNode;
class Use;
class DataLayout;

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
    // When set, use this branch's two successors instead of the arm indices.
    BasicBlock *SubtreeBranch = nullptr;
  };

  /// Recognize a dispatch rooted at BB without changing the IR. Switch case
  /// values use signed order for sorting, hulls, and later selector synthesis.
  static bool recognizeAt(BasicBlock *BB, const DominatorTree &DT,
                          PostDominatorTree &PDT,
                          DispatchPoint &Out);

  /// Enumerate the shapes the merge operators can handle directly. A chain
  /// pairs the successors of each branch (arms or subtrees for RegionMelder)
  /// and pairs exits of consecutive branches by combining their conditions.
  /// A switch pairs adjacent case arms and permitted pairs with its default.
  /// These shapes bound the number of candidates to O(K) per dispatch point
  /// to control compile time, independently of whether other pairs could meld.
  void candidates(SmallVectorImpl<Candidate> &Out) const;

  /// Choose a side whose signed hull contains no values of the other side.
  /// Default has the complement of every explicit switch case value.
  bool selectHull(unsigned Left, unsigned Right, bool &UseLeftHull) const;

  bool hasDivergentChainPrefix(
      unsigned Left, function_ref<bool(const Value &)> IsDivergent) const;

  /// The ordinary two-way branch already supplies a divergent block.
  BasicBlock *reusableBranch(unsigned Left, unsigned Right) const;
};

/// Temporarily expose a pair as a real two-way divergence to RegionAnalyzer.
/// A dry-run must call rollback before observing the function again.
class TemporaryDispatchPair {
  struct PhiState {
    PHINode *Phi = nullptr;
    SmallVector<std::pair<Value *, BasicBlock *>, 4> Incoming;
    SmallVector<bool, 4> Moved;
  };
  DominatorTree &DT;
  PostDominatorTree &PDT;
  LoopInfo &LI;
  DDGPassState *PassState;
  BasicBlock *Gate = nullptr;
  BasicBlock *ChainJoin = nullptr;
  BasicBlock *SecondDispatch = nullptr;
  BranchInst *OriginalBranch = nullptr;
  SmallVector<Value *, 3> OriginalBranchOperands;
  BasicBlock *SecondDispatchNext = nullptr;
  Value *OriginalFirstCondition = nullptr;
  MDNode *OriginalFirstProfile = nullptr;
  MDNode *OriginalFirstLoopMD = nullptr;
  Loop *OriginalSecondLoop = nullptr;
  SmallVector<unsigned, 4> OriginalLoopPositions;
  SmallVector<Instruction *, 8> Hoisted;
  SmallVector<std::pair<PHINode *, unsigned>, 4> ContinuationPhis;
  SmallVector<DispatchEdge, 8> Edges;
  SmallVector<BasicBlock *, 8> OriginalTargets;
  SmallVector<PhiState, 8> Phis;
  // PHI operand storage can move. Identify uses by their user and operand.
  DenseMap<Value *, DenseMap<std::pair<const User *, unsigned>, unsigned>> UseOrders;
  void rememberUseOrder(Value *V);
  PHINode *TakePhi = nullptr;
  PHINode *TestPhi = nullptr;
  SmallVector<PHINode *, 8> EntryPhis;
  SmallVector<PHINode *, 8> BridgePhis;
  SmallVector<Instruction *, 8> Predicates;
  SmallVector<std::pair<Use *, Value *>, 8> RewrittenUses;
  double DispatchCredit = 0.0;
  bool MarkedDivergent = false;

  void prepareChain(const DispatchArm &L, const DispatchArm &R);
  void prepareSpeculativeChain(BranchInst *PBranch, BasicBlock *Rest,
                               Value *ToLeft, Value *ToRight);
  void restoreSpeculativeChain();
  void prepareSwitch(const DispatchArm &L, const DispatchArm &R,
                     bool UseLeftHull);
  void moveEntryPhis(BasicBlock *PhiBlock);
  void bridgeChainUses();
  void clear();

public:
  struct Cost {
    double Selector = 0.0;
    double Bridge = 0.0;
    double Dispatch = 0.0;
  };
  TemporaryDispatchPair(DominatorTree &DT, PostDominatorTree &PDT,
                        LoopInfo &LI, DDGPassState *PassState)
      : DT(DT), PDT(PDT), LI(LI), PassState(PassState) {}
  ~TemporaryDispatchPair();
  TemporaryDispatchPair(const TemporaryDispatchPair &) = delete;
  TemporaryDispatchPair &operator=(const TemporaryDispatchPair &) = delete;

  /// No source block, instruction, or value receives a name during prepare.
  bool prepare(const DispatchPoint &DP, unsigned Left, unsigned Right,
               bool IsDivergent);
  void rollback();
  void releaseAfterCommit();
  Cost getCost(const DataLayout &DL) const;
  unsigned netInstructionIncrease() const;
  BasicBlock *getGate() const { return Gate; }
};

} // namespace llvm

#endif
