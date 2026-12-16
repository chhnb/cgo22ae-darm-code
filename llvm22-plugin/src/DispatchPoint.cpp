#include "DispatchPoint.h"
#include "DARMCostModel.h"
#include "DDGB2BMelder.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include <algorithm>

namespace llvm {
namespace {

// A region has one entry and no exit other than Join. Entry may be a loop
// header; nested branches, loops, and switches remain inside the region.
static bool collectRegion(BasicBlock *Entry, BasicBlock *Join,
                          const DominatorTree &DT,
                          SmallVectorImpl<BasicBlock *> &Blocks) {
  if (!Entry || Entry == Join || Entry->hasAddressTaken())
    return false;
  SmallPtrSet<BasicBlock *, 16> Seen;
  Blocks.clear();
  Seen.insert(Entry);
  Blocks.push_back(Entry);
  for (unsigned I = 0; I < Blocks.size(); ++I) {
    BasicBlock *BB = Blocks[I];
    if (BB->hasAddressTaken() || !DT.dominates(Entry, BB))
      return false;
    Instruction *Term = BB->getTerminator();
    if (!Term || (!isa<BranchInst>(Term) && !isa<SwitchInst>(Term)))
      return false;
    for (BasicBlock *Succ : successors(BB)) {
      if (Succ != Join && Seen.insert(Succ).second)
        Blocks.push_back(Succ);
    }
  }

  for (BasicBlock *BB : Blocks) {
    for (BasicBlock *Pred : predecessors(BB)) {
      if (BB != Entry && !Seen.count(Pred))
        return false;
    }
  }
  return true;
}

static bool validArm(BasicBlock *Entry, BasicBlock *Join,
                     const DominatorTree &DT,
                     const SmallPtrSetImpl<BasicBlock *> &DispatchBlocks,
                     DispatchArm &Arm) {
  Arm.Entry = Entry;
  if (Entry == Join)
    return true;
  if (!collectRegion(Entry, Join, DT, Arm.RegionBlocks))
    return false;
  SmallPtrSet<BasicBlock *, 16> RegionBlocks(Arm.RegionBlocks.begin(),
                                               Arm.RegionBlocks.end());
  for (BasicBlock *Pred : predecessors(Entry)) {
    if (!RegionBlocks.count(Pred) && !DispatchBlocks.count(Pred))
      return false;
  }
  return true;
}

static bool signedLess(ConstantInt *A, ConstantInt *B) {
  return A->getValue().slt(B->getValue());
}

static bool hullExcludes(const DispatchArm &A, const DispatchArm &B) {
  if (A.IsDefault || !A.MinValue)
    return false;
  const APInt &Lo = A.MinValue->getValue();
  const APInt &Hi = A.MaxValue->getValue();
  for (ConstantInt *V : B.Values) {
    const APInt &X = V->getValue();
    if (!X.slt(Lo) && !Hi.slt(X))
      return false;
  }
  return true;
}

static bool hullHasNoDefault(const DispatchPoint &DP,
                             const DispatchArm &A) {
  if (!A.MinValue)
    return false;
  const APInt &Lo = A.MinValue->getValue();
  const APInt &Hi = A.MaxValue->getValue();
  const auto &Cases = DP.ExplicitCasesSorted;
  auto It = std::lower_bound(Cases.begin(), Cases.end(), A.MinValue,
                             signedLess);
  if (It == Cases.end() || (*It)->getValue() != Lo)
    return false;
  APInt Previous = Lo;
  for (++It; It != Cases.end() && !Hi.slt((*It)->getValue()); ++It) {
    const APInt &Current = (*It)->getValue();
    if (Current != Previous && Current != Previous + 1)
      return false;
    Previous = Current;
  }
  return Previous == Hi;
}

} // namespace

bool DispatchPoint::recognizeAt(BasicBlock *BB, const DominatorTree &DT,
                                PostDominatorTree &PDT,
                                DispatchPoint &Out) {
  Out = DispatchPoint();
  if (!BB)
    return false;
  auto *PDNode = PDT.getNode(BB);
  if (!PDNode || !PDNode->getIDom())
    return false;
  BasicBlock *Join = PDNode->getIDom()->getBlock();
  if (!Join || Join == BB)
    return false;
  Out.Join = Join;

  if (auto *SI = dyn_cast<SwitchInst>(BB->getTerminator())) {
    Out.K = Switch;
    Out.DispatchBlocks.push_back(BB);
    SmallPtrSet<BasicBlock *, 1> DispatchBlocks;
    DispatchBlocks.insert(BB);
    DenseMap<BasicBlock *, unsigned> Indices;
    auto addEdge = [&](BasicBlock *Dest, unsigned Index,
                       ConstantInt *Value, bool Default) -> bool {
      auto It = Indices.find(Dest);
      if (It == Indices.end()) {
        DispatchArm Arm;
        if (!validArm(Dest, Join, DT, DispatchBlocks, Arm))
          return false;
        unsigned NewIndex = Out.Arms.size();
        Out.Arms.push_back(std::move(Arm));
        Indices[Dest] = NewIndex;
        It = Indices.find(Dest);
      }
      DispatchArm &Arm = Out.Arms[It->second];
      Arm.InEdges.push_back({BB, Index});
      if (Value)
        Arm.Values.push_back(Value);
      Arm.IsDefault |= Default;
      return true;
    };
    if (!addEdge(SI->getDefaultDest(), 0, nullptr, true))
      return false;
    for (auto Case : SI->cases())
      if (!addEdge(Case.getCaseSuccessor(), Case.getSuccessorIndex(),
                   Case.getCaseValue(), false))
        return false;
    if (Out.Arms.size() < 2)
      return false;
    for (DispatchArm &Arm : Out.Arms) {
      if (Arm.IsDefault)
        continue;
      auto Bounds = std::minmax_element(Arm.Values.begin(),
                                        Arm.Values.end(), signedLess);
      Arm.MinValue = *Bounds.first;
      Arm.MaxValue = *Bounds.second;
      Out.ExplicitCasesSorted.append(Arm.Values.begin(), Arm.Values.end());
    }
    std::sort(Out.ExplicitCasesSorted.begin(),
              Out.ExplicitCasesSorted.end(), signedLess);
    std::stable_sort(Out.Arms.begin(), Out.Arms.end(),
                     [](const DispatchArm &A, const DispatchArm &B) {
                       if (A.IsDefault != B.IsDefault)
                         return !A.IsDefault;
                       return signedLess(A.MinValue, B.MinValue);
                     });
  } else if (auto *BI = dyn_cast<BranchInst>(BB->getTerminator())) {
    if (!BI->isConditional() || BI->getSuccessor(0) == BI->getSuccessor(1))
      return false;
    Out.K = Chain;
    SmallPtrSet<BasicBlock *, 8> DispatchBlocks;
    SmallVector<unsigned, 8> ContinuationEdges;
    for (BasicBlock *Cur = BB;;) {
      Out.DispatchBlocks.push_back(Cur);
      DispatchBlocks.insert(Cur);
      auto canContinue = [&](BasicBlock *Next) {
        if (Next == Join || Next->getSinglePredecessor() != Cur ||
            DispatchBlocks.count(Next))
          return false;
        auto *Branch = dyn_cast<BranchInst>(Next->getTerminator());
        return Branch && Branch->isConditional() &&
               Branch->getSuccessor(0) != Branch->getSuccessor(1);
      };
      auto *Branch = Cur->getTerminator();
      bool TrueContinues = canContinue(Branch->getSuccessor(0));
      bool FalseContinues = canContinue(Branch->getSuccessor(1));
      if (TrueContinues == FalseContinues)
        break;
      unsigned Continuation = TrueContinues ? 0 : 1;
      ContinuationEdges.push_back(Continuation);
      Cur = Branch->getSuccessor(Continuation);
    }

    for (;;) {
      Out.Arms.clear();
      DenseMap<BasicBlock *, unsigned> Indices;
      SmallVector<unsigned, 8> FirstLayer;
      auto addEdge = [&](unsigned Layer, unsigned Succ) {
        BasicBlock *From = Out.DispatchBlocks[Layer];
        BasicBlock *Entry = From->getTerminator()->getSuccessor(Succ);
        auto Insert = Indices.try_emplace(Entry, Out.Arms.size());
        if (Insert.second) {
          Out.Arms.emplace_back();
          Out.Arms.back().Entry = Entry;
          FirstLayer.push_back(Layer);
        }
        Out.Arms[Insert.first->second].InEdges.push_back({From, Succ});
      };
      unsigned Last = Out.DispatchBlocks.size() - 1;
      for (unsigned I = 0; I < Last; ++I)
        addEdge(I, 1 - ContinuationEdges[I]);
      // The final layer may be the result of truncation. Both successors
      // are arms here, including the former continuation.
      addEdge(Last, 0);
      addEdge(Last, 1);

      unsigned Keep = Out.DispatchBlocks.size();
      SmallPtrSet<BasicBlock *, 32> Seen;
      for (unsigned I = 0; I < Out.Arms.size(); ++I) {
        DispatchArm &Arm = Out.Arms[I];
        bool Valid = validArm(Arm.Entry, Join, DT, DispatchBlocks, Arm);
        if (Valid)
          for (BasicBlock *Block : Arm.RegionBlocks)
            if (DispatchBlocks.count(Block) || !Seen.insert(Block).second) {
              Valid = false;
              break;
            }
        if (!Valid) {
          Keep = FirstLayer[I];
          break;
        }
      }
      if (Keep == Out.DispatchBlocks.size())
        return Out.Arms.size() >= 2;
      if (Keep == 0)
        return false;
      while (Out.DispatchBlocks.size() > Keep) {
        DispatchBlocks.erase(Out.DispatchBlocks.back());
        Out.DispatchBlocks.pop_back();
      }
    }
  } else {
    return false;
  }

  SmallPtrSet<BasicBlock *, 32> Seen;
  for (const DispatchArm &Arm : Out.Arms)
    for (BasicBlock *Block : Arm.RegionBlocks)
      if (std::find(Out.DispatchBlocks.begin(), Out.DispatchBlocks.end(),
                    Block) != Out.DispatchBlocks.end() ||
          !Seen.insert(Block).second)
        return false;
  return true;
}

bool DispatchPoint::selectHull(unsigned Left, unsigned Right,
                               bool &UseLeftHull) const {
  if (K != Switch || Left >= Arms.size() || Right >= Arms.size() ||
      Left == Right || Arms[Left].Entry == Join || Arms[Right].Entry == Join)
    return false;
  const DispatchArm &L = Arms[Left], &R = Arms[Right];
  if (!L.IsDefault && hullExcludes(L, R) &&
      (!R.IsDefault || hullHasNoDefault(*this, L))) {
    UseLeftHull = true;
    return true;
  }
  if (!R.IsDefault && hullExcludes(R, L) &&
      (!L.IsDefault || hullHasNoDefault(*this, R))) {
    UseLeftHull = false;
    return true;
  }
  return false;
}

// The structured rewrite has one exit edge per arm and one continuation
// edge between the two dispatch blocks. A repeated entry can still be
// recognized as an arm, but cannot participate in this rewrite.
static bool canPairChainArms(const DispatchArm &L, const DispatchArm &R) {
  if (L.InEdges.size() != 1 || R.InEdges.size() != 1)
    return false;
  const DispatchEdge &P = L.InEdges.front(), &Q = R.InEdges.front();
  return P.From == Q.From ||
         (P.From->getTerminator()->getSuccessor(1 - P.SuccessorIndex) ==
              Q.From &&
          Q.From->getSinglePredecessor() == P.From);
}

void DispatchPoint::candidates(SmallVectorImpl<Candidate> &Out) const {
  Out.clear();
  if (K == Chain) {
    DenseMap<BasicBlock *, unsigned> SingleEdgeArms;
    for (unsigned I = 0; I < Arms.size(); ++I)
      if (Arms[I].Entry != Join && Arms[I].InEdges.size() == 1)
        SingleEdgeArms[Arms[I].Entry] = I;

    auto addPair = [&](BasicBlock *X, BasicBlock *Y) {
      auto Left = SingleEdgeArms.find(X);
      auto Right = SingleEdgeArms.find(Y);
      if (Left != SingleEdgeArms.end() && Right != SingleEdgeArms.end() &&
          Left != Right && canPairChainArms(Arms[Left->second],
                                          Arms[Right->second]))
        Out.push_back({Left->second, Right->second});
    };

    // Enumerate exit edges by layer. The final layer has two exits, either
    // of which can pair with the preceding layer's exit.
    for (unsigned I = 1; I < DispatchBlocks.size(); ++I) {
      auto *P = DispatchBlocks[I - 1]->getTerminator();
      BasicBlock *Q = DispatchBlocks[I];
      BasicBlock *X = P->getSuccessor(P->getSuccessor(0) == Q ? 1 : 0);
      for (BasicBlock *Y : successors(Q))
        addPair(X, Y);
    }
    if (!DispatchBlocks.empty()) {
      auto *Last = DispatchBlocks.back()->getTerminator();
      addPair(Last->getSuccessor(0), Last->getSuccessor(1));
    }
    // The exit must be nonempty and must not also be reached from the subtree.
    for (unsigned I = 1; I < DispatchBlocks.size(); ++I) {
      BasicBlock *P = DispatchBlocks[I - 1];
      auto *Branch = P->getTerminator();
      BasicBlock *Q = DispatchBlocks[I];
      BasicBlock *Exit =
          Branch->getSuccessor(Branch->getSuccessor(0) == Q ? 1 : 0);
      if (SingleEdgeArms.count(Exit))
        Out.push_back({0, 0, P});
    }
    return;
  }
  for (unsigned I = 1; I < Arms.size(); ++I) {
    bool UseLeftHull = false;
    if (!Arms[I].IsDefault && selectHull(I - 1, I, UseLeftHull))
      Out.push_back({I - 1, I});
  }
  for (unsigned I = 0; I < Arms.size(); ++I) {
    if (!Arms[I].IsDefault)
      continue;
    for (unsigned J = 0; J < Arms.size(); ++J) {
      bool UseLeftHull = false;
      if (J != I && selectHull(J, I, UseLeftHull))
        Out.push_back({J, I});
    }
  }
}

BasicBlock *DispatchPoint::reusableBranch(unsigned Left,
                                           unsigned Right) const {
  if (Left >= Arms.size() || Right >= Arms.size() || Left == Right ||
      Arms[Left].InEdges.size() != 1 || Arms[Right].InEdges.size() != 1)
    return nullptr;
  const DispatchEdge &L = Arms[Left].InEdges[0];
  const DispatchEdge &R = Arms[Right].InEdges[0];
  if (L.From != R.From)
    return nullptr;
  auto *BI = dyn_cast<BranchInst>(L.From->getTerminator());
  if (!BI || !BI->isConditional() ||
      BI->getSuccessor(0) != Arms[Left].Entry ||
      BI->getSuccessor(1) != Arms[Right].Entry)
    return nullptr;
  return L.From;
}

bool DispatchPoint::hasDivergentChainPrefix(
    unsigned Left, function_ref<bool(const Value &)> IsDivergent) const {
  SmallPtrSet<BasicBlock *, 8> Sources;
  for (const DispatchEdge &Edge : Arms[Left].InEdges)
    Sources.insert(Edge.From);
  for (BasicBlock *Block : DispatchBlocks) {
    if (IsDivergent(*cast<BranchInst>(Block->getTerminator())->getCondition()))
      return true;
    Sources.erase(Block);
    if (Sources.empty())
      break;
  }
  return false;
}

void TemporaryDispatchPair::rememberUseOrder(Value *V) {
  auto Insert = UseOrders.try_emplace(V);
  if (!Insert.second)
    return;
  auto &Order = Insert.first->second;
  unsigned Index = 0;
  for (const Use &U : V->uses())
    Order[{U.getUser(), U.getOperandNo()}] = Index++;
}

TemporaryDispatchPair::~TemporaryDispatchPair() { rollback(); }

bool TemporaryDispatchPair::prepare(const DispatchPoint &DP, unsigned Left,
                                    unsigned Right, bool IsDivergent) {
  if (Gate || Left >= DP.Arms.size() || Right >= DP.Arms.size() ||
      Left == Right || DP.reusableBranch(Left, Right) || !DP.Join)
    return false;
  clear();
  const DispatchArm &L = DP.Arms[Left], &R = DP.Arms[Right];
  if (L.Entry == DP.Join || R.Entry == DP.Join ||
      (DP.K == DispatchPoint::Chain && !canPairChainArms(L, R)))
    return false;
  bool UseLeftHull = false;
  if (DP.K == DispatchPoint::Switch &&
      !DP.selectHull(Left, Right, UseLeftHull))
    return false;

  // Preflight every edge and entry PHI before changing anything. A PHI with
  // unequal values on duplicate edges from one block cannot be represented
  // by the predecessor-based selector and is left untouched.
  Edges.append(L.InEdges.begin(), L.InEdges.end());
  Edges.append(R.InEdges.begin(), R.InEdges.end());
  for (const DispatchEdge &E : Edges) {
    BasicBlock *Target = E.From->getTerminator()->getSuccessor(E.SuccessorIndex);
    if (Target != L.Entry && Target != R.Entry) {
      Edges.clear();
      return false;
    }
    OriginalTargets.push_back(Target);
  }
  for (BasicBlock *Entry : {L.Entry, R.Entry}) {
    unsigned Expected = 0;
    for (BasicBlock *Target : OriginalTargets)
      Expected += Target == Entry;
    for (PHINode &PN : Entry->phis()) {
      PhiState State;
      State.Phi = &PN;
      unsigned MovedCount = 0;
      for (unsigned I = 0; I < PN.getNumIncomingValues(); ++I) {
        BasicBlock *Pred = PN.getIncomingBlock(I);
        Value *V = PN.getIncomingValue(I);
        bool IsMoved = false;
        for (unsigned J = 0; J < Edges.size(); ++J)
          if (OriginalTargets[J] == Entry && Edges[J].From == Pred) {
            IsMoved = true;
            break;
          }
        if (!IsMoved &&
            std::find(Entry == L.Entry ? L.RegionBlocks.begin()
                                       : R.RegionBlocks.begin(),
                      Entry == L.Entry ? L.RegionBlocks.end()
                                       : R.RegionBlocks.end(),
                      Pred) == (Entry == L.Entry ? L.RegionBlocks.end()
                                                : R.RegionBlocks.end()))
          return false;
        MovedCount += IsMoved;
        for (unsigned J = 0; J < I; ++J)
          if (IsMoved && PN.getIncomingBlock(J) == Pred &&
              PN.getIncomingValue(J) != V)
            return false;
        State.Incoming.push_back({V, Pred});
        State.Moved.push_back(IsMoved);
      }
      if (MovedCount != Expected)
        return false;
      Phis.push_back(std::move(State));
    }
  }

  Function *F = DP.Join->getParent();
  LLVMContext &Ctx = F->getContext();
  for (BasicBlock *Target : {L.Entry, R.Entry})
    rememberUseOrder(Target);
  for (const PhiState &S : Phis)
    for (const auto &Incoming : S.Incoming)
      rememberUseOrder(Incoming.first);

  const DARMCostModel CM = getDARMCostModel();
  double PreChainCreditP = 0.0;
  if (DP.K == DispatchPoint::Chain)
    PreChainCreditP = CM.outerBranchCredit(Edges[0].From, &DT, &PDT);

  Gate = BasicBlock::Create(Ctx, "", F, DP.Join);
  if (Loop *Lp = LI.getLoopFor(DP.DispatchBlocks.front()))
    Lp->addBasicBlockToLoop(Gate, LI);
  if (DP.K == DispatchPoint::Chain)
    prepareChain(L, R);
  else
    prepareSwitch(L, R, UseLeftHull);
  moveEntryPhis(SecondDispatch ? ChainJoin : Gate);
  DT.recalculate(*F);
  PDT.recalculate(*F);
  if (ChainJoin)
    bridgeChainUses();

  if (DP.K == DispatchPoint::Chain) {
    if (!ChainJoin) {
      DispatchCredit = PreChainCreditP;
    } else {
      unsigned ScoreQ = 0;
      for (const Instruction &I : *SecondDispatch)
        if (!isa<PHINode>(&I) && !I.isTerminator())
          ScoreQ += CM.guardInstructionScore(I);
      DispatchCredit = std::max(
          0.0, PreChainCreditP - CM.guardSegmentCost(ScoreQ, /*TwoWay=*/false));
    }
  } else {
    DispatchCredit = CM.outerBranchCredit(Gate, &DT, &PDT);
  }

  assert(Gate->getUniquePredecessor() && "gate must have one predecessor");
  if (IsDivergent && PassState) {
    PassState->markFreshDivergentBlock(Gate);
    if (ChainJoin)
      PassState->markFreshDivergentBlock(ChainJoin);
    MarkedDivergent = true;
  }
  return true;
}

void TemporaryDispatchPair::prepareChain(const DispatchArm &L,
                                         const DispatchArm &R) {
  const DispatchEdge &PE = Edges[0], &QE = Edges[1];
  BasicBlock *P = PE.From, *Q = QE.From;
  SecondDispatch = Q;
  auto *PBranch = cast<BranchInst>(P->getTerminator());
  OriginalBranch = cast<BranchInst>(Q->getTerminator());
  BasicBlock *Rest = OriginalBranch->getSuccessor(1 - QE.SuccessorIndex);
  for (Value *V : OriginalBranch->operands()) {
    OriginalBranchOperands.push_back(V);
    rememberUseOrder(V);
  }
  for (Instruction &I : *Q)
    if (!I.isTerminator() && !I.use_empty())
      rememberUseOrder(&I);

  auto savePredicate = [&](Value *V) {
    if (auto *I = dyn_cast<Instruction>(V))
      Predicates.push_back(I);
    return V;
  };
  LLVMContext &Ctx = P->getContext();
  Value *ToRight = OriginalBranch->getCondition();
  bool CanHoist = !Q->hasAddressTaken() &&
                  llvm::all_of(*Q, [&](const Instruction &I) {
                    return &I == OriginalBranch ||
                           (!I.mayHaveSideEffects() &&
                            isSafeToSpeculativelyExecute(&I));
                  });
  if (QE.SuccessorIndex == 1)
    ToRight = savePredicate(IRBuilder<>(OriginalBranch).CreateNot(ToRight));

  BasicBlock *Dispatch;
  Value *Selector;
  if (CanHoist) {
    OriginalFirstCondition = PBranch->getCondition();
    rememberUseOrder(OriginalFirstCondition);
    rememberUseOrder(Q);
    Selector = OriginalFirstCondition;
    if (PE.SuccessorIndex == 1)
      Selector = savePredicate(IRBuilder<>(PBranch).CreateNot(Selector));
    prepareSpeculativeChain(PBranch, Rest, Selector, ToRight);
    Dispatch = P;
  } else {
    ChainJoin = BasicBlock::Create(Ctx, "", Gate->getParent(), Gate);
    if (Loop *Lp = LI.getLoopFor(Gate))
      Lp->addBasicBlockToLoop(ChainJoin, LI);
    Type *I1 = Type::getInt1Ty(Ctx);
    Value *True = ConstantInt::getTrue(Ctx);
    TestPhi = PHINode::Create(I1, 2, "", ChainJoin);
    TestPhi->addIncoming(True, P);
    TestPhi->addIncoming(ToRight, Q);
    TakePhi = PHINode::Create(I1, 2, "", ChainJoin);
    TakePhi->addIncoming(True, P);
    TakePhi->addIncoming(ConstantInt::getFalse(Ctx), Q);
    auto *JoinBranch = BranchInst::Create(Gate, Rest, TestPhi, ChainJoin);
    JoinBranch->setDebugLoc(OriginalBranch->getDebugLoc());
    if (auto *LoopMD = OriginalBranch->getMetadata(LLVMContext::MD_loop))
      JoinBranch->setMetadata(LLVMContext::MD_loop, LoopMD);

    PBranch->setSuccessor(PE.SuccessorIndex, ChainJoin);
    OriginalBranch->removeFromParent();
    OriginalBranch->dropAllReferences();
    BranchInst::Create(ChainJoin, Q)->setDebugLoc(JoinBranch->getDebugLoc());
    Dispatch = ChainJoin;
    Selector = TakePhi;
  }
  BranchInst::Create(L.Entry, R.Entry, Selector, Gate);
  for (PHINode &PN : Rest->phis())
    for (unsigned I = 0; I < PN.getNumIncomingValues(); ++I)
      if (PN.getIncomingBlock(I) == Q) {
        ContinuationPhis.push_back({&PN, I});
        PN.setIncomingBlock(I, Dispatch);
      }
}

void TemporaryDispatchPair::prepareSpeculativeChain(
    BranchInst *PBranch, BasicBlock *Rest, Value *ToLeft, Value *ToRight) {
  BasicBlock *Q = SecondDispatch;
  for (Instruction &I : make_early_inc_range(*Q)) {
    if (&I == OriginalBranch)
      break;
    // A synthesized negation belongs to the predicate rollback, not to Q.
    if (!llvm::is_contained(Predicates, &I))
      Hoisted.push_back(&I);
    I.moveBefore(PBranch->getIterator());
  }
  OriginalBranch->removeFromParent();
  OriginalBranch->dropAllReferences();
  IRBuilder<> B(PBranch);
  // A plain OR would expose poison on lanes that bypassed Q. A select
  // expresses logical OR without observing the unchosen operand.
  Value *Take = isGuaranteedNotToBeUndefOrPoison(ToRight)
                    ? B.CreateOr(ToLeft, ToRight)
                    : B.CreateSelect(ToLeft, B.getTrue(), ToRight);
  if (Take != ToLeft && Take != ToRight)
    if (auto *I = dyn_cast<Instruction>(Take))
      Predicates.push_back(I);

  OriginalFirstProfile = PBranch->getMetadata(LLVMContext::MD_prof);
  OriginalFirstLoopMD = PBranch->getMetadata(LLVMContext::MD_loop);
  PBranch->setMetadata(LLVMContext::MD_prof, nullptr);
  if (auto *LoopMD = OriginalBranch->getMetadata(LLVMContext::MD_loop))
    PBranch->setMetadata(LLVMContext::MD_loop, LoopMD);
  PBranch->setCondition(Take);
  PBranch->setSuccessor(0, Gate);
  PBranch->setSuccessor(1, Rest);

  SecondDispatchNext = Q->getNextNode();
  OriginalSecondLoop = LI.getLoopFor(Q);
  for (Loop *L = OriginalSecondLoop; L; L = L->getParentLoop())
    OriginalLoopPositions.push_back(
        llvm::find(L->getBlocks(), Q) - L->getBlocks().begin());
  LI.removeBlock(Q);
  Q->removeFromParent();
}

void TemporaryDispatchPair::restoreSpeculativeChain() {
  auto *PBranch = cast<BranchInst>(Edges[0].From->getTerminator());
  BasicBlock *Q = SecondDispatch;
  Q->insertInto(Gate->getParent(), SecondDispatchNext);
  PBranch->setSuccessor(1 - Edges[0].SuccessorIndex, Q);
  PBranch->setCondition(OriginalFirstCondition);
  PBranch->setMetadata(LLVMContext::MD_prof, OriginalFirstProfile);
  PBranch->setMetadata(LLVMContext::MD_loop, OriginalFirstLoopMD);
  if (OriginalSecondLoop) {
    OriginalSecondLoop->addBasicBlockToLoop(Q, LI);
    unsigned I = 0;
    for (Loop *L = OriginalSecondLoop; L; L = L->getParentLoop()) {
      auto &Blocks = L->getBlocksVector();
      std::rotate(Blocks.begin() + OriginalLoopPositions[I++],
                  std::prev(Blocks.end()), Blocks.end());
    }
  }
}

void TemporaryDispatchPair::prepareSwitch(const DispatchArm &L,
                                          const DispatchArm &R,
                                          bool UseLeftHull) {
  auto *SI = cast<SwitchInst>(Edges.front().From->getTerminator());
  LLVMContext &Ctx = SI->getContext();
  auto *Take = PHINode::Create(Type::getInt1Ty(Ctx), Edges.size(), "", Gate);
  TakePhi = Take;
  BranchInst::Create(L.Entry, R.Entry, Take, Gate);

  const DispatchArm &HullArm = UseLeftHull ? L : R;
  const APInt &Lo = HullArm.MinValue->getValue();
  const APInt &Hi = HullArm.MaxValue->getValue();
  IRBuilder<> B(SI);
  Value *Offset = B.CreateSub(
      SI->getCondition(), ConstantInt::get(SI->getCondition()->getType(), Lo));
  Value *InHull = B.CreateICmpULE(
      Offset, ConstantInt::get(SI->getCondition()->getType(), Hi - Lo));
  if (auto *I = dyn_cast<Instruction>(Offset))
    Predicates.push_back(I);
  if (auto *I = dyn_cast<Instruction>(InHull))
    Predicates.push_back(I);
  Value *Sel = UseLeftHull ? InHull : B.CreateNot(InHull);
  if (Sel != InHull)
    if (auto *I = dyn_cast<Instruction>(Sel))
      Predicates.push_back(I);
  for (const DispatchEdge &E : Edges) {
    Take->addIncoming(Sel, E.From);
    SI->setSuccessor(E.SuccessorIndex, Gate);
  }
}

void TemporaryDispatchPair::moveEntryPhis(BasicBlock *PhiBlock) {
  for (PhiState &S : Phis) {
    Value *Moved = nullptr;
    if (!PhiBlock) {
      for (unsigned I = 0; I < S.Incoming.size(); ++I)
        if (S.Moved[I]) {
          Moved = S.Incoming[I].first;
          break;
        }
    } else {
      auto *Phi = PHINode::Create(S.Phi->getType(), Edges.size(), "",
                                  PhiBlock->getTerminator()->getIterator());
      EntryPhis.push_back(Phi);
      for (const DispatchEdge &E : Edges) {
        Value *V = UndefValue::get(S.Phi->getType());
        // Multiple switch edges from one predecessor need identical values.
        for (unsigned J = 0; J < S.Incoming.size(); ++J)
          if (S.Moved[J] && S.Incoming[J].second == E.From) {
            V = S.Incoming[J].first;
            break;
          }
        Phi->addIncoming(V, E.From);
      }
      Moved = Phi;
    }
    assert(Moved && "expected an incoming value for the moved edge");
    while (S.Phi->getNumIncomingValues())
      S.Phi->removeIncomingValue(S.Phi->getNumIncomingValues() - 1, false);
    bool AddedGate = false;
    for (unsigned I = 0; I < S.Incoming.size(); ++I) {
      if (S.Moved[I]) {
        if (!AddedGate) {
          S.Phi->addIncoming(Moved, Gate);
          AddedGate = true;
        }
      } else {
        S.Phi->addIncoming(S.Incoming[I].first, S.Incoming[I].second);
      }
    }
  }
}

void TemporaryDispatchPair::bridgeChainUses() {
  BasicBlock *P = Edges[0].From, *Q = SecondDispatch;
  for (Instruction &Def : *Q) {
    if (Def.isTerminator() || Def.getType()->isVoidTy() ||
        Def.getType()->isTokenTy())
      continue;
    SmallVector<Use *, 8> Uses;
    for (Use &U : Def.uses())
      if (isa<Instruction>(U.getUser()) && !DT.dominates(&Def, U))
        Uses.push_back(&U);
    if (Uses.empty())
      continue;
    auto *Bridge = PHINode::Create(Def.getType(), 2, "",
                                  ChainJoin->getTerminator()->getIterator());
    BridgePhis.push_back(Bridge);
    Type *Ty = Def.getType();
    Value *Filler = (Ty->isIntOrIntVectorTy() || Ty->isFPOrFPVectorTy() ||
                     Ty->isPointerTy())
                        ? static_cast<Value *>(Constant::getNullValue(Ty))
                        : static_cast<Value *>(UndefValue::get(Ty));
    Bridge->addIncoming(Filler, P);
    Bridge->addIncoming(&Def, Q);
    for (Use *U : Uses) {
      RewrittenUses.push_back({U, &Def});
      U->set(Bridge);
    }
  }
}

void TemporaryDispatchPair::rollback() {
  if (!Gate)
    return;
  Function *F = Gate->getParent();
  for (auto &R : RewrittenUses)
    R.first->set(R.second);
  RewrittenUses.clear();
  if (SecondDispatch) {
    if (ChainJoin)
      SecondDispatch->getTerminator()->eraseFromParent();
    else
      restoreSpeculativeChain();
    for (unsigned I = 0; I < OriginalBranchOperands.size(); ++I)
      OriginalBranch->setOperand(I, OriginalBranchOperands[I]);
    OriginalBranch->insertInto(SecondDispatch, SecondDispatch->end());
    OriginalBranch = nullptr;
    for (const auto &Entry : ContinuationPhis)
      Entry.first->setIncomingBlock(Entry.second, SecondDispatch);
  }
  for (unsigned I = 0; I < Edges.size(); ++I)
    Edges[I].From->getTerminator()->setSuccessor(Edges[I].SuccessorIndex,
                                               OriginalTargets[I]);
  for (PhiState &S : Phis) {
    while (S.Phi->getNumIncomingValues())
      S.Phi->removeIncomingValue(S.Phi->getNumIncomingValues() - 1, false);
    for (const auto &Incoming : S.Incoming)
      S.Phi->addIncoming(Incoming.first, Incoming.second);
  }
  if (MarkedDivergent) {
    PassState->unmarkFreshDivergentBlock(Gate);
    if (ChainJoin)
      PassState->unmarkFreshDivergentBlock(ChainJoin);
  }
  Gate->dropAllReferences();
  if (ChainJoin) {
    LI.removeBlock(ChainJoin);
    ChainJoin->dropAllReferences();
    ChainJoin->eraseFromParent();
  }
  LI.removeBlock(Gate);
  Gate->eraseFromParent();
  for (auto It = Predicates.rbegin(); It != Predicates.rend(); ++It)
    (*It)->eraseFromParent();
  for (Instruction *I : Hoisted)
    I->moveBefore(SecondDispatch->getTerminator()->getIterator());
  for (const auto &Order : UseOrders) {
    auto rank = [&](const Use &U) {
      auto ID = std::make_pair(U.getUser(), U.getOperandNo());
      auto It = Order.second.find(ID);
      return It == Order.second.end() ? Order.second.size() : It->second;
    };
    Order.first->sortUseList([&](const Use &A, const Use &B) {
      return rank(A) < rank(B);
    });
  }
  clear();
  DT.recalculate(*F);
  PDT.recalculate(*F);
}

void TemporaryDispatchPair::releaseAfterCommit() {
  if (MarkedDivergent) {
    PassState->unmarkFreshDivergentBlock(Gate);
    if (ChainJoin)
      PassState->unmarkFreshDivergentBlock(ChainJoin);
  }
  if (OriginalBranch)
    OriginalBranch->deleteValue();
  if (SecondDispatch && !ChainJoin)
    SecondDispatch->deleteValue();
  clear();
}

void TemporaryDispatchPair::clear() {
  Gate = nullptr;
  ChainJoin = nullptr;
  SecondDispatch = nullptr;
  OriginalBranch = nullptr;
  SecondDispatchNext = nullptr;
  OriginalFirstCondition = nullptr;
  OriginalFirstProfile = nullptr;
  OriginalFirstLoopMD = nullptr;
  OriginalSecondLoop = nullptr;
  OriginalLoopPositions.clear();
  Hoisted.clear();
  MarkedDivergent = false;
  Edges.clear();
  OriginalTargets.clear();
  OriginalBranchOperands.clear();
  ContinuationPhis.clear();
  Phis.clear();
  UseOrders.clear();
  Predicates.clear();
  RewrittenUses.clear();
  DispatchCredit = 0.0;
  TakePhi = nullptr;
  TestPhi = nullptr;
  EntryPhis.clear();
  BridgePhis.clear();
}

TemporaryDispatchPair::Cost
TemporaryDispatchPair::getCost(const DataLayout &DL) const {
  Cost C;
  if (!Gate)
    return C;
  const DARMCostModel &CM = getDARMCostModel();
  auto phiCost = [&](const PHINode *PN) {
    double Result = 0.0;
    if (!PN || PN->getNumIncomingValues() < 2)
      return Result;
    const Value *First = PN->getIncomingValue(0);
    for (unsigned I = 1; I < PN->getNumIncomingValues(); ++I)
      Result += CM.getSelectCost(First, PN->getIncomingValue(I), DL);
    return Result;
  };
  C.Selector += phiCost(TakePhi) + phiCost(TestPhi);
  for (const Instruction *I : Predicates)
    C.Selector += CM.getInstructionWeight(I, DL);
  for (const PHINode *PN : EntryPhis)
    C.Bridge += phiCost(PN);
  for (const PHINode *PN : BridgePhis)
    C.Bridge += phiCost(PN);
  // In a chain, Q's old branch pays for the new branch in J. P becomes
  // a one-way split. For a switch, two distinct targets become one.
  // Use the retained-skip credit computed symmetrically with outerBranchCredit.
  C.Dispatch = DispatchCredit;
  return C;
}

unsigned TemporaryDispatchPair::netInstructionIncrease() const {
  return Gate ? Gate->size() + Predicates.size() +
                    (ChainJoin ? ChainJoin->size() : 0) -
                    (SecondDispatch && !ChainJoin ? 1 : 0)
              : 0;
}

} // namespace llvm
