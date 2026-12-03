//===- SpillChecker.cpp - Sandbox llc Scratch-Spill Constraint ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SpillChecker.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Triple.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include <chrono>
#include <cstdlib>

using namespace llvm;

static cl::opt<bool> EnableSpillCheck(
    "darm-spill-check", cl::init(true), cl::Hidden,
    cl::desc("Reject any CFMelder merge plan that introduces or increases "
             "AMDGPU scratch spill bytes when compiled with llc -O3"));

static cl::opt<bool> AuditSpillCheck(
    "darm-audit-spill", cl::init(false), cl::Hidden,
    cl::desc("Emit AUDIT_SPILL lines reporting baseline spill, llc calls, "
             "rejected plans, and compile-time overhead per function"));

static cl::opt<std::string> SpillLlcPath(
    "darm-spill-llc", cl::init(""), cl::Hidden,
    cl::desc("Path to llc binary for sandbox spill constraint (auto-detected "
             "next to opt if empty)"));

static cl::opt<std::string> SpillOptPath(
    "darm-spill-opt", cl::init(""), cl::Hidden,
    cl::desc("Path to opt binary for pre-llc -O3 in sandbox spill constraint "
             "(auto-detected next to current opt if empty)"));

static cl::opt<std::string> SpillTargetCPU(
    "darm-spill-mcpu", cl::init(""), cl::Hidden,
    cl::desc("Target GPU architecture for sandbox llc (default: from function "
             "attribute or gfx906)"));

static cl::opt<std::string> SpillBitcodeDir(
    "darm-spill-bitcode-dir", cl::init(""), cl::Hidden,
    cl::desc("Optional ROCm amdgcn/bitcode directory for llvm-link before "
             "opt -O3 + llc in sandbox spill constraint"));

bool SpillChecker::isEnabledByFlag() { return EnableSpillCheck; }
bool SpillChecker::isAuditEnabledByFlag() { return AuditSpillCheck; }

static uint64_t fnv1a64(StringRef Data) {
  uint64_t H = 14695981039346656037ULL;
  for (unsigned char C : Data) {
    H ^= C;
    H *= 1099511628211ULL;
  }
  return H;
}

static std::string findSiblingTool(StringRef Name) {
  static int Anchor = 0;
  std::string Self = sys::fs::getMainExecutable("opt", (void *)&Anchor);
  if (!Self.empty()) {
    SmallString<256> Dir(Self);
    sys::path::remove_filename(Dir);
    sys::path::append(Dir, Name);
    if (sys::fs::can_execute(Dir))
      return std::string(Dir.str());
  }
  if (auto Found = sys::findProgramByName(Name))
    return *Found;
  return "";
}

void SpillChecker::resolveTools(const Function &F) {
  const Module *M = F.getParent();
  TargetTriple = M ? M->getTargetTriple() : "";
  if (TargetTriple.empty())
    TargetTriple = "amdgcn-amd-amdhsa";

  if (!SpillTargetCPU.empty()) {
    TargetCPU = SpillTargetCPU;
  } else if (F.hasFnAttribute("target-cpu")) {
    TargetCPU = std::string(F.getFnAttribute("target-cpu").getValueAsString());
  } else {
    TargetCPU = "gfx906";
  }

  OptBin = !SpillOptPath.empty() ? std::string(SpillOptPath)
                                 : findSiblingTool("opt");
  LlcBin = !SpillLlcPath.empty() ? std::string(SpillLlcPath)
                                 : findSiblingTool("llc");
  BitcodeDir = SpillBitcodeDir;
  if (!BitcodeDir.empty()) {
    SmallString<256> LinkPath(LlcBin);
    sys::path::remove_filename(LinkPath);
    sys::path::append(LinkPath, "llvm-link");
    if (sys::fs::can_execute(LinkPath))
      LlvmLinkBin = std::string(LinkPath.str());
    else
      LlvmLinkBin = findSiblingTool("llvm-link");
  }
}

