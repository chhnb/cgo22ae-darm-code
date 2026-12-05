#include "DispatchPoint.h"
#include "llvm/AsmParser/Parser.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/SourceMgr.h"
#include "gtest/gtest.h"

namespace llvm {
namespace {

static std::unique_ptr<Module> parse(StringRef IR, LLVMContext &Ctx) {
  SMDiagnostic Error;
  return parseAssemblyString(IR, Error, Ctx);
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
  EXPECT_EQ(DP.K, DispatchPoint::Chain);
  ASSERT_EQ(DP.DispatchBlocks.size(), 2u);
  EXPECT_EQ(DP.DispatchBlocks[1]->getName(), "l2");
  ASSERT_EQ(DP.Arms.size(), 3u);
  SmallVector<DispatchPoint::Candidate, 8> Candidates;
  DP.candidates(Candidates);
  ASSERT_EQ(Candidates.size(), 2u);
  EXPECT_EQ(Candidates[0].Left, 0u);
  EXPECT_EQ(Candidates[1].Right, 2u);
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  EXPECT_FALSE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  BasicBlock *Root = nullptr;
  for (BasicBlock &BB : F)
    if (BB.getName() == "root")
      Root = &BB;
  ASSERT_TRUE(Root);
  EXPECT_FALSE(DispatchPoint::recognizeAt(Root, PDT, DP));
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
  PostDominatorTree PDT(F);
  DispatchPoint DP;
  ASSERT_TRUE(DispatchPoint::recognizeAt(&F.getEntryBlock(), PDT, DP));
  EXPECT_EQ(DP.Arms.size(), 41u);
  SmallVector<DispatchPoint::Candidate, 80> Candidates;
  DP.candidates(Candidates);
  EXPECT_EQ(Candidates.size(), 79u);
}

} // namespace
} // namespace llvm
