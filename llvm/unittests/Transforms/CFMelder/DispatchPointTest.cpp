#include "DispatchPoint.h"
#include "DDGB2BMelder.h"
#include "RegionMelder.h"
#include "llvm/AsmParser/Parser.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "gtest/gtest.h"

namespace llvm {
namespace {

static std::unique_ptr<Module> parse(StringRef IR, LLVMContext &Ctx) {
  SMDiagnostic Error;
  return parseAssemblyString(IR, Error, Ctx);
}

TEST(DispatchPointTest, RecognizesOrdinaryTwoWayBranch) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c) {
    entry:
      br i1 %c, label %a, label %b
    a:
      br label %join
    b:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  SmallVector<DispatchPoint::Candidate, 4> Candidates;
  DP.candidates(Candidates);
  ASSERT_EQ(Candidates.size(), 1u);
  EXPECT_EQ(Candidates[0].Left, 0u);
  EXPECT_EQ(Candidates[0].Right, 1u);
}

TEST(DispatchPointTest, EmptyArmIsRetainedButNotCandidate) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c) {
    entry:
      br i1 %c, label %a, label %join
    a:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 2u);
  EXPECT_EQ(DP.Arms[1].Entry, DP.Join);
  SmallVector<DispatchPoint::Candidate, 4> Candidates;
  DP.candidates(Candidates);
  EXPECT_TRUE(Candidates.empty());
}

TEST(DispatchPointTest, RecognizesMultiBlockArm) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c) {
    entry:
      br i1 %c, label %a, label %b
    a:
      br label %a2
    a2:
      br label %join
    b:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 2u);
  EXPECT_EQ(DP.Arms[0].RegionBlocks.size(), 2u);
}

TEST(DispatchPointTest, TruncatesChainAtInnerJoin) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c1, i1 %c2) {
    entry:
      br i1 %c1, label %a, label %l2
    a:
      br label %join
    l2:
      br i1 %c2, label %b, label %c
    b:
      br label %j2
    c:
      br label %j2
    j2:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint Outer, Inner;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, Outer));
  ASSERT_EQ(Outer.Arms.size(), 2u);
  EXPECT_EQ(Outer.Arms[1].Entry->getName(), "l2");
  EXPECT_EQ(Outer.Join->getName(), "join");
  ASSERT_TRUE(DispatchPoint::recognizeAt(Outer.Arms[1].Entry, DT, PDT, Inner));
  ASSERT_EQ(Inner.Arms.size(), 2u);
  EXPECT_EQ(Inner.Join->getName(), "j2");
}

TEST(DispatchPointTest, AcceptsLoopInArm) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c, i32 %n) {
    entry:
      br i1 %c, label %loop, label %other
    loop:
      %i = phi i32 [ 0, %entry ], [ %next, %body ]
      %again = icmp slt i32 %i, %n
      br i1 %again, label %body, label %join
    body:
      %next = add i32 %i, 1
      br label %loop
    other:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 2u);
  EXPECT_EQ(DP.Arms[0].RegionBlocks.size(), 2u);
  SmallVector<DispatchPoint::Candidate, 4> Candidates;
  DP.candidates(Candidates);
  EXPECT_EQ(Candidates.size(), 1u);
}

TEST(DispatchPointTest, AcceptsSwitchNestedInArm) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c, i32 %x) {
    entry:
      br i1 %c, label %inner, label %other
    inner:
      switch i32 %x, label %def [i32 1, label %a i32 2, label %b]
    a:
      br label %join
    b:
      br label %join
    def:
      br label %join
    other:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint Outer, Inner;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, Outer));
  ASSERT_EQ(Outer.Arms.size(), 2u);
  EXPECT_EQ(Outer.Arms[0].RegionBlocks.size(), 4u);
  ASSERT_TRUE(DispatchPoint::recognizeAt(Outer.Arms[0].Entry, DT, PDT, Inner));
  EXPECT_EQ(Inner.K, DispatchPoint::Switch);
  EXPECT_EQ(Inner.Arms.size(), 3u);
}

