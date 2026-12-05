#include "DispatchPoint.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Instructions.h"
#include <algorithm>

namespace llvm {
namespace {

// A region has one entry, no backedge, and no exit other than Join. In
// particular, a returning arm and a switch fall-through cannot be melded.
static bool collectRegion(BasicBlock *Entry, BasicBlock *Join,
                          SmallVectorImpl<BasicBlock *> &Blocks) {
  if (!Entry || Entry == Join || Entry->hasAddressTaken())
    return false;
  SmallPtrSet<BasicBlock *, 16> Seen;
  Blocks.clear();
  Seen.insert(Entry);
  Blocks.push_back(Entry);
  for (unsigned I = 0; I < Blocks.size(); ++I) {
    BasicBlock *BB = Blocks[I];
    if (BB->hasAddressTaken())
      return false;
    Instruction *Term = BB->getTerminator();
    if (!Term || !isa<BranchInst>(Term))
      return false;
    for (BasicBlock *Succ : successors(BB)) {
      if (Succ != Join && Seen.insert(Succ).second)
        Blocks.push_back(Succ);
    }
  }

  DenseMap<BasicBlock *, unsigned> InDegree;
  for (BasicBlock *BB : Blocks) {
    unsigned Degree = 0;
    for (BasicBlock *Pred : predecessors(BB)) {
      if (Seen.count(Pred))
        ++Degree;
      else if (BB != Entry)
        return false;
    }
    if (BB == Entry && Degree)
      return false;
    InDegree[BB] = Degree;
  }
  SmallVector<BasicBlock *, 8> Order;
  Order.push_back(Entry);
  for (unsigned I = 0; I < Order.size(); ++I) {
    for (BasicBlock *Succ : successors(Order[I])) {
      if (Succ == Join)
        continue;
      unsigned &Degree = InDegree[Succ];
      if (--Degree == 0)
        Order.push_back(Succ);
    }
  }
  if (Order.size() != Blocks.size())
    return false;
  Blocks.assign(Order.begin(), Order.end());
  return true;
}

static bool validArm(BasicBlock *Entry, BasicBlock *Join,
                     const SmallPtrSetImpl<BasicBlock *> &DispatchBlocks,
                     DispatchArm &Arm) {
  Arm.Entry = Entry;
  if (Entry == Join)
    return true;
  if (!collectRegion(Entry, Join, Arm.RegionBlocks))
    return false;
  for (BasicBlock *Pred : predecessors(Entry)) {
    if (!DispatchBlocks.count(Pred))
      return false;
  }
  return true;
}

static bool signedLess(ConstantInt *A, ConstantInt *B) {
  return A->getValue().slt(B->getValue());
}

static bool hullExcludes(const DispatchArm &A, const DispatchArm &B) {
  if (A.IsDefault || A.Values.empty())
    return false;
  auto Bounds = std::minmax_element(A.Values.begin(), A.Values.end(),
                                    signedLess);
  const APInt &Lo = (*Bounds.first)->getValue();
  const APInt &Hi = (*Bounds.second)->getValue();
  for (ConstantInt *V : B.Values) {
    const APInt &X = V->getValue();
    if (!X.slt(Lo) && !Hi.slt(X))
      return false;
  }
  return true;
}

static bool hullHasNoDefault(const DispatchPoint &DP,
                             const DispatchArm &A) {
  if (A.Values.empty())
    return false;
  auto Bounds = std::minmax_element(A.Values.begin(), A.Values.end(),
                                    signedLess);
  const APInt &Lo = (*Bounds.first)->getValue();
  const APInt &Hi = (*Bounds.second)->getValue();
  SmallVector<ConstantInt *, 16> Cases;
  for (const DispatchArm &Arm : DP.Arms)
    if (!Arm.IsDefault)
      Cases.append(Arm.Values.begin(), Arm.Values.end());
  std::sort(Cases.begin(), Cases.end(), signedLess);
  auto It = std::lower_bound(Cases.begin(), Cases.end(), *Bounds.first,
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

bool DispatchPoint::recognizeAt(BasicBlock *BB, PostDominatorTree &PDT,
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
        if (!validArm(Dest, Join, DispatchBlocks, Arm))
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
    std::stable_sort(Out.Arms.begin(), Out.Arms.end(),
                     [](const DispatchArm &A, const DispatchArm &B) {
                       if (A.IsDefault != B.IsDefault)
                         return !A.IsDefault;
                       auto MinA = std::min_element(A.Values.begin(),
                                                    A.Values.end(), signedLess);
                       auto MinB = std::min_element(B.Values.begin(),
                                                    B.Values.end(), signedLess);
                       return signedLess(*MinA, *MinB);
                     });
  } else if (auto *BI = dyn_cast<BranchInst>(BB->getTerminator())) {
    if (!BI->isConditional() || BI->getSuccessor(0) == BI->getSuccessor(1))
      return false;
    Out.K = Chain;
    BasicBlock *Cur = BB;
    SmallPtrSet<BasicBlock *, 8> DispatchBlocks;
    while (true) {
      if (!DispatchBlocks.insert(Cur).second)
        return false;
      auto *Branch = cast<BranchInst>(Cur->getTerminator());
      BasicBlock *Left = Branch->getSuccessor(0);
      BasicBlock *Right = Branch->getSuccessor(1);
      DispatchArm LeftArm;
      if (!validArm(Left, Join, DispatchBlocks, LeftArm))
        return false;
      LeftArm.InEdges.push_back({Cur, 0});
      Out.DispatchBlocks.push_back(Cur);
      Out.Arms.push_back(std::move(LeftArm));

      auto *Next = Right == Join ? nullptr
                                : dyn_cast<BranchInst>(Right->getTerminator());
      if (Right != Join && Right->getSinglePredecessor() == Cur && Next &&
          Next->isConditional() &&
          Next->getSuccessor(0) != Next->getSuccessor(1) &&
          !DispatchBlocks.count(Right)) {
        SmallPtrSet<BasicBlock *, 8> WithNext;
        WithNext.insert(Right);
        DispatchArm Probe;
        if (validArm(Next->getSuccessor(0), Join, WithNext, Probe)) {
          Cur = Right;
          continue;
        }
      }
      DispatchArm Last;
      if (!validArm(Right, Join, DispatchBlocks, Last))
        return false;
      Last.InEdges.push_back({Cur, 1});
      Out.Arms.push_back(std::move(Last));
      break;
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
      Left == Right)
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

} // namespace llvm
