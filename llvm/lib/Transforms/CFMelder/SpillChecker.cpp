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
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InlineAsm.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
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

static Optional<LlcAsmMetrics> parseMetricsFromAsm(StringRef Asm,
                                                   StringRef FnName) {
  // Parse AMDGPU HSA metadata:
  //   .amdhsa_private_segment_fixed_size <N> / ; ScratchSize: <N>
  //   .amdhsa_next_free_vgpr <N>             / ; NumVgprs: <N>
  //   .amdhsa_next_free_sgpr <N>             / ; NumSgprs: <N>
  //   .amdhsa_group_segment_fixed_size <N>   / ; LDSSize: <N>
  bool Found = false;
  LlcAsmMetrics M;

  SmallVector<StringRef, 0> Lines;
  Asm.split(Lines, '\n');
  for (StringRef Line : Lines) {
    StringRef Trimmed = Line.trim();
    uint64_t Val = 0;
    if (Trimmed.consume_front(".amdhsa_private_segment_fixed_size")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val)) {
        M.ScratchBytes = std::max(M.ScratchBytes, Val);
        Found = true;
      }
    } else if (Trimmed.contains("ScratchSize:")) {
      size_t Pos = Trimmed.find("ScratchSize:");
      StringRef Rest = Trimmed.substr(Pos + 12).trim();
      if (!Rest.getAsInteger(10, Val)) {
        M.ScratchBytes = std::max(M.ScratchBytes, Val);
        Found = true;
      }
    } else if (Trimmed.consume_front(".amdhsa_next_free_vgpr")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val))
        M.NumVGPRs = std::max<unsigned>(M.NumVGPRs, static_cast<unsigned>(Val));
    } else if (Trimmed.contains("NumVgprs:")) {
      size_t Pos = Trimmed.find("NumVgprs:");
      StringRef Rest = Trimmed.substr(Pos + 9).trim();
      if (!Rest.getAsInteger(10, Val))
        M.NumVGPRs = std::max<unsigned>(M.NumVGPRs, static_cast<unsigned>(Val));
    } else if (Trimmed.consume_front(".amdhsa_next_free_sgpr")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val))
        M.NumSGPRs = std::max<unsigned>(M.NumSGPRs, static_cast<unsigned>(Val));
    } else if (Trimmed.contains("NumSgprs:")) {
      size_t Pos = Trimmed.find("NumSgprs:");
      StringRef Rest = Trimmed.substr(Pos + 9).trim();
      if (!Rest.getAsInteger(10, Val))
        M.NumSGPRs = std::max<unsigned>(M.NumSGPRs, static_cast<unsigned>(Val));
    } else if (Trimmed.consume_front(".amdhsa_group_segment_fixed_size")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val))
        M.StaticLDSBytes =
            std::max<unsigned>(M.StaticLDSBytes, static_cast<unsigned>(Val));
    } else if (Trimmed.contains("LDSSize:")) {
      size_t Pos = Trimmed.find("LDSSize:");
      StringRef Rest = Trimmed.substr(Pos + 8).trim();
      if (!Rest.getAsInteger(10, Val))
        M.StaticLDSBytes =
            std::max<unsigned>(M.StaticLDSBytes, static_cast<unsigned>(Val));
    }
  }
  (void)FnName;
  if (!Found)
    return None;
  return M;
}

static unsigned parseWorkgroupSize(const Function &F) {
  if (F.hasFnAttribute("amdgpu-flat-work-group-size")) {
    StringRef S = F.getFnAttribute("amdgpu-flat-work-group-size").getValueAsString();
    // Format: "min,max" (e.g. "256,256" or "1,256" or "64,1024")
    auto Pair = S.split(',');
    unsigned MinWG = 0, MaxWG = 0;
    bool HasMin = !Pair.first.trim().getAsInteger(10, MinWG);
    bool HasMax = !Pair.second.trim().getAsInteger(10, MaxWG);
    if (HasMin && HasMax) {
      if (MinWG == MaxWG && MinWG > 0)
        return std::min(1024u, MinWG);
      // When only a broad upper bound like "1,1024" is present, use 256 as the
      // standard 4-wave workgroup size unless max < 256.
      if (MaxWG > 0 && MaxWG < 256)
        return MaxWG;
      return 256u;
    }
    if (HasMax && MaxWG > 0)
      return std::min(1024u, MaxWG);
  }
  return 256u;
}

