//===- DARMProfile.cpp - Wavefront Execution Profile Loader -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "DARMProfile.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <memory>

using namespace llvm;

namespace {

cl::opt<std::string> OptDARMProfilePath(
    "darm-profile", cl::init(""), cl::Hidden,
    cl::desc("Path to U2 wavefront execution profile JSON file"));

cl::opt<double> OptDARMDefaultDivProb(
    "darm-default-div-prob", cl::init(1.0), cl::Hidden,
    cl::desc("Uniform default branch divergence probability p in [0, 1] used "
             "when -darm-profile is not provided (1.0 = always divergent)"));

cl::opt<bool> OptDARMAuditProfile(
    "darm-audit-profile", cl::init(false), cl::Hidden,
    cl::desc("Log loaded DARM wavefront profile statistics to stderr"));

struct ParsedFnProfile {
  std::map<std::string, double> BBCounts;
  std::map<std::string, DARMBranchProf> Branches;
  std::map<std::pair<std::string, std::string>, double> Joints;
};

struct ParsedFileProfile {
  bool Valid = false;
  std::map<std::string, ParsedFnProfile> Functions;
};

// Simple in-process cache keyed by file path so multi-function modules parse
// the JSON profile only once.
std::map<std::string, std::shared_ptr<ParsedFileProfile>> &getProfileCache() {
  static std::map<std::string, std::shared_ptr<ParsedFileProfile>> Cache;
  return Cache;
}

std::shared_ptr<ParsedFileProfile> loadProfileFile(StringRef Path) {
  std::string Key = Path.str();
  auto &Cache = getProfileCache();
  auto It = Cache.find(Key);
  if (It != Cache.end())
    return It->second;

  auto Res = std::make_shared<ParsedFileProfile>();
  auto BufOrErr = MemoryBuffer::getFile(Path);
  if (!BufOrErr) {
    errs() << "DARMProfile warning: failed to open '" << Path
           << "': " << BufOrErr.getError().message() << "\n";
    Cache[Key] = Res;
    return Res;
  }

  Expected<json::Value> RootOrErr = json::parse(BufOrErr.get()->getBuffer());
  if (!RootOrErr) {
    errs() << "DARMProfile warning: JSON parse error in '" << Path
           << "': " << toString(RootOrErr.takeError()) << "\n";
    Cache[Key] = Res;
    return Res;
  }

  const json::Object *RootObj = RootOrErr->getAsObject();
  if (!RootObj) {
    Cache[Key] = Res;
    return Res;
  }
  const json::Object *FuncsObj = RootObj->getObject("functions");
  if (!FuncsObj) {
    Cache[Key] = Res;
    return Res;
  }

  for (const auto &FEntry : *FuncsObj) {
    StringRef FnName = FEntry.first;
    const json::Object *FObj = FEntry.second.getAsObject();
    if (!FObj)
      continue;
    ParsedFnProfile FP;
    if (const json::Object *BBs = FObj->getObject("bb_counts")) {
      for (const auto &E : *BBs) {
        if (auto V = E.second.getAsNumber())
          FP.BBCounts[E.first.str()] = std::max(0.0, *V);
      }
    }
    if (const json::Object *Brs = FObj->getObject("branches")) {
      for (const auto &E : *Brs) {
        const json::Object *BO = E.second.getAsObject();
        if (!BO)
          continue;
        DARMBranchProf BP;
        if (auto V = BO->getNumber("only_T"))
          BP.OnlyT = std::max(0.0, *V);
        if (auto V = BO->getNumber("only_F"))
          BP.OnlyF = std::max(0.0, *V);
        if (auto V = BO->getNumber("both"))
          BP.Both = std::max(0.0, *V);
        FP.Branches[E.first.str()] = BP;
      }
    }
    if (const json::Object *Js = FObj->getObject("joints")) {
      for (const auto &E : *Js) {
        StringRef PairStr = E.first;
        auto Split = PairStr.split('|');
        if (Split.first.empty() || Split.second.empty())
          continue;
        if (auto V = E.second.getAsNumber()) {
          std::string K1 = Split.first.str();
          std::string K2 = Split.second.str();
          if (K2 < K1)
            std::swap(K1, K2);
          FP.Joints[{K1, K2}] = std::max(0.0, *V);
        }
      }
    }
    Res->Functions[FnName.str()] = std::move(FP);
  }
  Res->Valid = true;
  Cache[Key] = Res;
  return Res;
}

} // namespace