TEST(DispatchPointTest, ChainKeepsConditionalLoadInDispatchBlock) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c1, i32* %p) {
    entry:
      br i1 %c1, label %a, label %l2
    a:
      br label %join
    l2:
      %x = load i32, i32* %p
      %c2 = icmp eq i32 %x, 0
      br i1 %c2, label %b, label %c
    b:
      br label %join
    c:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  EXPECT_EQ(DP.K, DispatchPoint::Chain);
  ASSERT_EQ(DP.DispatchBlocks.size(), 2u);
  EXPECT_EQ(DP.DispatchBlocks[1]->getName(), "l2");
  ASSERT_EQ(DP.Arms.size(), 3u);
  SmallVector<DispatchPoint::Candidate, 8> Candidates;
  DP.candidates(Candidates);
  ASSERT_EQ(Candidates.size(), 4u);
  EXPECT_EQ(Candidates[0].Left, 0u);
  EXPECT_EQ(Candidates[0].Right, 1u);
  EXPECT_EQ(Candidates[1].Left, 0u);
  EXPECT_EQ(Candidates[1].Right, 2u);
  EXPECT_EQ(Candidates[2].Left, 1u);
  EXPECT_EQ(Candidates[2].Right, 2u);
  EXPECT_EQ(Candidates[3].SubtreeBranch, &F.getEntryBlock());
}

TEST(DispatchPointTest, ChainPairsExitWithRemainingSubtree) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define i32 @f(i1 %exhausted, i32 %remaining, i32 %depth,
                   i32 %limit, i32* %state) {
    while.body:
      br i1 %exhausted, label %if.then46, label %if.else
    if.then46:
      %back = add i32 %depth, -1
      br label %join
    if.else:
      store i32 %remaining, i32* %state
      %empty = icmp eq i32 %remaining, 0
      br i1 %empty, label %if.else124, label %if.then64
    if.else124:
      %back2 = add i32 %depth, -1
      br label %join
    if.then64:
      %next = add i32 %depth, 1
      %at.limit = icmp eq i32 %next, %limit
      br i1 %at.limit, label %if.then67, label %if.else69
    if.then67:
      %back3 = add i32 %depth, -1
      br label %join
    if.else69:
      br label %join
    join:
      %result = phi i32 [ %back, %if.then46 ], [ %back2, %if.else124 ],
                        [ %back3, %if.then67 ], [ %next, %if.else69 ]
      ret i32 %result
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.DispatchBlocks.size(), 3u);
  ASSERT_EQ(DP.Arms.size(), 4u);

  SmallVector<DispatchPoint::Candidate, 8> Candidates;
  DP.candidates(Candidates);
  ASSERT_EQ(Candidates.size(), 6u);
  for (unsigned I = 0; I < 4; ++I)
    EXPECT_EQ(Candidates[I].SubtreeBranch, nullptr);
  BasicBlock *Outer = Candidates[4].SubtreeBranch;
  ASSERT_EQ(Outer, &F.getEntryBlock());
  EXPECT_EQ(Outer->getTerminator()->getSuccessor(0)->getName(), "if.then46");
  EXPECT_EQ(Outer->getTerminator()->getSuccessor(1)->getName(), "if.else");
  EXPECT_EQ(Candidates[5].SubtreeBranch, DP.DispatchBlocks[1]);
}

TEST(DispatchPointTest, ChainPairsAcrossAnEmptyFinalArm) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %p, i1 %q) {
    entry:
      br i1 %p, label %x, label %next
    next:
      br i1 %q, label %join, label %y
    x:
      br label %join
    y:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  BasicBlock *P = &F.getEntryBlock();
  auto *Q = cast<BranchInst>(P->getTerminator()->getSuccessor(1)
                                 ->getTerminator());
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  for (unsigned Side : {1u, 0u}) {
    DispatchPoint DP;
    ASSERT_TRUE(DispatchPoint::recognizeAt(P, DT, PDT, DP));
    ASSERT_EQ(DP.Arms.size(), 3u);
    EXPECT_EQ(DP.Arms[2 - Side].Entry, DP.Join);
    SmallVector<DispatchPoint::Candidate, 4> Candidates;
    DP.candidates(Candidates);
    ASSERT_EQ(Candidates.size(), 2u);
    EXPECT_EQ(Candidates[1].SubtreeBranch, P);
    EXPECT_EQ(Candidates[0].Left, 0u);
    EXPECT_EQ(Candidates[0].Right, 1 + Side);
    EXPECT_EQ(DP.Arms[Candidates[0].Right].Entry->getName(), "y");
    Q->swapSuccessors();
    DT.recalculate(F);
    PDT.recalculate(F);
  }
}

TEST(DispatchPointTest, SwitchHolesExcludeDefaultCandidate) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 1, label %a
        i32 5, label %a
        i32 6, label %b
      ]
    a:
      br label %join
    b:
      br label %join
    def:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  EXPECT_EQ(DP.Arms[0].Entry->getName(), "a");
  EXPECT_EQ(DP.Arms[1].Entry->getName(), "b");
  EXPECT_TRUE(DP.Arms[2].IsDefault);
  bool UseLeft = false;
  EXPECT_FALSE(DP.selectHull(0, 2, UseLeft));
  EXPECT_TRUE(DP.selectHull(1, 2, UseLeft));
  EXPECT_TRUE(UseLeft);
  SmallVector<DispatchPoint::Candidate, 8> Candidates;
  DP.candidates(Candidates);
  ASSERT_EQ(Candidates.size(), 2u);
  EXPECT_EQ(Candidates[0].Left, 0u);
  EXPECT_EQ(Candidates[0].Right, 1u);
  EXPECT_EQ(Candidates[1].Left, 1u);
  EXPECT_EQ(Candidates[1].Right, 2u);
}

