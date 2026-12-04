//===- BaselineOccupancy.cpp - Baseline gfx906 Occupancy Probe ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "BaselineOccupancy.h"
#include "llvm/ADT/Optional.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Triple.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include <algorithm>
#include <chrono>
#include <string>

using namespace llvm;

static cl::opt<bool> AuditSpillCheck(
    "darm-audit-spill", cl::init(false), cl::Hidden,
    cl::desc("Emit baseline occupancy probe audit line to stderr"));

static cl::opt<std::string> OccLlcPath(
    "darm-occ-llc", cl::init(""), cl::Hidden,
    cl::desc("Path to llc binary for baseline occupancy measurement "
             "(auto-detected next to opt if empty)"));

static cl::opt<std::string> OccOptPath(
    "darm-occ-opt", cl::init(""), cl::Hidden,
    cl::desc("Path to opt binary for pre-llc -O3 in baseline occupancy "
             "measurement (auto-detected next to current opt if empty)"));

static cl::opt<std::string> OccTargetCPU(
    "darm-occ-mcpu", cl::init(""), cl::Hidden,
    cl::desc("Target GPU architecture for baseline occupancy llc "
             "(default: from function attribute or gfx906)"));

bool BaselineOccupancy::isAuditEnabledByFlag() { return AuditSpillCheck; }