bool llvm::hasDARMProfilePath() { return !OptDARMProfilePath.empty(); }

double llvm::getDARMDefaultDivProb() {
  return std::min(1.0, std::max(0.0, static_cast<double>(OptDARMDefaultDivProb)));
}

bool llvm::isDARMProfileAuditEnabled() { return OptDARMAuditProfile; }

std::string DARMProfileInfo::getStableBBKey(const BasicBlock &BB,
                                            unsigned BBIndex) {
  if (!BB.getName().empty())
    return BB.getName().str();
  return "#" + std::to_string(BBIndex);
}

bool DARMProfileInfo::loadForFunction(const Function &F) {
  if (OptDARMProfilePath.empty())
    return false;
  return loadForFunctionFromFile(F, OptDARMProfilePath);
}

bool DARMProfileInfo::loadForFunctionFromFile(const Function &F,
                                              StringRef Path) {
  Loaded = false;
  BBCounts.clear();
  BranchCounts.clear();
  JointCounts.clear();

  auto Parsed = loadProfileFile(Path);
  if (!Parsed || !Parsed->Valid)
    return false;

  auto FIt = Parsed->Functions.find(F.getName().str());
  if (FIt == Parsed->Functions.end())
    return false;

  const ParsedFnProfile &FP = FIt->second;
  std::map<std::string, const BasicBlock *> KeyToBB;
  unsigned Idx = 0;
  for (const BasicBlock &BB : F) {
    std::string Key = getStableBBKey(BB, Idx++);
    KeyToBB[Key] = &BB;
    auto BIt = FP.BBCounts.find(Key);
    if (BIt != FP.BBCounts.end())
      BBCounts[&BB] = BIt->second;
    auto BrIt = FP.Branches.find(Key);
    if (BrIt != FP.Branches.end())
      BranchCounts[&BB] = BrIt->second;
  }

  for (const auto &JE : FP.Joints) {
    auto It1 = KeyToBB.find(JE.first.first);
    auto It2 = KeyToBB.find(JE.first.second);
    if (It1 != KeyToBB.end() && It2 != KeyToBB.end()) {
      JointCounts[canonPair(It1->second, It2->second)] = JE.second;
    }
  }

  Loaded = true;
  if (OptDARMAuditProfile) {
    errs() << "DARM_PROFILE fn=" << F.getName() << " bbs=" << BBCounts.size()
           << "/" << Idx << " branches=" << BranchCounts.size()
           << " joints=" << JointCounts.size() << "\n";
  }
  return true;
}

double DARMProfileInfo::getBBCount(const BasicBlock *BB,
                                   double Fallback) const {
  if (!BB)
    return Fallback;
  auto It = BBCounts.find(BB);
  if (It != BBCounts.end())
    return It->second;
  return Fallback;
}

bool DARMProfileInfo::getBranchProf(const BasicBlock *DivBB,
                                    DARMBranchProf &Out) const {
  if (!DivBB)
    return false;
  auto It = BranchCounts.find(DivBB);
  if (It == BranchCounts.end())
    return false;
  Out = It->second;
  return true;
}

bool DARMProfileInfo::getJointCount(const BasicBlock *L, const BasicBlock *R,
                                    double &Out) const {
  if (!L || !R)
    return false;
  auto It = JointCounts.find(canonPair(L, R));
  if (It == JointCounts.end())
    return false;
  Out = It->second;
  return true;
}

std::pair<double, double>
DARMProfileInfo::getOuterBranchCounts(const BasicBlock *DivBB) const {
  if (!Loaded) {
    double P = getDARMDefaultDivProb();
    return {1.0, P};
  }
  DARMBranchProf BP;
  if (getBranchProf(DivBB, BP))
    return {BP.total(), BP.Both};
  double N = getBBCount(DivBB, 0.0);
  return {N, N};
}