TEST(DispatchPointTest, RejectsSwitchFallthrough) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i32 %x) {
    entry:
      switch i32 %x, label %def [i32 1, label %a i32 2, label %b]
    a:
      br label %b
    b:
      br label %join
    def:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  EXPECT_FALSE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
}

TEST(DispatchPointTest, RejectsInterleavedCaseValues) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 1, label %a
        i32 2, label %b
        i32 3, label %a
        i32 4, label %b
      ]
    a:
      br label %join
    b:
      br label %join
    def:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  bool UseLeft = false;
  EXPECT_FALSE(DP.selectHull(0, 1, UseLeft));
}

TEST(DispatchPointTest, CaseDirectedToDefaultIsInDefaultSet) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 1, label %a
        i32 2, label %def
        i32 3, label %a
      ]
    a:
      br label %join
    def:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  bool UseLeft = false;
  EXPECT_FALSE(DP.selectHull(0, 1, UseLeft));
}

TEST(DispatchPointTest, OrdersNegativeCasesAsSignedValues) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 1, label %positive
        i32 -2, label %negative
        i32 -1, label %negative
      ]
    positive:
      br label %join
    negative:
      br label %join
    def:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  EXPECT_EQ(DP.Arms[0].Entry->getName(), "negative");
  EXPECT_EQ(DP.Arms[1].Entry->getName(), "positive");
  bool UseLeft = false;
  EXPECT_TRUE(DP.selectHull(0, 1, UseLeft));
  EXPECT_TRUE(UseLeft);
}

TEST(DispatchPointTest, RejectsChainWithExtraDispatchPredecessor) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %gate, i1 %c1, i1 %c2) {
    entry:
      br i1 %gate, label %root, label %extra
    extra:
      br label %l2
    root:
      br i1 %c1, label %a, label %l2
    a:
      br label %join
    l2:
      br i1 %c2, label %b, label %c
    b:
      br label %join
    c:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  BasicBlock *Root = nullptr;
  for (BasicBlock &BB : F)
    if (BB.getName() == "root")
      Root = &BB;
  ASSERT_TRUE(Root);
  EXPECT_FALSE(DispatchPoint::recognizeAt(Root, DT, PDT, DP));
}

TEST(DispatchPointTest, HandlesFortyWaySwitch) {
  LLVMContext Ctx;
  std::string IR = "define void @f(i32 %x) {\nentry:\n"
                   "switch i32 %x, label %def [\n";
  for (unsigned I = 0; I < 40; ++I)
    IR += "i32 " + std::to_string(I) + ", label %a" +
          std::to_string(I) + "\n";
  IR += "]\n";
  for (unsigned I = 0; I < 40; ++I)
    IR += "a" + std::to_string(I) + ":\nbr label %join\n";
  IR += "def:\nbr label %join\njoin:\nret void\n}\n";
  auto M = parse(IR, Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  EXPECT_EQ(DP.Arms.size(), 41u);
  SmallVector<DispatchPoint::Candidate, 80> Candidates;
  DP.candidates(Candidates);
  EXPECT_EQ(Candidates.size(), 79u);
}

TEST(DispatchPointTest, FreshDivergenceReachesNewInnerMelder) {
  LLVMContext Ctx;
  auto *D = BasicBlock::Create(Ctx);
  DDGPassState State;
  State.markFreshDivergentBlock(D);
  DDGB2BMelder Inner(nullptr, nullptr, &State);
  EXPECT_TRUE(Inner.getFreshDivergentBBs().count(D));
  State.unmarkFreshDivergentBlock(D);
  DDGB2BMelder AfterRollback(nullptr, nullptr, &State);
  EXPECT_FALSE(AfterRollback.getFreshDivergentBBs().count(D));
  delete D;
}

TEST(DispatchPointTest, ChainFollowsMixedBranchDirections) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c0, i1 %c1, i1 %c2, i1 %c3) {
    entry:
      br i1 %c0, label %l1, label %a
    l1:
      br i1 %c1, label %b, label %l2
    l2:
      br i1 %c2, label %l3, label %a
    l3:
      br i1 %c3, label %c, label %d
    a:
      br label %join
    b:
      br label %join
    c:
      br label %join
    d:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.DispatchBlocks.size(), 4u);
  EXPECT_EQ(DP.DispatchBlocks[0]->getName(), "entry");
  EXPECT_EQ(DP.DispatchBlocks[1]->getName(), "l1");
  EXPECT_EQ(DP.DispatchBlocks[2]->getName(), "l2");
  EXPECT_EQ(DP.DispatchBlocks[3]->getName(), "l3");
  ASSERT_EQ(DP.Arms.size(), 4u);
  const char *Names[] = {"a", "b", "c", "d"};
  const unsigned Layers[] = {0, 1, 3, 3};
  const unsigned FirstEdges[] = {1, 0, 0, 1};
  for (unsigned I = 0; I < DP.Arms.size(); ++I) {
    const DispatchArm &Arm = DP.Arms[I];
    EXPECT_EQ(Arm.Entry->getName(), Names[I]);
    ASSERT_EQ(Arm.InEdges.size(), I == 0 ? 2u : 1u);
    EXPECT_EQ(Arm.InEdges[0].From, DP.DispatchBlocks[Layers[I]]);
    EXPECT_EQ(Arm.InEdges[0].SuccessorIndex, FirstEdges[I]);
  }
  EXPECT_EQ(DP.Arms[0].InEdges[1].From, DP.DispatchBlocks[2]);
  EXPECT_EQ(DP.Arms[0].InEdges[1].SuccessorIndex, 1u);
}