static bool functionHasBarrier(const Function &F) {
  for (const BasicBlock &BB : F) {
    for (const Instruction &I : BB) {
      if (const auto *CI = dyn_cast<CallInst>(&I)) {
        if (const Function *Callee = CI->getCalledFunction()) {
          StringRef Name = Callee->getName();
          if (Name.contains("amdgcn.s.barrier") || Name == "llvm.amdgcn.s.barrier")
            return true;
        }
      }
    }
  }
  return false;
}

double SpillChecker::computeGFX906Occupancy(unsigned NumVGPRs, unsigned NumSGPRs,
                                            unsigned StaticLDSBytes,
                                            unsigned WGSize, bool HasBarrier) {
  // 1. VGPR occupancy limit (gfx906: 256 VGPRs/SIMD, alloc granularity 4)
  unsigned WV = 1;
  if (NumVGPRs <= 24)
    WV = 10;
  else if (NumVGPRs <= 28)
    WV = 9;
  else if (NumVGPRs <= 32)
    WV = 8;
  else if (NumVGPRs <= 36)
    WV = 7;
  else if (NumVGPRs <= 40)
    WV = 6;
  else if (NumVGPRs <= 48)
    WV = 5;
  else if (NumVGPRs <= 64)
    WV = 4;
  else if (NumVGPRs <= 84)
    WV = 3;
  else if (NumVGPRs <= 128)
    WV = 2;
  else
    WV = 1;

  // 2. SGPR occupancy limit (gfx906: 800 SGPRs/SIMD, alloc granularity 16)
  unsigned SGPRAlloc = std::max(16u, ((std::max(1u, NumSGPRs) + 15u) / 16u) * 16u);
  unsigned WS = std::min(10u, 800u / SGPRAlloc);

  // 3. Workgroup / LDS / Barrier slot limit (64 KB LDS/CU; 16 WGs/CU or 8 with barrier)
  unsigned WavesPerWG = std::max(1u, (WGSize + 63u) / 64u);
  unsigned MaxWGsHW = HasBarrier ? 8u : 16u;
  unsigned MaxWGsLDS = 40u;
  if (StaticLDSBytes > 0) {
    unsigned LDSAlloc = ((StaticLDSBytes + 255u) / 256u) * 256u;
    MaxWGsLDS = std::max(1u, 65536u / LDSAlloc);
  }
  unsigned MaxWGs = std::min(MaxWGsHW, MaxWGsLDS);
  double WL = std::min(10.0, static_cast<double>(MaxWGs * WavesPerWG) / 4.0);

  // 4. Verified gfx906 (60 CUs = 4 SEs x 15 CUs/SE) whole-GPU SE SPI wave cap:
  //    512 concurrent waves/SE = 2048 waves / 240 SIMDs = 8.5333 waves/SIMD.
  constexpr double GFX906WholeGPUCap = 2048.0 / 240.0;
  double Occ = std::min({static_cast<double>(WV), static_cast<double>(WS), WL,
                         GFX906WholeGPUCap});
  return std::max(1.0, Occ);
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

  LlcAsmMetrics BaseM;
  auto Base = measureScratchSpill(F, F.getName(), &BaseM);
  if (!Base.hasValue())
    return false;

  Stats.BaselineSpill = *Base;
  Stats.BaselineVGPR = BaseM.NumVGPRs;
  Stats.BaselineSGPR = BaseM.NumSGPRs;
  Stats.BaselineStaticLDS = BaseM.StaticLDSBytes;
  Stats.BaselineWGSize = parseWorkgroupSize(F);
  Stats.BaselineHasBarrier = functionHasBarrier(F);
  Stats.BaselineOccupancy = computeGFX906Occupancy(
      Stats.BaselineVGPR, Stats.BaselineSGPR, Stats.BaselineStaticLDS,
      Stats.BaselineWGSize, Stats.BaselineHasBarrier);
  Active = true;
  return true;
}

