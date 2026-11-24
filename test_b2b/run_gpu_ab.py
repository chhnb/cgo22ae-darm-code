#!/usr/bin/env python3
"""End-to-end ROCm GPU A/B verification & timing script for Baseline vs DARM-SW vs DDG-B2B."""

import os
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEST_DIR = os.path.dirname(os.path.abspath(__file__))
BUILD_BIN = os.path.join(REPO_ROOT, "build", "bin")
OPT = os.path.join(BUILD_BIN, "opt")
ROCM_LLVM_BIN = "/opt/rocm-6.3.3/llvm/bin"
LLC = os.path.join(ROCM_LLVM_BIN, "llc")
LLD = os.path.join(ROCM_LLVM_BIN, "ld.lld")
HIPCC = "/opt/rocm-6.3.3/bin/hipcc"
MCPU = os.environ.get("AMDGPU_MCPU", "gfx906")
MATTR = os.environ.get("AMDGPU_MATTR", "+sramecc,-xnack")
N_ELEMS = os.environ.get("GPU_N", "2097152")


def run(cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if p.returncode != 0:
        raise RuntimeError(f"Command failed: {' '.join(cmd)}\nSTDERR:\n{p.stderr}")
    return p.stdout


def build_hsaco(ll_file, opt_flags, out_prefix):
    ll_opt = out_prefix + ".opt.ll"
    obj = out_prefix + ".o"
    hsaco = out_prefix + ".hsaco"
    run([OPT, "-S"] + opt_flags + ["-verify", ll_file, "-o", ll_opt])
    run([LLC, "-mtriple=amdgcn-amd-amdhsa", f"-mcpu={MCPU}", f"-mattr={MATTR}", "-O3", "-filetype=obj", ll_opt, "-o", obj])
    run([LLD, "-shared", obj, "-o", hsaco])
    return hsaco


def main():
    out_dir = os.path.join(TEST_DIR, "gpu_out")
    os.makedirs(out_dir, exist_ok=True)

    runner_src = os.path.join(TEST_DIR, "hip_hsaco_runner.cpp")
    runner_bin = os.path.join(out_dir, "hip_hsaco_runner")
    print(f"[1/2] Compiling HIP HSACO runner for {MCPU}...")
    run([HIPCC, "-O3", runner_src, "-o", runner_bin])

    benchmarks = [
        ("gpu_bench_01_reordered_loads.ll", "bench_reordered_loads"),
        ("gpu_bench_02_commutative_chain.ll", "bench_commutative_chain"),
        ("gpu_bench_03_unprofitable_trap.ll", "bench_unprofitable_trap"),
    ]

    print(f"[2/2] Running real GPU correctness & timing on {MCPU} (N={N_ELEMS}):\n")
    for fname, kname in benchmarks:
        ll_path = os.path.join(TEST_DIR, fname)
        h_base = build_hsaco(ll_path, [], os.path.join(out_dir, f"{kname}_base"))
        h_sw = build_hsaco(ll_path, ["-cfmelder", "-cfmelder-b2b-mode=sw"], os.path.join(out_dir, f"{kname}_sw"))
        h_ddg = build_hsaco(ll_path, ["-cfmelder", "-cfmelder-b2b-mode=ddg"], os.path.join(out_dir, f"{kname}_ddg"))
        out = run([runner_bin, kname, h_base, h_sw, h_ddg, str(N_ELEMS)])
        print(out.strip())
        print("-" * 76)


if __name__ == "__main__":
    main()