TEST(DispatchPointTest, ChainStopsAtTwoExtendableSuccessors) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c, i1 %a, i1 %b) {
    entry:
      br i1 %c, label %left, label %right
    left:
      br i1 %a, label %left.arm, label %join
    right:
      br i1 %b, label %right.arm, label %join
    left.arm:
      br label %join
    right.arm:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.DispatchBlocks.size(), 1u);
  ASSERT_EQ(DP.Arms.size(), 2u);
  EXPECT_EQ(DP.Arms[0].Entry->getName(), "left");
  EXPECT_EQ(DP.Arms[1].Entry->getName(), "right");
  for (unsigned I = 0; I < 2; ++I) {
    ASSERT_EQ(DP.Arms[I].InEdges.size(), 1u);
    EXPECT_EQ(DP.Arms[I].InEdges[0].From, DP.DispatchBlocks.front());
    EXPECT_EQ(DP.Arms[I].InEdges[0].SuccessorIndex, I);
  }
}

TEST(DispatchPointTest, ChainRecognizesRepeatedEntryWithoutPairingIt) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c0, i1 %c1) {
    entry:
      br i1 %c0, label %merged, label %l2
    l2:
      br i1 %c1, label %merged, label %c
    merged:
      br label %join
    c:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 2u);
  EXPECT_EQ(DP.Arms[0].Entry->getName(), "merged");
  EXPECT_EQ(DP.Arms[0].InEdges.size(), 2u);
  EXPECT_EQ(DP.Arms[1].Entry->getName(), "c");
  SmallVector<DispatchPoint::Candidate, 4> Candidates;
  DP.candidates(Candidates);
  EXPECT_TRUE(Candidates.empty());
}

TEST(DispatchPointTest, DivergenceStopsAtLeftArm) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %uniform, i1 %divergent) {
    entry:
      br i1 %uniform, label %a, label %l2
    l2:
      br i1 %divergent, label %b, label %c
    a:
      br label %join
    b:
      br label %join
    c:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  auto IsDivergent = [](const Value &V) { return V.getName() == "divergent"; };
  EXPECT_FALSE(DP.hasDivergentChainPrefix(0, IsDivergent));
  EXPECT_TRUE(DP.hasDivergentChainPrefix(1, IsDivergent));
}