static Optional<uint64_t> parseScratchSizeFromAsm(StringRef Asm,
                                                  StringRef FnName) {
  // Parse AMDGPU HSA metadata:
  //   .amdhsa_private_segment_fixed_size <N>
  //   ; ScratchSize: <N>
  // In a single-function module, only the target kernel/function has a body;
  // taking the max over emitted metadata entries is exact and resilient to
  // mangling/formatting variations across LLVM 12..18.
  bool Found = false;
  uint64_t MaxSpill = 0;

  SmallVector<StringRef, 0> Lines;
  Asm.split(Lines, '\n');
  for (StringRef Line : Lines) {
    StringRef Trimmed = Line.trim();
    uint64_t Val = 0;
    if (Trimmed.consume_front(".amdhsa_private_segment_fixed_size")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val)) {
        MaxSpill = std::max(MaxSpill, Val);
        Found = true;
      }
    } else if (Trimmed.contains("ScratchSize:")) {
      size_t Pos = Trimmed.find("ScratchSize:");
      StringRef Rest = Trimmed.substr(Pos + 12).trim();
      if (!Rest.getAsInteger(10, Val)) {
        MaxSpill = std::max(MaxSpill, Val);
        Found = true;
      }
    }
  }
  (void)FnName;
  if (!Found)
    return None;
  return MaxSpill;
}

bool SpillChecker::initForFunction(Function &F) {
  Active = false;
  Stats = SpillCheckStats{};
  IRHashCache.clear();

  if (!EnableSpillCheck || F.isDeclaration())
    return false;
  const Module *M = F.getParent();
  if (!M || !Triple(M->getTargetTriple()).isAMDGPU())
    return false;

  resolveTools(F);
  if (LlcBin.empty())
    return false;

  auto Base = measureScratchSpill(F, F.getName());
  if (!Base.hasValue())
    return false;

  Stats.BaselineSpill = *Base;
  Active = true;
  return true;
}