Optional<uint64_t> SpillChecker::measureScratchSpill(Function &F,
                                                     StringRef LogicalFnName,
                                                     LlcAsmMetrics *OutMetrics) {
  const Module *M = F.getParent();
  if (!M || LlcBin.empty())
    return None;

  auto T0 = std::chrono::steady_clock::now();

  // Clone a minimal module containing F and any non-kernel device helper
  // definitions (so device helpers inline normally without triggering a fake
  // 16 KB AMDGPU ABI call frame).
  ValueToValueMapTy VMap;
  std::unique_ptr<Module> SingleMod = CloneModule(
      *M, VMap, [&](const GlobalValue *GV) {
        if (const auto *Fn = dyn_cast<Function>(GV)) {
          if (Fn == &F)
            return true;
          return !Fn->isDeclaration() &&
                 Fn->getCallingConv() != CallingConv::AMDGPU_KERNEL;
        }
        return true;
      });
  if (!SingleMod)
    return None;

  // When ROCm device bitcode (ocml.bc / ockl.bc) is not linked in the sandbox,
  // unresolved @__ocml_* / @__ockl_* declarations force AMDGPU's ABI calling
  // convention (16 KB scratch stack + callee-saved VGPR inflation). Synthesize
  // alwaysinline opaque inline-asm stubs inside SingleMod ONLY so register
  // allocation and occupancy match inlined device-library codegen.
  if (BitcodeDir.empty()) {
    LLVMContext &Ctx = SingleMod->getContext();
    for (Function &Decl : *SingleMod) {
      if (!Decl.isDeclaration() || Decl.use_empty())
        continue;
      StringRef Name = Decl.getName();
      if (!Name.startswith("__ocml_") && !Name.startswith("__ockl_"))
        continue;
      Type *RetTy = Decl.getReturnType();
      if (!RetTy || (!RetTy->isIntegerTy() && !RetTy->isFloatingPointTy()))
        continue;
      bool ArgsOk = true;
      for (Argument &Arg : Decl.args()) {
        Type *ATy = Arg.getType();
        if (!ATy->isIntegerTy() && !ATy->isFloatingPointTy()) {
          ArgsOk = false;
          break;
        }
      }
      if (!ArgsOk)
        continue;
      Decl.setLinkage(GlobalValue::InternalLinkage);
      Decl.addFnAttr(Attribute::AlwaysInline);
      Decl.addFnAttr(Attribute::NoUnwind);
      Decl.removeFnAttr(Attribute::NoInline);
      BasicBlock *Entry = BasicBlock::Create(Ctx, "entry", &Decl);
      IRBuilder<> B(Entry);
      std::string Cons = "=v";
      SmallVector<Value *, 4> AsmArgs;
      SmallVector<Type *, 4> AsmArgTys;
      for (Argument &Arg : Decl.args()) {
        Cons += ",v";
        AsmArgs.push_back(&Arg);
        AsmArgTys.push_back(Arg.getType());
      }
      FunctionType *AsmFT = FunctionType::get(RetTy, AsmArgTys, false);
      InlineAsm *IA = InlineAsm::get(AsmFT, "", Cons, /*hasSideEffects=*/false);
      Value *Res = B.CreateCall(IA, AsmArgs);
      B.CreateRet(Res);
    }
  }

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
    if (OutMetrics)
      *OutMetrics = It->second;
    return It->second.ScratchBytes;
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

  auto Parsed = parseMetricsFromAsm((*BufOrErr)->getBuffer(), EffName);
  if (Parsed.hasValue()) {
    IRHashCache[H] = *Parsed;
    if (OutMetrics)
      *OutMetrics = *Parsed;
    return Parsed->ScratchBytes;
  }
  return None;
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