TEST(DispatchPointTest, TemporaryGateMatchesExistingGateInLoop) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %p, i1 %q, i1 %r, i1 %again, i32 %v, i32* %out) {
    entry:
      br label %head
    head:
      br i1 %p, label %a.entry, label %l2
    l2:
      store i32 %v, i32* %out
      br i1 %q, label %b.entry, label %latch
    a.entry:
      br label %a
    a:
      br i1 %r, label %a.body, label %a.end
    a.body:
      store i32 %v, i32* %out
      br label %a.end
    a.end:
      br label %latch
    b.entry:
      br label %b
    b:
      br i1 %r, label %b.body, label %b.end
    b.body:
      store i32 %v, i32* %out
      br label %b.end
    b.end:
      br label %latch
    latch:
      br i1 %again, label %head, label %exit
    exit:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  LoopInfo LI(DT);
  BasicBlock *Head = F.getEntryBlock().getSingleSuccessor();
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(Head, DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  DDGPassState State;
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  BasicBlock *Gate = Pair.getGate();
  ASSERT_NE(LI.getLoopFor(Head), nullptr);
  EXPECT_EQ(LI.getLoopFor(Gate), LI.getLoopFor(Head));
  ASSERT_TRUE(Gate->getSinglePredecessor());
  EXPECT_EQ(LI.getLoopFor(Gate->getSinglePredecessor()), LI.getLoopFor(Head));
  EXPECT_FALSE(verifyFunction(F, &errs()));

  auto Existing = parse(R"(
    define void @f(i1 %p, i1 %q, i1 %r, i1 %again, i32 %v, i32* %out) {
    entry:
      br label %head
    head:
      br i1 %p, label %dispatch.join, label %l2
    l2:
      store i32 %v, i32* %out
      br label %dispatch.join
    a.entry:
      br label %a
    a:
      br i1 %r, label %a.body, label %a.end
    a.body:
      store i32 %v, i32* %out
      br label %a.end
    a.end:
      br label %latch
    b.entry:
      br label %b
    b:
      br i1 %r, label %b.body, label %b.end
    b.body:
      store i32 %v, i32* %out
      br label %b.end
    b.end:
      br label %latch
    dispatch.join:
      %tested = phi i1 [ true, %head ], [ %q, %l2 ]
      %take = phi i1 [ true, %head ], [ false, %l2 ]
      br i1 %tested, label %gate, label %latch
    gate:
      br i1 %take, label %a.entry, label %b.entry
    latch:
      br i1 %again, label %head, label %exit
    exit:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(Existing);
  Function &ExistingF = *Existing->getFunction("f");
  DominatorTree ExistingDT(ExistingF);
  PostDominatorTree ExistingPDT(ExistingF);
  LoopInfo ExistingLI(ExistingDT);
  BasicBlock *ExistingGate = ExistingF.getEntryBlock()
                                 .getSingleSuccessor()->getTerminator()
                                 ->getSuccessor(0)->getTerminator()->getSuccessor(0);
  DDGPassState ExistingState;
  ExistingState.markFreshDivergentBlock(ExistingGate);
  auto evaluate = [](BasicBlock *Block, DominatorTree &D,
                     PostDominatorTree &PD, LoopInfo &L, DDGPassState &State,
                     double &Gain) {
    RegionAnalyzer RA(Block, D, PD);
    RA.computeRegionMatch();
    RegionMelder RM(RA, nullptr, nullptr, &L, &State);
    RM.setAllowNegativeGain(true);
    return RA.hasAnyProfitableMatch() && RM.evaluateMergeGain(0, Gain);
  };
  double Gain, ExistingGain;
  ASSERT_TRUE(evaluate(Gate, DT, PDT, LI, State, Gain));
  ASSERT_TRUE(evaluate(ExistingGate, ExistingDT, ExistingPDT, ExistingLI,
                       ExistingState, ExistingGain));
  EXPECT_DOUBLE_EQ(Gain, ExistingGain);
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));

  BasicBlock *Second = DP.DispatchBlocks.back();
  ASSERT_TRUE(isa<StoreInst>(Second->front()));
  Second->front().eraseFromParent();
  Loop *L = LI.getLoopFor(Head);
  auto Before = L->getBlocksVector();
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  EXPECT_EQ(Pair.getGate()->getSinglePredecessor(), Head);
  EXPECT_FALSE(L->contains(Second));
  Pair.rollback();
  EXPECT_EQ(LI.getLoopFor(Second), L);
  EXPECT_EQ(L->getBlocksVector(), Before);
  EXPECT_FALSE(verifyFunction(F, &errs()));
}

TEST(DispatchPointTest, SpeculativeChainCombinesConditionsAndRestoresIR) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %p, i32 noundef %v, i32* %out) {
    entry:
      br i1 %p, label %a, label %q, !prof !0
    q:
      %cmp = icmp eq i32 %v, 3
      br i1 %cmp, label %b, label %c
    a:
      store i32 %v, i32* %out
      br label %exit
    b:
      store i32 %v, i32* %out
      br label %exit
    c:
      %rest = phi i32 [ %v, %q ]
      store i32 %rest, i32* %out
      br label %exit
    exit:
      ret void
    }
    !0 = !{!"branch_weights", i32 1, i32 2}
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  LoopInfo LI(DT);
  DispatchPoint DP;
  BasicBlock *P = &F.getEntryBlock();
  ASSERT_TRUE(DispatchPoint::recognizeAt(P, DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  ASSERT_EQ(DP.DispatchBlocks.size(), 2u);
  BasicBlock *Q = DP.DispatchBlocks.back();
  auto print = [&]() {
    std::string IR;
    raw_string_ostream OS(IR);
    M->print(OS, nullptr, /*ShouldPreserveUseListOrder=*/true);
    return OS.str();
  };
  std::string Before = print();
  DDGPassState State;
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  BasicBlock *Gate = Pair.getGate();
  EXPECT_EQ(Gate->getSinglePredecessor(), P);
  EXPECT_FALSE(Q->getParent());
  auto *Combined = dyn_cast<BinaryOperator>(
      cast<BranchInst>(P->getTerminator())->getCondition());
  ASSERT_TRUE(Combined);
  EXPECT_EQ(Combined->getOpcode(), Instruction::Or);
  EXPECT_EQ(Combined->getOperand(0), F.getArg(0));
  auto *Cmp = dyn_cast<ICmpInst>(Combined->getOperand(1));
  ASSERT_TRUE(Cmp);
  EXPECT_EQ(Cmp->getParent(), P);
  EXPECT_EQ(cast<BranchInst>(Gate->getTerminator())->getCondition(),
            F.getArg(0));
  EXPECT_EQ(DP.Arms.back().Entry->getSinglePredecessor(), P);
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));
  EXPECT_EQ(print(), Before);

  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  Gate = Pair.getGate();
  RegionAnalyzer RA(Gate, DT, PDT);
  RA.computeRegionMatch();
  ASSERT_TRUE(RA.hasAnyProfitableMatch());
  RegionMelder RM(RA, nullptr, nullptr, &LI, &State);
  RM.setAllowNegativeGain(true);
  ASSERT_TRUE(RM.merge(0));
  Pair.releaseAfterCommit();
  DT.recalculate(F);
  PDT.recalculate(F);
  DispatchPoint Remaining;
  ASSERT_TRUE(DispatchPoint::recognizeAt(P, DT, PDT, Remaining));
  EXPECT_EQ(Remaining.reusableBranch(0, 1), P);
  EXPECT_FALSE(verifyFunction(F, &errs()));
}