Optional<uint64_t> SpillChecker::measureScratchSpill(Function &F,
                                                     StringRef LogicalFnName) {
  const Module *M = F.getParent();
  if (!M || LlcBin.empty())
    return None;

  auto T0 = std::chrono::steady_clock::now();

  // Clone a minimal single-function module containing only F's definition.
  ValueToValueMapTy VMap;
  std::unique_ptr<Module> SingleMod = CloneModule(
      *M, VMap, [&](const GlobalValue *GV) {
        if (const auto *Fn = dyn_cast<Function>(GV))
          return Fn == &F;
        return true;
      });
  if (!SingleMod)
    return None;

  StringRef EffName = LogicalFnName.empty() ? F.getName() : LogicalFnName;
  if (auto *ClonedFn = dyn_cast_or_null<Function>(VMap.lookup(&F))) {
    if (!LogicalFnName.empty() && ClonedFn->getName() != LogicalFnName) {
      if (Function *Existing = SingleMod->getFunction(LogicalFnName)) {
        if (Existing != ClonedFn)
          Existing->setName(LogicalFnName + ".orig_decl");
      }
      ClonedFn->setName(LogicalFnName);
    }
  }

  std::string IRBuf;
  {
    raw_string_ostream OS(IRBuf);
    SingleMod->print(OS, nullptr);
  }
  uint64_t H = fnv1a64(IRBuf);
  auto It = IRHashCache.find(H);
  if (It != IRHashCache.end()) {
    ++Stats.CacheHits;
    return It->second;
  }

  ++Stats.Calls;

  // Create unique temp files in system temp dir (safe under concurrency).
  SmallString<128> TmpDir;
  sys::path::system_temp_directory(/*erasedOnReboot=*/true, TmpDir);
  auto makeTempModel = [&](StringRef Pat) {
    SmallString<160> P(TmpDir);
    sys::path::append(P, Pat);
    return P;
  };
  SmallString<160> InPath, LinkedPath, O3Path, AsmPath, ErrPath;
  int InFD = -1;
  if (sys::fs::createTemporaryFile("darm_spill_in", "ll", InFD, InPath))
    return None;
  {
    raw_fd_ostream OS(InFD, /*shouldClose=*/true);
    OS << IRBuf;
  }
  sys::fs::createUniquePath(makeTempModel("darm_spill_o3-%%%%%%.bc"), O3Path,
                            false);
  sys::fs::createUniquePath(makeTempModel("darm_spill_asm-%%%%%%.s"), AsmPath,
                            false);
  sys::fs::createUniquePath(makeTempModel("darm_spill_err-%%%%%%.log"), ErrPath,
                            false);

  auto Cleanup = [&]() {
    sys::fs::remove(InPath);
    if (!LinkedPath.empty())
      sys::fs::remove(LinkedPath);
    sys::fs::remove(O3Path);
    sys::fs::remove(AsmPath);
    sys::fs::remove(ErrPath);
  };

  Optional<StringRef> Redirects[3] = {None, StringRef(ErrPath),
                                      StringRef(ErrPath)};

  std::string CurInput = std::string(InPath.str());

  // Optional llvm-link with ROCm device bitcode libraries.
  if (!BitcodeDir.empty() && !LlvmLinkBin.empty()) {
    sys::fs::createUniquePath(makeTempModel("darm_spill_link-%%%%%%.bc"),
                              LinkedPath, false);
    {
      SmallVector<std::string, 16> LinkStorage;
      LinkStorage.push_back(LlvmLinkBin);
      LinkStorage.push_back(CurInput);
      static const char *const BCLibs[] = {
          "ocml.bc",
          "ockl.bc",
          "oclc_daz_opt_off.bc",
          "oclc_correctly_rounded_sqrt_on.bc",
          "oclc_finite_only_off.bc",
          "oclc_unsafe_math_off.bc",
          "oclc_wavefrontsize64_on.bc",
          "oclc_isa_version_906.bc",
      };
      for (const char *Lib : BCLibs) {
        SmallString<256> LP(BitcodeDir);
        sys::path::append(LP, Lib);
        if (sys::fs::exists(LP)) {
          LinkStorage.push_back("-only-needed");
          LinkStorage.push_back(std::string(LP.str()));
        }
      }
      LinkStorage.push_back("-o");
      LinkStorage.push_back(std::string(LinkedPath.str()));
      SmallVector<StringRef, 16> LinkArgs;
      for (const auto &S : LinkStorage)
        LinkArgs.push_back(S);
      if (sys::ExecuteAndWait(LlvmLinkBin, LinkArgs, None, Redirects) == 0)
        CurInput = std::string(LinkedPath.str());
    }
  }

  std::string TripleArg = "-mtriple=" + TargetTriple;
  std::string CpuArg = "-mcpu=" + TargetCPU;

  // Run opt -O3 before llc (matching the final GPU compilation pipeline).
  if (!OptBin.empty()) {
    SmallVector<StringRef, 10> OptArgs = {OptBin, "-O3", TripleArg, CpuArg,
                                          CurInput, "-o", O3Path};
    if (sys::ExecuteAndWait(OptBin, OptArgs, None, Redirects) == 0)
      CurInput = std::string(O3Path.str());
  }

  SmallVector<StringRef, 10> LlcArgs = {LlcBin, TripleArg, CpuArg, "-O3",
                                        CurInput, "-o", AsmPath};
  int RC = sys::ExecuteAndWait(LlcBin, LlcArgs, None, Redirects);
  auto T1 = std::chrono::steady_clock::now();
  Stats.TotalMs +=
      std::chrono::duration<double, std::milli>(T1 - T0).count();

  if (RC != 0) {
    Cleanup();
    return None;
  }

  auto BufOrErr = MemoryBuffer::getFile(AsmPath);
  Cleanup();
  if (!BufOrErr)
    return None;

  auto Parsed = parseScratchSizeFromAsm((*BufOrErr)->getBuffer(), EffName);
  if (Parsed.hasValue())
    IRHashCache[H] = *Parsed;
  return Parsed;
}

bool SpillChecker::isFeasible(Function &F, StringRef LogicalFnName,
                              uint64_t *OutSpill) {
  if (!Active)
    return true;
  auto Spill = measureScratchSpill(F, LogicalFnName);
  if (!Spill.hasValue())
    return true;
  if (OutSpill)
    *OutSpill = *Spill;
  if (*Spill < Stats.BaselineSpill)
    recordMonotonicityViolation(1);
  return *Spill <= Stats.BaselineSpill;
}
