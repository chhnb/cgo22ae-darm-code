#include "DispatchPoint.h"
#include "CFMelderUtils.h"
#include "DARMCostModel.h"
#include "DDGB2BMelder.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/PostDominators.h"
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
                                DispatchPoint &Out, bool TwoWayOnly) {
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

  // The G1 mode exposes precisely the locations accepted by the v6 driver.
  // RegionAnalyzer applies its own region checks after this location filter.
  if (TwoWayOnly) {
    if (!Utils::isValidMergeLocation(*BB, PDT))
      return false;
    auto *BI = cast<BranchInst>(BB->getTerminator());
    Out.K = Chain;
    Out.DispatchBlocks.push_back(BB);
    for (unsigned I = 0; I < 2; ++I) {
      DispatchArm Arm;
      Arm.Entry = BI->getSuccessor(I);
      Arm.InEdges.push_back({BB, I});
      Out.Arms.push_back(std::move(Arm));
    }
    return true;
  }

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

void DispatchPoint::candidates(SmallVectorImpl<Candidate> &Out) const {
  Out.clear();
  if (K == Chain) {
    for (unsigned I = 1; I < Arms.size(); ++I)
      if (Arms[I - 1].Entry != Join && Arms[I].Entry != Join)
        Out.push_back({I - 1, I});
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
  Edges.clear();
  OriginalTargets.clear();
  Phis.clear();
  UseOrders.clear();
  EntryPhis.clear();
  BridgePhis.clear();
  TakePhi = nullptr;
  const DispatchArm &L = DP.Arms[Left], &R = DP.Arms[Right];
  if (L.Entry == DP.Join || R.Entry == DP.Join)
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

  // A bridge may replace existing uses. Save their order before adding any
  // selector or PHI operands to the same definitions.
  for (BasicBlock *Block : DP.DispatchBlocks)
    for (Instruction &I : *Block)
      if (!I.use_empty() && !I.isTerminator())
        rememberUseOrder(&I);

  Gate = BasicBlock::Create(Ctx, "", F, DP.Join);
  if (Loop *Lp = LI.getLoopFor(DP.DispatchBlocks.front()))
    Lp->addBasicBlockToLoop(Gate, LI);
  auto *Take = PHINode::Create(Type::getInt1Ty(Ctx), Edges.size(), "", Gate);
  TakePhi = Take;
  BranchInst::Create(L.Entry, R.Entry, Take, Gate);
  DenseMap<BasicBlock *, Value *> Selectors;
  for (unsigned I = 0; I < Edges.size(); ++I) {
    BasicBlock *P = Edges[I].From;
    Value *Sel = Selectors.lookup(P);
    if (!Sel) {
      bool HasLeft = false, HasRight = false;
      for (unsigned J = 0; J < Edges.size(); ++J)
        if (Edges[J].From == P) {
          HasLeft |= OriginalTargets[J] == L.Entry;
          HasRight |= OriginalTargets[J] == R.Entry;
        }
      if (!HasRight)
        Sel = ConstantInt::getTrue(Ctx);
      else if (!HasLeft)
        Sel = ConstantInt::getFalse(Ctx);
      else if (auto *BI = dyn_cast<BranchInst>(P->getTerminator())) {
        if (BI->getSuccessor(0) == L.Entry)
          Sel = BI->getCondition();
        else {
          IRBuilder<> B(BI);
          Sel = B.CreateNot(BI->getCondition());
          if (auto *Inst = dyn_cast<Instruction>(Sel))
            Predicates.push_back(Inst);
        }
      } else {
        auto *SI = cast<SwitchInst>(P->getTerminator());
        const DispatchArm &HullArm = UseLeftHull ? L : R;
        auto Bounds = std::minmax_element(HullArm.Values.begin(),
                                          HullArm.Values.end(), signedLess);
        const APInt &Lo = (*Bounds.first)->getValue();
        const APInt &Hi = (*Bounds.second)->getValue();
        IRBuilder<> B(SI);
        Value *Offset = B.CreateSub(
            SI->getCondition(), ConstantInt::get(SI->getCondition()->getType(), Lo));
        Value *InHull = B.CreateICmpULE(
            Offset, ConstantInt::get(SI->getCondition()->getType(), Hi - Lo));
        if (auto *Inst = dyn_cast<Instruction>(Offset))
          Predicates.push_back(Inst);
        if (auto *Inst = dyn_cast<Instruction>(InHull))
          Predicates.push_back(Inst);
        Sel = UseLeftHull ? InHull : B.CreateNot(InHull);
        if (Sel != InHull)
          if (auto *Inst = dyn_cast<Instruction>(Sel))
            Predicates.push_back(Inst);
      }
      Selectors[P] = Sel;
    }
    Take->addIncoming(Sel, P);
  }

  for (unsigned I = 0; I < Edges.size(); ++I)
    Edges[I].From->getTerminator()->setSuccessor(Edges[I].SuccessorIndex,
                                                Gate);
  for (PhiState &S : Phis) {
    auto *Moved = PHINode::Create(S.Phi->getType(), Edges.size(), "",
                                  Gate->getTerminator());
    EntryPhis.push_back(Moved);
    for (unsigned I = 0; I < Edges.size(); ++I) {
      Value *V = UndefValue::get(S.Phi->getType());
      // A predecessor may have switch edges to both arms. LLVM requires all
      // PHI entries from that predecessor to agree, including the entries on
      // edges where this arm is not taken and the value will not be read.
      for (unsigned J = 0; J < S.Incoming.size(); ++J)
        if (S.Moved[J] && S.Incoming[J].second == Edges[I].From) {
          V = S.Incoming[J].first;
          break;
        }
      Moved->addIncoming(V, Edges[I].From);
    }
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
  DT.recalculate(*F);
  PDT.recalculate(*F);

  SmallPtrSet<BasicBlock *, 16> RegionBlocks;
  for (BasicBlock *BB : L.RegionBlocks)
    RegionBlocks.insert(BB);
  for (BasicBlock *BB : R.RegionBlocks)
    RegionBlocks.insert(BB);
  for (BasicBlock *P : DP.DispatchBlocks) {
    if (DT.dominates(P, Gate))
      continue;
    for (Instruction &Def : *P) {
      if (Def.isTerminator() || Def.getType()->isVoidTy() ||
          Def.getType()->isTokenTy())
        continue;
      SmallVector<Use *, 8> ArmUses;
      for (Use &U : Def.uses())
        if (auto *UI = dyn_cast<Instruction>(U.getUser()))
          if (!DT.dominates(&Def, U) &&
              (RegionBlocks.count(UI->getParent()) ||
               (UI->getParent() == DP.Join && isa<PHINode>(UI) &&
                RegionBlocks.count(
                    cast<PHINode>(UI)->getIncomingBlock(U.getOperandNo())))))
            ArmUses.push_back(&U);
      if (ArmUses.empty())
        continue;
      auto *Bridge = PHINode::Create(Def.getType(), Edges.size(), "",
                                     Gate->getTerminator());
      BridgePhis.push_back(Bridge);
      Value *Filler = (Def.getType()->isIntOrIntVectorTy() ||
                       Def.getType()->isFPOrFPVectorTy() ||
                       Def.getType()->isPointerTy())
                          ? static_cast<Value *>(Constant::getNullValue(
                                Def.getType()))
                          : static_cast<Value *>(UndefValue::get(Def.getType()));
      for (const DispatchEdge &E : Edges)
        Bridge->addIncoming(DT.dominates(P, E.From) ? &Def : Filler,
                            E.From);
      for (Use *U : ArmUses) {
        RewrittenUses.push_back({U, &Def});
        U->set(Bridge);
      }
    }
  }
  if (IsDivergent && PassState) {
    PassState->markFreshDivergentBlock(Gate);
    MarkedDivergent = true;
  }
  return true;
}

void TemporaryDispatchPair::rollback() {
  if (!Gate)
    return;
  Function *F = Gate->getParent();
  for (auto &R : RewrittenUses)
    R.first->set(R.second);
  RewrittenUses.clear();
  for (unsigned I = 0; I < Edges.size(); ++I)
    Edges[I].From->getTerminator()->setSuccessor(Edges[I].SuccessorIndex,
                                                OriginalTargets[I]);
  for (PhiState &S : Phis) {
    while (S.Phi->getNumIncomingValues())
      S.Phi->removeIncomingValue(S.Phi->getNumIncomingValues() - 1, false);
    for (const auto &Incoming : S.Incoming)
      S.Phi->addIncoming(Incoming.first, Incoming.second);
  }
  if (MarkedDivergent)
    PassState->unmarkFreshDivergentBlock(Gate);
  LI.removeBlock(Gate);
  Gate->dropAllReferences();
  Gate->eraseFromParent();
  Gate = nullptr;
  for (auto It = Predicates.rbegin(); It != Predicates.rend(); ++It)
    (*It)->eraseFromParent();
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
  Predicates.clear();
  Edges.clear();
  OriginalTargets.clear();
  Phis.clear();
  UseOrders.clear();
  TakePhi = nullptr;
  EntryPhis.clear();
  BridgePhis.clear();
  MarkedDivergent = false;
  DT.recalculate(*F);
  PDT.recalculate(*F);
}

void TemporaryDispatchPair::releaseAfterCommit() {
  if (MarkedDivergent)
    PassState->unmarkFreshDivergentBlock(Gate);
  Gate = nullptr;
  MarkedDivergent = false;
  Edges.clear();
  OriginalTargets.clear();
  Phis.clear();
  UseOrders.clear();
  Predicates.clear();
  RewrittenUses.clear();
  TakePhi = nullptr;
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
  C.Selector += phiCost(TakePhi);
  for (const Instruction *I : Predicates)
    C.Selector += CM.getInstructionWeight(I, DL);
  for (const PHINode *PN : EntryPhis)
    C.Bridge += phiCost(PN);
  for (const PHINode *PN : BridgePhis)
    C.Bridge += phiCost(PN);
  SmallPtrSet<BasicBlock *, 8> Seen;
  for (const DispatchEdge &E : Edges) {
    if (!Seen.insert(E.From).second)
      continue;
    auto *BI = dyn_cast<BranchInst>(E.From->getTerminator());
    if (BI && BI->isConditional() && BI->getSuccessor(0) == Gate &&
        BI->getSuccessor(1) == Gate)
      C.Dispatch += CM.CostSplit2Way;
    // As in v6, each distinct switch arm counts as one dispatch branch.
    // Redirecting the pair to Gate replaces two targets with one.
    if (isa<SwitchInst>(E.From->getTerminator()))
      C.Dispatch += CM.CostSplit2Way;
  }
  return C;
}

unsigned TemporaryDispatchPair::createdInstructionCount() const {
  return Gate ? Gate->size() + Predicates.size() : 0;
}

} // namespace llvm