TEST(DispatchPointTest, SpeculativeChainMasksPoisonOnBypass) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %p, i32 %v) {
    entry:
      br i1 %p, label %a, label %q
    q:
      %cmp = icmp eq i32 %v, 3
      br i1 %cmp, label %b, label %c
    a:
      br label %exit
    b:
      br label %exit
    c:
      br label %exit
    exit:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  LoopInfo LI(DT);
  DispatchPoint DP;
  BasicBlock *P = &F.getEntryBlock();
  ASSERT_TRUE(DispatchPoint::recognizeAt(P, DT, PDT, DP));
  TemporaryDispatchPair Pair(DT, PDT, LI, nullptr);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, false));
  auto *Condition = cast<BranchInst>(P->getTerminator())->getCondition();
  auto *LogicalOr = dyn_cast<SelectInst>(Condition);
  ASSERT_TRUE(LogicalOr);
  EXPECT_EQ(LogicalOr->getCondition(), F.getArg(0));
  EXPECT_TRUE(cast<ConstantInt>(LogicalOr->getTrueValue())->isOne());
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));
}

TEST(DispatchPointTest, TemporaryGateBridgesAndRestoresIRExactly) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define i32 @f(i1 %c1, i1 %c2, i32 %n, i32* %in, i32* %out) {
    entry:
      br i1 %c1, label %a, label %l2
    a:
      store i32 %n, i32* %out
      br label %join
    l2:
      %x = load i32, i32* %in
      br i1 %c2, label %b, label %c
    b:
      %y = add i32 %x, 2
      store i32 %y, i32* %out
      br label %join
    c:
      %z = phi i32 [ %x, %l2 ]
      br label %join
    join:
      %r = phi i32 [ 0, %a ], [ %x, %b ], [ %z, %c ]
      ret i32 %r
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  std::string Before;
  raw_string_ostream BeforeOS(Before);
  M->print(BeforeOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  BeforeOS.flush();
  DDGPassState State;
  LoopInfo LI(DT);
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  ASSERT_TRUE(Pair.getGate());
  EXPECT_TRUE(State.FreshDivergentBBs.count(Pair.getGate()));
  BasicBlock *L2 = nullptr;
  for (BasicBlock &BB : F)
    if (BB.getName() == "l2")
      L2 = &BB;
  ASSERT_TRUE(L2);
  BasicBlock *Gate = Pair.getGate();
  BasicBlock *ChainJoin = Gate->getSinglePredecessor();
  ASSERT_TRUE(ChainJoin);
  EXPECT_EQ(L2->getSingleSuccessor(), ChainJoin);
  EXPECT_EQ(PDT.getNode(&F.getEntryBlock())->getIDom()->getBlock(), ChainJoin);
  auto *JBranch = cast<BranchInst>(ChainJoin->getTerminator());
  auto *Test = cast<PHINode>(JBranch->getCondition());
  EXPECT_TRUE(cast<ConstantInt>(
      Test->getIncomingValueForBlock(&F.getEntryBlock()))->isOne());
  EXPECT_EQ(Test->getIncomingValueForBlock(L2)->getName(), "c2");
  auto *Select = cast<PHINode>(cast<BranchInst>(Gate->getTerminator())
                                  ->getCondition());
  EXPECT_TRUE(cast<ConstantInt>(
      Select->getIncomingValueForBlock(&F.getEntryBlock()))->isOne());
  EXPECT_TRUE(cast<ConstantInt>(Select->getIncomingValueForBlock(L2))->isZero());
  PHINode &RestPhi = *JBranch->getSuccessor(1)->phis().begin();
  EXPECT_EQ(RestPhi.getIncomingBlock(0), ChainJoin);
  bool FoundBridge = false;
  for (PHINode &PN : ChainJoin->phis()) {
    if (!PN.getType()->isIntegerTy(32))
      continue;
    FoundBridge = true;
    EXPECT_EQ(RestPhi.getIncomingValue(0), &PN);
    EXPECT_EQ(PN.getIncomingValueForBlock(L2)->getName(), "x");
    auto *Filler = dyn_cast<ConstantInt>(
        PN.getIncomingValueForBlock(&F.getEntryBlock()));
    ASSERT_TRUE(Filler);
    EXPECT_TRUE(Filler->isZero());
  }
  EXPECT_TRUE(FoundBridge);
  DispatchPoint Head;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, Head));
  SmallVector<DispatchPoint::Candidate, 4> Candidates;
  Head.candidates(Candidates);
  EXPECT_TRUE(Candidates.empty());
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_TRUE(State.FreshDivergentBBs.empty());
  EXPECT_FALSE(verifyFunction(F, &errs()));
  std::string After;
  raw_string_ostream AfterOS(After);
  M->print(AfterOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  AfterOS.flush();
  EXPECT_EQ(Before, After);

  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  Gate = Pair.getGate();
  ChainJoin = Gate->getSinglePredecessor();
  RegionAnalyzer RA(Gate, DT, PDT);
  RA.computeRegionMatch();
  ASSERT_TRUE(RA.hasAnyProfitableMatch());
  RegionMelder RM(RA, nullptr, nullptr, &LI, &State);
  RM.setAllowNegativeGain(true);
  ASSERT_TRUE(RM.merge(0));
  Pair.releaseAfterCommit();
  ASSERT_FALSE(verifyFunction(F, &errs()));
  DT.recalculate(F);
  PDT.recalculate(F);
  DispatchPoint Remaining;
  ASSERT_TRUE(DispatchPoint::recognizeAt(ChainJoin, DT, PDT, Remaining));
  EXPECT_EQ(Remaining.reusableBranch(0, 1), ChainJoin);
}