DARMPairCounts DARMProfileInfo::getPairCounts(const BasicBlock *DivBB,
                                              const BasicBlock *L,
                                              const BasicBlock *R, bool IsB2B,
                                              unsigned NestedDepthL,
                                              unsigned NestedDepthR) const {
  if (!Loaded) {
    double P = getDARMDefaultDivProb();
    double ArmP = 0.5 * (1.0 + P);
    double RL = std::pow(ArmP, static_cast<double>(NestedDepthL));
    double RR = std::pow(ArmP, static_cast<double>(NestedDepthR));
    return DARMPairCounts::fromDefaultProb(P, RL, RR);
  }

  DARMPairCounts C;
  C.HasProfile = true;

  DARMBranchProf BP;
  bool HasBr = getBranchProf(DivBB, BP);
  if (HasBr) {
    C.NBr = BP.total();
    C.NBrBoth = BP.Both;
  } else {
    C.NBr = getBBCount(DivBB, 0.0);
    C.NBrBoth = C.NBr;
  }

  C.NL = getBBCount(L, HasBr && IsB2B ? BP.nL() : 0.0);
  C.NR = getBBCount(R, HasBr && IsB2B ? BP.nR() : 0.0);

  double Joint = 0.0;
  if (getJointCount(L, R, Joint)) {
    C.NBoth = Joint;
  } else if (IsB2B && HasBr) {
    C.NBoth = BP.Both;
  } else if (C.NBr > 0.0 && HasBr) {
    // Fallback for cascaded/synthetic pairs whose exact joint wasn't directly
    // profiled: scale by outer branch divergence fraction, bounded by min(NL, NR).
    double OuterPBoth = BP.Both / C.NBr;
    C.NBoth = std::min({C.NL, C.NR, OuterPBoth * std::min(C.NL, C.NR)});
  } else {
    C.NBoth = std::min(C.NL, C.NR);
  }

  C.NBoth = std::max(0.0, std::min({C.NBoth, C.NL, C.NR}));
  C.NMerged = std::max(0.0, C.NL + C.NR - C.NBoth);
  return C;
}

DARMProfileInfo
DARMProfileInfo::cloneViaVMap(const ValueToValueMapTy &VMap) const {
  DARMProfileInfo Out;
  Out.Loaded = Loaded;
  if (!Loaded)
    return Out;

  auto mapBB = [&](const BasicBlock *BB) -> const BasicBlock * {
    auto It = VMap.find(BB);
    if (It == VMap.end())
      return nullptr;
    return dyn_cast_or_null<BasicBlock>(static_cast<Value *>(It->second));
  };

  for (const auto &E : BBCounts) {
    if (const BasicBlock *NewBB = mapBB(E.first))
      Out.BBCounts[NewBB] = E.second;
  }
  for (const auto &E : BranchCounts) {
    if (const BasicBlock *NewBB = mapBB(E.first))
      Out.BranchCounts[NewBB] = E.second;
  }
  for (const auto &E : JointCounts) {
    const BasicBlock *N1 = mapBB(E.first.first);
    const BasicBlock *N2 = mapBB(E.first.second);
    if (N1 && N2)
      Out.JointCounts[canonPair(N1, N2)] = E.second;
  }
  return Out;
}

void DARMProfileInfo::recordMergedBlock(const BasicBlock *MergedBB,
                                        const BasicBlock *L,
                                        const BasicBlock *R, double NMerged) {
  if (!Loaded || !MergedBB)
    return;
  BBCounts[MergedBB] = std::max(0.0, NMerged);

  // Propagate joint counts with all other surviving blocks using inclusion bound
  // min(NMerged, n(X), n_both(L, X) + n_both(R, X)).
  SmallVector<std::pair<const BasicBlock *, double>, 32> Updates;
  for (const auto &BE : BBCounts) {
    const BasicBlock *X = BE.first;
    if (X == MergedBB || X == L || X == R)
      continue;
    double JL = 0.0, JR = 0.0;
    bool HL = getJointCount(L, X, JL);
    bool HR = getJointCount(R, X, JR);
    if (HL || HR) {
      double JNew = std::min({NMerged, BE.second, JL + JR});
      Updates.push_back({X, std::max(0.0, JNew)});
    }
  }
  for (const auto &U : Updates)
    JointCounts[canonPair(MergedBB, U.first)] = U.second;
}

void DARMProfileInfo::setBBCount(const BasicBlock *BB, double Count) {
  if (!Loaded || !BB)
    return;
  BBCounts[BB] = std::max(0.0, Count);
}

void DARMProfileInfo::copyBBProfile(const BasicBlock *Dst,
                                    const BasicBlock *Src) {
  if (!Loaded || !Dst || !Src || Dst == Src)
    return;
  auto BIt = BBCounts.find(Src);
  if (BIt != BBCounts.end())
    BBCounts[Dst] = BIt->second;
  auto BrIt = BranchCounts.find(Src);
  if (BrIt != BranchCounts.end())
    BranchCounts[Dst] = BrIt->second;
}