namespace {

struct LlcAsmMetrics {
  unsigned NumVGPRs = 0;
  unsigned NumSGPRs = 0;
  unsigned StaticLDSBytes = 0;
};

std::string findSiblingTool(StringRef Name) {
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

Optional<LlcAsmMetrics> parseMetricsFromAsm(StringRef Asm) {
  bool Found = false;
  LlcAsmMetrics M;

  SmallVector<StringRef, 0> Lines;
  Asm.split(Lines, '\n');
  for (StringRef Line : Lines) {
    StringRef Trimmed = Line.trim();
    uint64_t Val = 0;
    if (Trimmed.consume_front(".amdhsa_private_segment_fixed_size") ||
        Trimmed.contains("ScratchSize:")) {
      Found = true;
    } else if (Trimmed.consume_front(".amdhsa_next_free_vgpr")) {
      Trimmed = Trimmed.trim();
      if (!Trimmed.getAsInteger(10, Val)) {
        M.NumVGPRs = std::max<unsigned>(M.NumVGPRs, static_cast<unsigned>(Val));
        Found = true;
      }
    } else if (Trimmed.contains("NumVgprs:")) {
      size_t Pos = Trimmed.find("NumVgprs:");
      StringRef Rest = Trimmed.substr(Pos + 9).trim();
      if (!Rest.getAsInteger(10, Val)) {
        M.NumVGPRs = std::max<unsigned>(M.NumVGPRs, static_cast<unsigned>(Val));
        Found = true;
      }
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
  if (!Found)
    return None;
  return M;
}

unsigned parseWorkgroupSize(const Function &F) {
  if (F.hasFnAttribute("amdgpu-flat-work-group-size")) {
    StringRef S =
        F.getFnAttribute("amdgpu-flat-work-group-size").getValueAsString();
    auto Pair = S.split(',');
    unsigned MinWG = 0, MaxWG = 0;
    bool HasMin = !Pair.first.trim().getAsInteger(10, MinWG);
    bool HasMax = !Pair.second.trim().getAsInteger(10, MaxWG);
    if (HasMin && HasMax) {
      if (MinWG == MaxWG && MinWG > 0)
        return std::min(1024u, MinWG);
      if (MaxWG > 0 && MaxWG < 256)
        return MaxWG;
      return 256u;
    }
    if (HasMax && MaxWG > 0)
      return std::min(1024u, MaxWG);
  }
  return 256u;
}

bool functionHasBarrier(const Function &F) {
  for (const BasicBlock &BB : F) {
    for (const Instruction &I : BB) {
      if (const auto *CI = dyn_cast<CallInst>(&I)) {
        if (const Function *Callee = CI->getCalledFunction()) {
          StringRef Name = Callee->getName();
          if (Name.contains("amdgcn.s.barrier") ||
              Name == "llvm.amdgcn.s.barrier")
            return true;
        }
      }
    }
  }
  return false;
}

} // namespace

double BaselineOccupancy::computeGFX906Occupancy(unsigned NumVGPRs,
                                                 unsigned NumSGPRs,
                                                 unsigned StaticLDSBytes,
                                                 unsigned WGSize,
                                                 bool HasBarrier) {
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
  unsigned SGPRAlloc =
      std::max(16u, ((std::max(1u, NumSGPRs) + 15u) / 16u) * 16u);
  unsigned WS = std::min(10u, 800u / SGPRAlloc);

  // 3. Workgroup / LDS / Barrier slot limit (64 KB LDS/CU; 16 WGs/CU or 8 with
  //    barrier)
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

BaselineOccupancyInfo BaselineOccupancy::measureForFunction(Function &F) {
  const Module *M = F.getParent();
  if (F.isDeclaration() || !M || !Triple(M->getTargetTriple()).isAMDGPU())
    report_fatal_error(
        "BaselineOccupancy::measureForFunction requires a defined AMDGPU "
        "function");

  std::string TargetTriple = M->getTargetTriple();
  if (TargetTriple.empty())
    TargetTriple = "amdgcn-amd-amdhsa";

  std::string TargetCPU;
  if (!OccTargetCPU.empty()) {
    TargetCPU = OccTargetCPU;
  } else if (F.hasFnAttribute("target-cpu")) {
    TargetCPU = std::string(F.getFnAttribute("target-cpu").getValueAsString());
  } else {
    TargetCPU = "gfx906";
  }

  std::string OptBin =
      !OccOptPath.empty() ? std::string(OccOptPath) : findSiblingTool("opt");
  std::string LlcBin =
      !OccLlcPath.empty() ? std::string(OccLlcPath) : findSiblingTool("llc");
  if (LlcBin.empty())
    report_fatal_error(
        "BaselineOccupancy: could not locate llc binary (set -darm-occ-llc)");

  auto T0 = std::chrono::steady_clock::now();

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
    report_fatal_error("BaselineOccupancy: CloneModule failed for " +
                       F.getName());

  std::string IRBuf;
  {
    raw_string_ostream OS(IRBuf);
    SingleMod->print(OS, nullptr);
  }

  SmallString<128> TmpDir;
  sys::path::system_temp_directory(/*erasedOnReboot=*/true, TmpDir);
  auto makeTempModel = [&](StringRef Pat) {
    SmallString<160> P(TmpDir);
    sys::path::append(P, Pat);
    return P;
  };
  SmallString<160> InPath, O3Path, AsmPath, ErrPath;
  int InFD = -1;
  if (sys::fs::createTemporaryFile("darm_occ_in", "ll", InFD, InPath))
    report_fatal_error("BaselineOccupancy: failed to create temporary IR file");
  {
    raw_fd_ostream OS(InFD, /*shouldClose=*/true);
    OS << IRBuf;
  }
  sys::fs::createUniquePath(makeTempModel("darm_occ_o3-%%%%%%.bc"), O3Path,
                            false);
  sys::fs::createUniquePath(makeTempModel("darm_occ_asm-%%%%%%.s"), AsmPath,
                            false);
  sys::fs::createUniquePath(makeTempModel("darm_occ_err-%%%%%%.log"), ErrPath,
                            false);

  auto Cleanup = [&]() {
    sys::fs::remove(InPath);
    sys::fs::remove(O3Path);
    sys::fs::remove(AsmPath);
    sys::fs::remove(ErrPath);
  };

  Optional<StringRef> Redirects[3] = {None, StringRef(ErrPath),
                                      StringRef(ErrPath)};
  std::string CurInput = std::string(InPath.str());
  std::string TripleArg = "-mtriple=" + TargetTriple;
  std::string CpuArg = "-mcpu=" + TargetCPU;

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
  double TotalMs =
      std::chrono::duration<double, std::milli>(T1 - T0).count();

  if (RC != 0) {
    Cleanup();
    report_fatal_error("BaselineOccupancy: llc failed for function " +
                       F.getName());
  }

  auto BufOrErr = MemoryBuffer::getFile(AsmPath);
  Cleanup();
  if (!BufOrErr)
    report_fatal_error("BaselineOccupancy: failed to read llc assembly for " +
                       F.getName());

  auto Parsed = parseMetricsFromAsm((*BufOrErr)->getBuffer());
  if (!Parsed.hasValue())
    report_fatal_error(
        "BaselineOccupancy: failed to parse AMDGPU metrics from llc output for " +
        F.getName());

  BaselineOccupancyInfo Info;
  Info.NumVGPRs = Parsed->NumVGPRs;
  Info.NumSGPRs = Parsed->NumSGPRs;
  Info.StaticLDSBytes = Parsed->StaticLDSBytes;
  Info.WGSize = parseWorkgroupSize(F);
  Info.HasBarrier = functionHasBarrier(F);
  Info.Occupancy = computeGFX906Occupancy(
      Info.NumVGPRs, Info.NumSGPRs, Info.StaticLDSBytes, Info.WGSize,
      Info.HasBarrier);
  Info.TotalMs = TotalMs;

  if (AuditSpillCheck) {
    errs() << "AUDIT_OCC fn=" << F.getName()
           << " vgpr=" << Info.NumVGPRs
           << " sgpr=" << Info.NumSGPRs
           << " lds=" << Info.StaticLDSBytes
           << " wg=" << Info.WGSize
           << " occ=" << format("%.2f", Info.Occupancy)
           << " calls=1"
           << " ms=" << format("%.2f", Info.TotalMs) << "\n";
  }

  return Info;
}