TEST(DispatchPointTest, StructuredChainCascade) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %p, i1 %q, i1 %r, i1 %s, i32* %out,
                   i32 %v) {
    entry:
      br i1 %p, label %a.arm, label %next
    next:
      store i32 %v, i32* %out
      br i1 %q, label %third, label %b.arm
    third:
      store i32 %v, i32* %out
      br i1 %r, label %c.arm, label %last
    last:
      store i32 %v, i32* %out
      br i1 %s, label %d.arm, label %e.arm
    a.arm:
      store i32 %v, i32* %out
      br label %exit
    b.arm:
      store i32 %v, i32* %out
      br label %exit
    c.arm:
      store i32 %v, i32* %out
      br label %exit
    d.arm:
      store i32 %v, i32* %out
      br label %exit
    e.arm:
      store i32 %v, i32* %out
      br label %exit
    exit:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  LoopInfo LI(DT);
  DDGPassState State;
  BasicBlock *Root = &F.getEntryBlock();
  for (unsigned I = 0; I < 3; ++I) {
    DispatchPoint DP;
    ASSERT_TRUE(DispatchPoint::recognizeAt(Root, DT, PDT, DP));
    ASSERT_EQ(DP.Arms.size(), 5u - I);
    TemporaryDispatchPair Pair(DT, PDT, LI, &State);
    ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
    BasicBlock *Gate = Pair.getGate();
    BasicBlock *Next = Gate->getSinglePredecessor();
    ASSERT_TRUE(Next);
    RegionAnalyzer RA(Gate, DT, PDT);
    RA.computeRegionMatch();
    ASSERT_TRUE(RA.hasAnyProfitableMatch());
    RegionMelder RM(RA, nullptr, nullptr, &LI, &State);
    RM.setAllowNegativeGain(true);
    ASSERT_TRUE(RM.merge(0));
    Pair.releaseAfterCommit();
    // Fold the unconditional edge left by the melder, as the driver does.
    ASSERT_TRUE(Gate->getSingleSuccessor());
    ASSERT_TRUE(MergeBlockIntoPredecessor(Gate->getSingleSuccessor()));
    ASSERT_FALSE(verifyFunction(F, &errs()));
    DT.recalculate(F);
    PDT.recalculate(F);
    LI.releaseMemory();
    LI.analyze(DT);
    EXPECT_EQ(PDT.getNode(Root)->getIDom()->getBlock(), Next);
    Root = Next;
  }
  DispatchPoint Tail;
  ASSERT_TRUE(DispatchPoint::recognizeAt(Root, DT, PDT, Tail));
  ASSERT_EQ(Tail.Arms.size(), 2u);
  EXPECT_EQ(Tail.reusableBranch(0, 1), Root);
  for (BasicBlock &BB : F) {
    unsigned DispatchPreds = 0;
    for (BasicBlock *Pred : predecessors(&BB))
      if (auto *Branch = dyn_cast<BranchInst>(Pred->getTerminator()))
        DispatchPreds += Branch->isConditional();
    EXPECT_LE(DispatchPreds, 1u);
  }
}

TEST(DispatchPointTest, TemporarySwitchGateRestoresDuplicateEdgesAndPhis) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define i32 @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 1, label %a
        i32 5, label %a
        i32 6, label %b
      ]
    a:
      %av = phi i32 [ 10, %entry ], [ 10, %entry ]
      br label %join
    b:
      %bv = phi i32 [ 20, %entry ]
      br label %join
    def:
      br label %join
    join:
      %r = phi i32 [ %av, %a ], [ %bv, %b ], [ 0, %def ]
      ret i32 %r
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  ASSERT_FALSE(verifyFunction(F, &errs()));
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  std::string Before;
  raw_string_ostream BeforeOS(Before);
  M->print(BeforeOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  BeforeOS.flush();
  DDGPassState State;
  LoopInfo LI(DT);
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));
  std::string After;
  raw_string_ostream AfterOS(After);
  M->print(AfterOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  AfterOS.flush();
  EXPECT_EQ(Before, After);
}

TEST(DispatchPointTest, TemporarySwitchSelectorUsesSignedNegativeHull) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define i32 @f(i32 %x) {
    entry:
      switch i32 %x, label %def [
        i32 -5, label %a
        i32 -3, label %a
        i32 1, label %b
      ]
    a:
      br label %join
    b:
      br label %join
    def:
      br label %join
    join:
      %r = phi i32 [ 1, %a ], [ 2, %b ], [ 0, %def ]
      ret i32 %r
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  DDGPassState State;
  LoopInfo LI(DT);
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  std::string IR;
  raw_string_ostream OS(IR);
  F.print(OS);
  OS.flush();
  EXPECT_NE(IR.find("sub i32 %x, -5"), std::string::npos);
  EXPECT_NE(IR.find("icmp ule i32"), std::string::npos);
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));
}

TEST(DispatchPointTest, TemporaryGatePreservesLoopHeaderBackedgePhi) {
  LLVMContext Ctx;
  auto M = parse(R"(
    define void @f(i1 %c1, i1 %c2, i32 %n) {
    entry:
      br i1 %c1, label %a, label %l2
    a:
      br label %join
    l2:
      br i1 %c2, label %loop, label %c
    loop:
      %i = phi i32 [ 0, %l2 ], [ %next, %body ]
      %again = icmp slt i32 %i, %n
      br i1 %again, label %body, label %join
    body:
      %next = add i32 %i, 1
      br label %loop
    c:
      br label %join
    join:
      ret void
    }
  )", Ctx);
  ASSERT_TRUE(M);
  Function &F = *M->getFunction("f");
  ASSERT_FALSE(verifyFunction(F, &errs()));
  DominatorTree DT(F);
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), DT, PDT, DP));
  ASSERT_EQ(DP.Arms.size(), 3u);
  std::string Before;
  raw_string_ostream BeforeOS(Before);
  M->print(BeforeOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  BeforeOS.flush();
  DDGPassState State;
  LoopInfo LI(DT);
  TemporaryDispatchPair Pair(DT, PDT, LI, &State);
  ASSERT_TRUE(Pair.prepare(DP, 0, 1, true));
  EXPECT_FALSE(verifyFunction(F, &errs()));
  Pair.rollback();
  EXPECT_FALSE(verifyFunction(F, &errs()));
  std::string After;
  raw_string_ostream AfterOS(After);
  M->print(AfterOS, nullptr, /*ShouldPreserveUseListOrder=*/true);
  AfterOS.flush();
  EXPECT_EQ(Before, After);
}

} // namespace
} // namespace llvm
