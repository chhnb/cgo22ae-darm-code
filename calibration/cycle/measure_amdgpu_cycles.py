#!/usr/bin/env python3
# Measures cycle throughput, exposed memory latency, branch splits, and selects.
# Feeds the cycle opcode weights, k{Load,Atomic,Br}*Cycles and select cycles.
"""
Stage C: Empirical gfx906 (Vega20, 60 CUs, 4 SIMDs/CU) cycle-cost microbenchmark suite.

Unified unit & denominator across ALL throughput (C1), latency-exposed (C2), and
control/select (C3) measurements:
    Cost(op, O) = (GRBM_GUI_ACTIVE(targ) - GRBM_GUI_ACTIVE(base)) / (O_eff * N)
where:
  - O_eff in {1, 2, 4, 6, 8, 10} is the exact resident wavefronts per SIMD
    (verified BOTH from compiled .s metadata VGPR/SGPR/LDS occupancy AND
     rocprof SQ_WAVES == 240 * O_eff, zero scratch spill);
  - N = ITERS * K is the exact number of target operations executed per wave;
  - All 60 CUs (240 SIMDs) run concurrently (grid = 60 * O_eff, block = 256)
    so L2 and HBM bandwidth/contention reflect realistic full-GPU operation.
"""
import argparse
import csv
import json
import math
import os
import re
import statistics
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

HIPCC = "/opt/rocm/bin/hipcc"
ROCPROF = "/opt/rocm/bin/rocprof"
ARCH = "gfx906"
NUM_CUS = 60
SIMDS_PER_CU = 4
TOTAL_SIMDS = NUM_CUS * SIMDS_PER_CU  # 240
OCC_GRID = [1, 2, 4, 6, 8, 10]
# Note on gfx906 (Vega20, 60 CUs = 4 SEs x 15 CUs/SE):
# Verified via HW_REG_HW_ID + s_memtime that each SE caps concurrent wavefronts
# at 512 (2048 waves GPU-wide = 8.533 waves/SIMD across 240 SIMDs).
# Launching grid=600 (2400 waves) spills 352 waves into a 2nd wave-batch,
# distorting latency-exposed C2 kernels by ~1.8-2.0x.
# Therefore occ=10 launches grid=512 (2048 waves = O_sat=8.5333 waves/SIMD)
# with lds=4096 so ALL 2048 waves run concurrently in 1 single batch!
GRID_FOR_OCC = {1: 60, 2: 120, 3: 180, 4: 240, 5: 300, 6: 360, 7: 420, 8: 480, 9: 512, 10: 512}
OEFF_CAP_GPU = 2048.0 / TOTAL_SIMDS  # 8.533333...

# Dynamic LDS bytes per 256-thread (4-wave) workgroup to pin max blocks/CU = O
# on gfx906 (65536 bytes LDS/CU).
LDS_FOR_OCC = {
    1: 33024,  # floor(65536 / 33024) = 1 block/CU = 1 wave/SIMD
    2: 22016,  # floor(65536 / 22016) = 2
    3: 16640,  # floor(65536 / 16640) = 3
    4: 13312,  # floor(65536 / 13312) = 4
    5: 11264,  # floor(65536 / 11264) = 5
    6: 9472,   # floor(65536 / 9472)  = 6
    7: 8448,   # floor(65536 / 8448)  = 7
    8: 7424,   # floor(65536 / 7424)  = 8
    9: 6656,   # floor(65536 / 6656)  = 9
    10: 4096,  # floor(65536 / 4096)  = 16 -> capped at 10 waves/SIMD
}

GFX906_VGPR_TIERS = [
    (24, 10), (28, 9), (32, 8), (36, 7), (40, 6),
    (48, 5), (64, 4), (84, 3), (128, 2), (256, 1),
]


def gfx906_hw_occ(vgpr: int, sgpr: int, lds_bytes: int) -> int:
    wv = 1
    for lim, w in GFX906_VGPR_TIERS:
        if vgpr <= lim:
            wv = w
            break
    sa = max(16, ((max(1, sgpr) + 15) // 16) * 16)
    ws = min(10, 800 // sa)
    wl = 10 if lds_bytes <= 0 else min(10, 65536 // lds_bytes)
    return max(1, min(wv, ws, wl))




def detect_amdgpu_topology(gpu_index: int = 0):
    """Auto-detect AMDGPU hardware topology from KFD sysfs (with rocminfo fallback)."""
    nodes_root = Path("/sys/class/kfd/kfd/topology/nodes")
    gpu_nodes = []
    if nodes_root.is_dir():
        for nd in sorted(nodes_root.iterdir(), key=lambda p: int(p.name) if p.name.isdigit() else 999):
            prop_f = nd / "properties"
            if not prop_f.is_file():
                continue
            props = {}
            for ln in prop_f.read_text().splitlines():
                parts = ln.split()
                if len(parts) >= 2:
                    try:
                        props[parts[0]] = int(parts[1])
                    except ValueError:
                        pass
            if props.get("simd_count", 0) > 0:
                # Discover cache hierarchy (L1/L2/L3 sizes in KB)
                caches = {}
                cdir = nd / "caches"
                if cdir.is_dir():
                    for c in cdir.iterdir():
                        cf = c / "properties"
                        if not cf.is_file():
                            continue
                        cp = {}
                        for ln in cf.read_text().splitlines():
                            ps = ln.split()
                            if len(ps) >= 2:
                                try:
                                    cp[ps[0]] = int(ps[1])
                                except ValueError:
                                    pass
                        lvl = cp.get("level", 0)
                        sz = cp.get("size", 0)
                        if lvl > 0 and sz > 0:
                            caches.setdefault(lvl, set()).add(sz)
                gpu_nodes.append((props, caches))

    if gpu_index < len(gpu_nodes):
        props, caches = gpu_nodes[gpu_index]
        ver = props.get("gfx_target_version", 90006)
        major = ver // 10000
        minor = (ver // 100) % 100
        step = ver % 100
        arch = f"gfx{major}{minor:x}{step:x}"
        total_simds = props["simd_count"]
        simds_per_cu = props.get("simd_per_cu", 4 if major < 10 else 2)
        num_cus = total_simds // max(1, simds_per_cu)
        max_waves = props.get("max_waves_per_simd", 10 if major < 10 else 16)
        lds_kb = props.get("lds_size_in_kb", 64)
        wf_native = props.get("wave_front_size", 64 if major < 10 else 32)
        l1_kb = min(caches.get(1, {16}))
        l2_kb = max(caches.get(2, {8192}))
        l3_kb = max(caches.get(3, {0}))
    else:
        # Fallback to gfx906 defaults if KFD sysfs is unavailable
        major, arch = 9, "gfx906"
        num_cus, simds_per_cu, total_simds = 60, 4, 240
        max_waves, lds_kb, wf_native = 10, 64, 64
        l1_kb, l2_kb, l3_kb = 16, 8192, 0

    is_rdna = (major >= 10)
    block_size = simds_per_cu * 64  # Wave64: 1 block = 1 Wave64 per SIMD
    lds_bytes = lds_kb * 1024
    # Compute dynamic LDS bytes per block to pin exact o blocks/CU = o Wave64s/SIMD
    lds_for_occ = {}
    for o in range(1, 11):
        if o >= max_waves:
            lds_for_occ[o] = 4096
        else:
            raw = (lds_bytes // (o + 1)) + 256
            lds_for_occ[o] = ((raw + 255) // 256) * 256

    occ_grid = [1, 2, 4, 6, 8, 10] if (not is_rdna and max_waves >= 10) else [1, 2, 4, 6, 8]
    se_cap_grid = 512 if arch == "gfx906" else 0
    # Cache pointer-chasing line counts (64 B per line)
    l1_lines = max(32, (l1_kb * 1024 // 8) // 64)
    l2_lines = max(4096, (l2_kb * 1024 // 3) // 64)
    # Round to power of 2 for clean wrapping
    def pow2_floor(x):
        p = 1
        while (p << 1) <= x:
            p <<= 1
        return p
    l1_lines = pow2_floor(l1_lines)
    l2_lines = pow2_floor(l2_lines)
    has_mall = l3_kb >= 8192
    mall_lines = pow2_floor(max(65536, (l3_kb * 1024 // 3) // 64)) if has_mall else 0
    vram_mb = max(64, int(math.ceil((l3_kb / 1024.0) * 2.5))) if has_mall else max(64, int(math.ceil((l2_kb / 1024.0) * 8.0)))
    vram_lines = 1
    while vram_lines * 64 < vram_mb * 1024 * 1024:
        vram_lines <<= 1

    return {
        "arch": arch,
        "gfx_major": major,
        "is_rdna": is_rdna,
        "num_cus": num_cus,
        "simds_per_cu": simds_per_cu,
        "total_simds": total_simds,
        "max_waves_per_simd": max_waves,
        "lds_kb": lds_kb,
        "wf_native": wf_native,
        "block_size": block_size,
        "waves_per_blk": block_size // 64,
        "se_cap_grid": se_cap_grid,
        "occ_grid": occ_grid,
        "lds_for_occ": lds_for_occ,
        "l1_kb": l1_kb,
        "l2_kb": l2_kb,
        "l3_kb": l3_kb,
        "has_mall": has_mall,
        "l1_lines": l1_lines,
        "l2_lines": l2_lines,
        "mall_lines": mall_lines,
        "vram_lines": vram_lines,
        "wave64_base_cycles": 2.0 if is_rdna else 4.0,
    }


def hw_occ_for_topo(topo, vgpr: int, sgpr: int, lds_bytes: int) -> int:
    if not topo["is_rdna"]:
        return gfx906_hw_occ(vgpr, sgpr, lds_bytes)
    va = max(12, ((max(1, vgpr) + 11) // 12) * 12)
    wv = min(topo["max_waves_per_simd"], 768 // va)
    lds_cap = topo["lds_kb"] * 1024
    wl = topo["max_waves_per_simd"] if lds_bytes <= 0 else min(topo["max_waves_per_simd"], lds_cap // lds_bytes)
    return max(1, min(wv, wl))


def parse_s_metadata(s_path: Path):
    """Parse per-kernel VGPR, SGPR, static LDS, spill, and body instruction counts from .s."""
    txt = s_path.read_text(errors="replace")
    meta = {}
    # Find each .amdhsa_kernel block
    for m in re.finditer(r"\.amdhsa_kernel\s+(\S+)(.*?)\.end_amdhsa_kernel", txt, re.S):
        sym = m.group(1)
        blk = m.group(2)
        def gi(pat, default=0):
            mm = re.search(pat, blk)
            return int(mm.group(1)) if mm else default
        vgpr = gi(r"\.amdhsa_next_free_vgpr\s+(\d+)")
        sgpr = gi(r"\.amdhsa_next_free_sgpr\s+(\d+)")
        lds = gi(r"\.amdhsa_group_segment_fixed_size\s+(\d+)")
        spill = gi(r"\.amdhsa_private_segment_fixed_size\s+(\d+)")
        # Extract kernel body instruction count
        bm = re.search(rf"^{re.escape(sym)}:(.*?)\.Lfunc_end", txt, re.M | re.S)
        body_ops = []
        if bm:
            for ln in bm.group(1).splitlines():
                s = ln.strip()
                if not s or s.startswith((";", ".", "/")) or s.endswith(":"):
                    continue
                body_ops.append(s.split()[0])
        meta[sym] = {
            "vgpr": vgpr,
            "sgpr": sgpr,
            "static_lds": lds,
            "spill": spill,
            "body_isa": len(body_ops),
            "op_hist": dict(sorted(
                ((op, body_ops.count(op)) for op in set(body_ops)),
                key=lambda kv: -kv[1]
            )[:10]),
        }
    return meta


# ==============================================================================
# C1: Compute & Store Throughput Kernels
# ==============================================================================
C1_HEADER = r"""
#include <hip/hip_runtime.h>
#include <hip/hip_fp16.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <cstring>
#ifndef BENCH_BLOCK
#define BENCH_BLOCK 256
#endif
#ifndef BENCH_CUS
#define BENCH_CUS 60
#endif
#ifndef BENCH_SE_CAP_GRID
#define BENCH_SE_CAP_GRID 0
#endif
#ifndef BENCH_WAVES_PER_BLK
#define BENCH_WAVES_PER_BLK (BENCH_BLOCK / 64)
#endif
#ifndef BENCH_RDNA
#define BENCH_RDNA 0
#endif
#ifndef BENCH_L1_LINES
#define BENCH_L1_LINES 32
#endif
#ifndef BENCH_L2_LINES
#define BENCH_L2_LINES 32768
#endif
#ifndef BENCH_MALL_LINES
#define BENCH_MALL_LINES 524288
#endif
#ifndef BENCH_VRAM_LINES
#define BENCH_VRAM_LINES 1048576
#endif
#ifndef BENCH_USE_HIPEVENT
#define BENCH_USE_HIPEVENT 0
#endif
#if BENCH_RDNA
#define V_ADD_U32_INST "v_add_nc_u32_e32"
#else
#define V_ADD_U32_INST "v_add_u32_e32"
#endif

#define CHECK(x) do { hipError_t e = (x); if (e != hipSuccess) { \
  fprintf(stderr, "HIP err %d at %d: %s\n", (int)e, __LINE__, hipGetErrorString(e)); exit(1); } } while(0)

// Force live-in runtime constants without folding
__device__ __forceinline__ float noopt_f(float x) { asm volatile("" : "+v"(x)); return x; }
__device__ __forceinline__ double noopt_d(double x) { asm volatile("" : "+v"(x)); return x; }
__device__ __forceinline__ uint32_t noopt_u32(uint32_t x) { asm volatile("" : "+v"(x)); return x; }
__device__ __forceinline__ uint64_t noopt_u64(uint64_t x) { asm volatile("" : "+v"(x)); return x; }

// ---- Base empty loops (4-chain float/double/u32/u64) ----
__launch_bounds__(BENCH_BLOCK)
__global__ void k_base_f32(float *out, int iters, float c1, float c2) {
  float x0 = c1 + threadIdx.x * 1e-4f, x1 = c1 + 1.1f, x2 = c1 + 2.2f, x3 = c1 + 3.3f;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 + x1 + x2 + x3;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_base_f64(double *out, int iters, double c1, double c2) {
  double x0 = c1 + threadIdx.x * 1e-4, x1 = c1 + 1.1, x2 = c1 + 2.2, x3 = c1 + 3.3;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 + x1 + x2 + x3;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_base_u32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c1 + 3u, x2 = c1 + 7u, x3 = c1 + 11u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_base_u64(uint64_t *out, int iters, uint64_t c1, uint64_t c2) {
  uint64_t x0 = c1 + threadIdx.x, x1 = c1 + 3ULL, x2 = c1 + 7ULL, x3 = c1 + 11ULL;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

// ---- Macro for 4-chain unrolled K_REP*4 ops per iteration ----
// Empty asm volatile("+v") inside the unrolled loop emits ZERO hardware
// instructions while preventing LLVM from folding associative/idempotent ops
// (e.g. x+y+y -> x+2y, x^y^y -> x, fminf(fminf(x,y),y) -> fminf(x,y)).
#define DEF_F32_KERN(NAME, K_REP, EXPR) \
__launch_bounds__(BENCH_BLOCK) \
__global__ void k_##NAME(float *out, int iters, float c1, float c2) { \
  float x0 = c1 + threadIdx.x * 1e-4f, x1 = c1 + 0.37f, x2 = c1 + 0.71f, x3 = c1 + 1.13f; \
  float y = noopt_f(c2); \
  _Pragma("unroll 1") \
  for (int i = 0; i < iters; ++i) { \
    _Pragma("unroll") \
    for (int k = 0; k < K_REP; ++k) { \
      { float &x = x0; EXPR; } \
      { float &x = x1; EXPR; } \
      { float &x = x2; EXPR; } \
      { float &x = x3; EXPR; } \
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3)); \
    } \
  } \
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 + x1 + x2 + x3; \
}

#define DEF_F64_KERN(NAME, K_REP, EXPR) \
__launch_bounds__(BENCH_BLOCK) \
__global__ void k_##NAME(double *out, int iters, double c1, double c2) { \
  double x0 = c1 + threadIdx.x * 1e-4, x1 = c1 + 0.37, x2 = c1 + 0.71, x3 = c1 + 1.13; \
  double y = noopt_d(c2); \
  _Pragma("unroll 1") \
  for (int i = 0; i < iters; ++i) { \
    _Pragma("unroll") \
    for (int k = 0; k < K_REP; ++k) { \
      { double &x = x0; EXPR; } \
      { double &x = x1; EXPR; } \
      { double &x = x2; EXPR; } \
      { double &x = x3; EXPR; } \
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3)); \
    } \
  } \
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 + x1 + x2 + x3; \
}

#define DEF_U32_KERN(NAME, K_REP, EXPR) \
__launch_bounds__(BENCH_BLOCK) \
__global__ void k_##NAME(uint32_t *out, int iters, uint32_t c1, uint32_t c2) { \
  uint32_t x0 = c1 + threadIdx.x + 17u, x1 = c1 + 31u, x2 = c1 + 73u, x3 = c1 + 127u; \
  uint32_t y = noopt_u32(c2); \
  _Pragma("unroll 1") \
  for (int i = 0; i < iters; ++i) { \
    _Pragma("unroll") \
    for (int k = 0; k < K_REP; ++k) { \
      { uint32_t &x = x0; EXPR; } \
      { uint32_t &x = x1; EXPR; } \
      { uint32_t &x = x2; EXPR; } \
      { uint32_t &x = x3; EXPR; } \
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3)); \
    } \
  } \
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3; \
}

#define DEF_U64_KERN(NAME, K_REP, EXPR) \
__launch_bounds__(BENCH_BLOCK) \
__global__ void k_##NAME(uint64_t *out, int iters, uint64_t c1, uint64_t c2) { \
  uint64_t x0 = c1 + threadIdx.x + 17ULL, x1 = c1 + 31ULL, x2 = c1 + 73ULL, x3 = c1 + 127ULL; \
  uint64_t y = noopt_u64(c2); \
  _Pragma("unroll 1") \
  for (int i = 0; i < iters; ++i) { \
    _Pragma("unroll") \
    for (int k = 0; k < K_REP; ++k) { \
      { uint64_t &x = x0; EXPR; } \
      { uint64_t &x = x1; EXPR; } \
      { uint64_t &x = x2; EXPR; } \
      { uint64_t &x = x3; EXPR; } \
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3)); \
    } \
  } \
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3; \
}

// 32-bit int / fp full-rate (K=64 ops/iter)
DEF_U32_KERN(add_i32, 16, x = x + y)
DEF_U32_KERN(and_i32, 16, x = (x ^ y))
DEF_U32_KERN(mul_i32, 16, x = x * y)
DEF_F32_KERN(fadd_f32, 16, x = x + y)
DEF_F32_KERN(fmul_f32, 16, x = x * y)
DEF_F32_KERN(fma_f32, 16, x = __fmaf_rn(x, y, c1))
DEF_F32_KERN(min_f32_ieee, 16, x = fminf(x, y))

// 64-bit int (K=64 ops/iter)
DEF_U64_KERN(add_i64, 16, x = x + y)
DEF_U64_KERN(shl_i64, 16, x = x << y)
DEF_U64_KERN(mul_i64, 8, x = x * y)

// FP64 (K=32 ops/iter)
DEF_F64_KERN(fadd_f64, 8, x = x + y)
DEF_F64_KERN(fmul_f64, 8, x = x * y)
DEF_F64_KERN(fma_f64, 8, x = __fma_rn(x, y, c1))

// FP16 (K=64 ops/iter, scalar half)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_fadd_f16(float *out, int iters, float c1, float c2) {
  __half x0 = __float2half(c1 + threadIdx.x * 1e-4f), x1 = __float2half(c1 + 0.2f);
  __half x2 = __float2half(c1 + 0.4f), x3 = __float2half(c1 + 0.6f);
  __half y = __float2half(noopt_f(c2));
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      x0 = __hadd(x0, y); x1 = __hadd(x1, y); x2 = __hadd(x2, y); x3 = __hadd(x3, y);
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = __half2float(x0) + __half2float(x1) + __half2float(x2) + __half2float(x3);
}

// Division & Remainder (K=16 ops/iter; i64 div K=4 ops/iter)
DEF_F32_KERN(fdiv_f32, 4, x = y / (x + 1.0001f))
DEF_F64_KERN(fdiv_f64, 4, x = y / (x + 1.0001))
DEF_F32_KERN(frem_f32, 2, x = fmodf(x + 3.14159f, y))
DEF_F64_KERN(frem_f64, 2, x = fmod(x + 3.14159, y))
DEF_U32_KERN(udiv_i32, 4, x = (x + 1000003u) / (y | 1u))
DEF_U32_KERN(sdiv_i32, 4, x = (uint32_t)((int32_t)(x + 1000003u) / (int32_t)(y | 1u)))
DEF_U32_KERN(urem_i32, 4, x = (x + 1000003u) % (y | 1u))
DEF_U32_KERN(srem_i32, 4, x = (uint32_t)((int32_t)(x + 1000003u) % (int32_t)(y | 1u)))
DEF_U64_KERN(udiv_i64, 1, x = (x + 1000000007ULL) / (y | 1ULL))
DEF_U64_KERN(sdiv_i64, 1, x = (uint64_t)((int64_t)(x + 1000000007ULL) / (int64_t)(y | 1ULL)))

// Transcendentals / OCML (K=16 or 4 ops/iter)
DEF_F32_KERN(sqrt_f32, 4, x = sqrtf(fabsf(x) + 1.0f))
DEF_F64_KERN(sqrt_f64, 4, x = sqrt(fabs(x) + 1.0))
DEF_F32_KERN(exp2_f32, 4, x = exp2f(x * 0.01f))
DEF_F32_KERN(log2_f32, 4, x = log2f(fabsf(x) + 1.5f))
DEF_F32_KERN(exp_f32,  4, x = expf(x * 0.01f))
DEF_F32_KERN(log_f32,  4, x = logf(fabsf(x) + 1.5f))
DEF_F32_KERN(sin_f32,  2, x = sinf(x))
DEF_F32_KERN(cos_f32,  2, x = cosf(x))
DEF_F32_KERN(pow_f32,  2, x = powf(fabsf(x) + 1.1f, y))
DEF_F64_KERN(exp_f64,  2, x = exp(x * 0.01))
DEF_F64_KERN(log_f64,  2, x = log(fabs(x) + 1.5))
DEF_F64_KERN(sin_f64,  2, x = sin(x))
DEF_F64_KERN(cos_f64,  2, x = cos(x))

// Compares & Casts (K=64 ops/iter)
DEF_U32_KERN(icmp_i32, 16, uint32_t c = (x < y); x = x + c)
DEF_F32_KERN(fcmp_f32, 16, x = (x < y) ? c1 : x)
DEF_U32_KERN(fptosi_f32_i32, 16, x = (uint32_t)(int32_t)(__uint_as_float(x)))
DEF_U32_KERN(sitofp_i32_f32, 16, x = __float_as_uint((float)(int32_t)x))
DEF_F32_KERN(fpext_trunc_f32_f64, 16, x = (float)(double)x)
DEF_U64_KERN(fptosi_f64_i64, 4, x = (uint64_t)(int64_t)(__longlong_as_double(x)))
DEF_U64_KERN(sitofp_i64_f64, 4, x = (uint64_t)__double_as_longlong((double)(int64_t)x))

// SALU (uniform scalar ops, K=64 ops/iter via inline asm so compiler keeps exact SALU)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_salu_add32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t s0 = c1, s1 = c1 + 1, s2 = c1 + 2, s3 = c1 + 3;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("s_add_u32 %0, %0, %4\n\ts_add_u32 %1, %1, %4\n\ts_add_u32 %2, %2, %4\n\ts_add_u32 %3, %3, %4\n\t"
                   : "+s"(s0), "+s"(s1), "+s"(s2), "+s"(s3) : "s"(c2) : "scc");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = s0 ^ s1 ^ s2 ^ s3;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_salu_mul32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t s0 = c1 | 1, s1 = c1 | 3, s2 = c1 | 5, s3 = c1 | 7;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("s_mul_i32 %0, %0, %4\n\ts_mul_i32 %1, %1, %4\n\ts_mul_i32 %2, %2, %4\n\ts_mul_i32 %3, %3, %4\n\t"
                   : "+s"(s0), "+s"(s1), "+s"(s2), "+s"(s3) : "s"(c2));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = s0 ^ s1 ^ s2 ^ s3;
}

// Stores (throughput mode, 60 CUs saturated, K=32 stores/iter)
extern __shared__ uint32_t dyn_lds[];

__launch_bounds__(BENCH_BLOCK)
__global__ void k_store_lds_32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t v = c1 + threadIdx.x;
  uint32_t base = threadIdx.x;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) {
      dyn_lds[(base + k * 256) & 1023] = v + k;
      asm volatile("" ::: "memory");
    }
  }
  __syncthreads();
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = dyn_lds[threadIdx.x];
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_store_lds_64(uint64_t *out, int iters, uint64_t c1, uint64_t c2) {
  uint64_t *lds64 = reinterpret_cast<uint64_t*>(dyn_lds);
  uint64_t v = c1 + threadIdx.x;
  uint32_t base = threadIdx.x;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) {
      lds64[(base + k * 256) & 511] = v + k;
      asm volatile("" ::: "memory");
    }
  }
  __syncthreads();
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = lds64[threadIdx.x];
}

// Global stores: L2-resident (2MB) across all 60 CUs
__launch_bounds__(BENCH_BLOCK)
__global__ void k_store_global_32(uint32_t *buf, uint32_t mask, int iters, uint32_t c1) {
  uint32_t tid = blockIdx.x * BENCH_BLOCK + threadIdx.x;
  uint32_t v = c1 + tid;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    uint32_t off = (tid + (uint32_t)i * 15360u) & mask;
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      buf[(off + k * 65536u) & mask] = v + k;
      asm volatile("" ::: "memory");
    }
  }
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_store_global_64(uint64_t *buf, uint32_t mask, int iters, uint64_t c1) {
  uint32_t tid = blockIdx.x * BENCH_BLOCK + threadIdx.x;
  uint64_t v = c1 + tid;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    uint32_t off = (tid + (uint32_t)i * 15360u) & mask;
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      buf[(off + k * 32768u) & mask] = v + k;
      asm volatile("" ::: "memory");
    }
  }
}

int main(int argc, char **argv) {
  if (argc < 4) return 1;
  const char *op = argv[1];
  int occ = atoi(argv[2]);
  int lds = atoi(argv[3]);
  int iters = (argc >= 5) ? atoi(argv[4]) : 2048;
  int grid = (BENCH_SE_CAP_GRID > 0 && occ >= 9) ? BENCH_SE_CAP_GRID : (BENCH_CUS * occ);
  int nthr = grid * BENCH_BLOCK;

  float *df = nullptr; double *dd = nullptr; uint32_t *du32 = nullptr; uint64_t *du64 = nullptr;
  // 2MB global buffer (524288 u32 / 262144 u64) for L2-competitive global stores
  size_t bufsz = (size_t)std::max(nthr, 524288) * 8;
  CHECK(hipMalloc(&du64, bufsz));
  df = reinterpret_cast<float*>(du64);
  dd = reinterpret_cast<double*>(du64);
  du32 = reinterpret_cast<uint32_t*>(du64);

  auto launch = [&]() {
    if (!strcmp(op, "base_f32")) hipLaunchKernelGGL(k_base_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.9997f);
    else if (!strcmp(op, "base_f64")) hipLaunchKernelGGL(k_base_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.001, 0.9997);
    else if (!strcmp(op, "base_u32")) hipLaunchKernelGGL(k_base_u32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "base_u64")) hipLaunchKernelGGL(k_base_u64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "add_i32")) hipLaunchKernelGGL(k_add_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "and_i32")) hipLaunchKernelGGL(k_and_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "mul_i32")) hipLaunchKernelGGL(k_mul_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "fadd_f32")) hipLaunchKernelGGL(k_fadd_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.9997f);
    else if (!strcmp(op, "fmul_f32")) hipLaunchKernelGGL(k_fmul_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.9997f);
    else if (!strcmp(op, "fma_f32")) hipLaunchKernelGGL(k_fma_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.9997f);
    else if (!strcmp(op, "min_f32_ieee")) hipLaunchKernelGGL(k_min_f32_ieee, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.9997f);
    else if (!strcmp(op, "fadd_f16")) hipLaunchKernelGGL(k_fadd_f16, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.001f, 0.001f);
    else if (!strcmp(op, "add_i64")) hipLaunchKernelGGL(k_add_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "shl_i64")) hipLaunchKernelGGL(k_shl_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 1ULL);
    else if (!strcmp(op, "mul_i64")) hipLaunchKernelGGL(k_mul_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "fadd_f64")) hipLaunchKernelGGL(k_fadd_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.001, 0.9997);
    else if (!strcmp(op, "fmul_f64")) hipLaunchKernelGGL(k_fmul_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.001, 0.9997);
    else if (!strcmp(op, "fma_f64")) hipLaunchKernelGGL(k_fma_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.001, 0.9997);
    else if (!strcmp(op, "fdiv_f32")) hipLaunchKernelGGL(k_fdiv_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "fdiv_f64")) hipLaunchKernelGGL(k_fdiv_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "frem_f32")) hipLaunchKernelGGL(k_frem_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "frem_f64")) hipLaunchKernelGGL(k_frem_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "udiv_i32")) hipLaunchKernelGGL(k_udiv_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "sdiv_i32")) hipLaunchKernelGGL(k_sdiv_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "urem_i32")) hipLaunchKernelGGL(k_urem_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "srem_i32")) hipLaunchKernelGGL(k_srem_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "udiv_i64")) hipLaunchKernelGGL(k_udiv_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "sdiv_i64")) hipLaunchKernelGGL(k_sdiv_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "sqrt_f32")) hipLaunchKernelGGL(k_sqrt_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "sqrt_f64")) hipLaunchKernelGGL(k_sqrt_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "exp2_f32")) hipLaunchKernelGGL(k_exp2_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "log2_f32")) hipLaunchKernelGGL(k_log2_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "exp_f32"))  hipLaunchKernelGGL(k_exp_f32,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "log_f32"))  hipLaunchKernelGGL(k_log_f32,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "sin_f32"))  hipLaunchKernelGGL(k_sin_f32,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "cos_f32"))  hipLaunchKernelGGL(k_cos_f32,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "pow_f32"))  hipLaunchKernelGGL(k_pow_f32,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 1.3f);
    else if (!strcmp(op, "exp_f64"))  hipLaunchKernelGGL(k_exp_f64,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "log_f64"))  hipLaunchKernelGGL(k_log_f64,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "sin_f64"))  hipLaunchKernelGGL(k_sin_f64,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "cos_f64"))  hipLaunchKernelGGL(k_cos_f64,  dim3(grid), dim3(BENCH_BLOCK), lds, 0, dd, iters, 1.1, 2.3);
    else if (!strcmp(op, "icmp_i32")) hipLaunchKernelGGL(k_icmp_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "fcmp_f32")) hipLaunchKernelGGL(k_fcmp_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "fptosi_f32_i32")) hipLaunchKernelGGL(k_fptosi_f32_i32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "sitofp_i32_f32")) hipLaunchKernelGGL(k_sitofp_i32_f32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "fpext_trunc_f32_f64")) hipLaunchKernelGGL(k_fpext_trunc_f32_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, df, iters, 1.1f, 2.3f);
    else if (!strcmp(op, "fptosi_f64_i64")) hipLaunchKernelGGL(k_fptosi_f64_i64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "sitofp_i64_f64")) hipLaunchKernelGGL(k_sitofp_i64_f64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "salu_add32")) hipLaunchKernelGGL(k_salu_add32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "salu_mul32")) hipLaunchKernelGGL(k_salu_mul32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "store_lds_32")) hipLaunchKernelGGL(k_store_lds_32, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "store_lds_64")) hipLaunchKernelGGL(k_store_lds_64, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, du64, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "store_global_32")) hipLaunchKernelGGL(k_store_global_32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du32, 524287u, iters, 13u);
    else if (!strcmp(op, "store_global_64")) hipLaunchKernelGGL(k_store_global_64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, du64, 262143u, iters, 13ULL);
    else { fprintf(stderr, "Unknown op %s\n", op); exit(2); }
  };
#if BENCH_USE_HIPEVENT
  hipEvent_t ev0, ev1;
  CHECK(hipEventCreate(&ev0));
  CHECK(hipEventCreate(&ev1));
  for (int r = 0; r < 7; ++r) {
    CHECK(hipEventRecord(ev0));
    launch();
    CHECK(hipEventRecord(ev1));
    CHECK(hipEventSynchronize(ev1));
    float ms = 0.0f;
    CHECK(hipEventElapsedTime(&ms, ev0, ev1));
    if (r >= 2) printf("SAMPLE_NS %.3f\n", (double)ms * 1e6);
  }
  CHECK(hipEventDestroy(ev0));
  CHECK(hipEventDestroy(ev1));
#else
  for (int r = 0; r < 4; ++r) { launch(); CHECK(hipDeviceSynchronize()); }
#endif
  CHECK(hipFree(du64));
  return 0;
}
"""

# ==============================================================================
# C2: Latency-Exposed Load & Atomic Kernels (Pointer-Chasing, 60 CUs saturated)
# ==============================================================================
C2_SRC = r"""
#include <hip/hip_runtime.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#ifndef BENCH_BLOCK
#define BENCH_BLOCK 256
#endif
#ifndef BENCH_CUS
#define BENCH_CUS 60
#endif
#ifndef BENCH_SE_CAP_GRID
#define BENCH_SE_CAP_GRID 0
#endif
#ifndef BENCH_WAVES_PER_BLK
#define BENCH_WAVES_PER_BLK (BENCH_BLOCK / 64)
#endif
#ifndef BENCH_RDNA
#define BENCH_RDNA 0
#endif
#ifndef BENCH_L1_LINES
#define BENCH_L1_LINES 32
#endif
#ifndef BENCH_L2_LINES
#define BENCH_L2_LINES 32768
#endif
#ifndef BENCH_MALL_LINES
#define BENCH_MALL_LINES 524288
#endif
#ifndef BENCH_VRAM_LINES
#define BENCH_VRAM_LINES 1048576
#endif
#ifndef BENCH_USE_HIPEVENT
#define BENCH_USE_HIPEVENT 0
#endif
#if BENCH_RDNA
#define V_ADD_U32_INST "v_add_nc_u32_e32"
#else
#define V_ADD_U32_INST "v_add_u32_e32"
#endif
#include <vector>
#include <algorithm>
#include <random>

#define CHECK(x) do { hipError_t e = (x); if (e != hipSuccess) { \
  fprintf(stderr, "HIP err %d at %d: %s\n", (int)e, __LINE__, hipGetErrorString(e)); exit(1); } } while(0)

extern __shared__ uint32_t dyn_lds[];

__launch_bounds__(BENCH_BLOCK)
__global__ void k_lat_base32(uint32_t *out, int iters) {
  uint32_t idx = threadIdx.x;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(idx));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

// LDS 32-bit pointer chasing (conflict-free stride-64 across 32 banks: each lane chases its own bank)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_load_lds_32(uint32_t *out, int iters) {
  // 4096 bytes = 1024 uint32 = 32 banks x 32 slots; lane%32 selects bank.
  for (uint32_t i = threadIdx.x; i < 1024; i += BENCH_BLOCK) {
    uint32_t bank = i & 31u;
    uint32_t slot = i >> 5;
    uint32_t next_slot = (slot + 7u) & 31u;
    dyn_lds[i] = (next_slot << 5) | bank;
  }
  __syncthreads();
  uint32_t idx = threadIdx.x & 1023u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) idx = dyn_lds[idx];
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_load_lds_64(uint64_t *out, int iters) {
  uint64_t *lds64 = reinterpret_cast<uint64_t*>(dyn_lds);
  for (uint32_t i = threadIdx.x; i < 512; i += BENCH_BLOCK) {
    uint32_t bank = i & 15u;
    uint32_t slot = i >> 4;
    uint32_t next_slot = (slot + 7u) & 31u;
    lds64[i] = (uint64_t)((next_slot << 4) | bank);
  }
  __syncthreads();
  uint64_t idx = threadIdx.x & 511u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) idx = lds64[idx];
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_atomic_lds_32(uint32_t *out, int iters) {
  for (uint32_t i = threadIdx.x; i < 1024; i += BENCH_BLOCK) {
    uint32_t bank = i & 31u;
    uint32_t slot = i >> 5;
    uint32_t next_slot = (slot + 7u) & 31u;
    dyn_lds[i] = (next_slot << 5) | bank;
  }
  __syncthreads();
  uint32_t idx = threadIdx.x & 1023u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) idx = atomicAdd(&dyn_lds[idx], 0u);
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_atomic_lds_64(uint64_t *out, int iters) {
  unsigned long long *lds64 = reinterpret_cast<unsigned long long*>(dyn_lds);
  for (uint32_t i = threadIdx.x; i < 512; i += BENCH_BLOCK) {
    uint32_t bank = i & 15u;
    uint32_t slot = i >> 4;
    uint32_t next_slot = (slot + 7u) & 31u;
    lds64[i] = (unsigned long long)((next_slot << 4) | bank);
  }
  __syncthreads();
  uint64_t idx = threadIdx.x & 511u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) idx = atomicAdd(&lds64[idx], 0ULL);
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

// Global 32-bit pointer chasing (coalesced 64B cache line per wave per hop; VMEM global_load_dword)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_load_g_32(const uint32_t * __restrict__ arr, uint32_t *out, uint32_t nlines, int iters) {
  // Each lane in a wave reads arr[line*16 + (lane&15)], all lanes in same wave chase same line
  // Start each wave at a distinct line to spread across TCC banks.
  uint32_t wave_id = (blockIdx.x * (uint32_t)BENCH_WAVES_PER_BLK) + (threadIdx.x >> 6);
  uint32_t lane = threadIdx.x & 15u;
  uint32_t idx = ((wave_id * 37u) % nlines) * 16u + lane;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) idx = arr[idx];
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_load_g_64(const uint64_t * __restrict__ arr, uint64_t *out, uint32_t nlines, int iters) {
  uint32_t wave_id = (blockIdx.x * (uint32_t)BENCH_WAVES_PER_BLK) + (threadIdx.x >> 6);
  uint32_t lane = threadIdx.x & 7u;
  uint64_t idx = (uint64_t)(((wave_id * 37u) % nlines) * 8u + lane);
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) idx = arr[idx];
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_atomic_g_32(uint32_t *arr, uint32_t *out, uint32_t nlines, int iters) {
  uint32_t wave_id = (blockIdx.x * (uint32_t)BENCH_WAVES_PER_BLK) + (threadIdx.x >> 6);
  uint32_t lane = threadIdx.x & 15u;
  uint32_t idx = ((wave_id * 37u) % nlines) * 16u + lane;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) idx = atomicAdd(&arr[idx], 0u);
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_atomic_g_64(unsigned long long *arr, uint64_t *out, uint32_t nlines, int iters) {
  uint32_t wave_id = (blockIdx.x * (uint32_t)BENCH_WAVES_PER_BLK) + (threadIdx.x >> 6);
  uint32_t lane = threadIdx.x & 7u;
  uint64_t idx = (uint64_t)(((wave_id * 37u) % nlines) * 8u + lane);
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) idx = atomicAdd(&arr[idx], 0ULL);
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = idx;
}

static std::vector<uint32_t> build_chase32(uint32_t nlines) {
  std::vector<uint32_t> perm(nlines);
  for (uint32_t i = 0; i < nlines; ++i) perm[i] = i;
  std::mt19937 rng(42);
  std::shuffle(perm.begin(), perm.end(), rng);
  std::vector<uint32_t> arr((size_t)nlines * 16u);
  for (uint32_t i = 0; i < nlines; ++i) {
    uint32_t cur = perm[i];
    uint32_t nxt = perm[(i + 1) % nlines];
    for (uint32_t lane = 0; lane < 16u; ++lane)
      arr[(size_t)cur * 16u + lane] = nxt * 16u + lane;
  }
  return arr;
}

static std::vector<uint64_t> build_chase64(uint32_t nlines) {
  std::vector<uint32_t> perm(nlines);
  for (uint32_t i = 0; i < nlines; ++i) perm[i] = i;
  std::mt19937 rng(42);
  std::shuffle(perm.begin(), perm.end(), rng);
  std::vector<uint64_t> arr((size_t)nlines * 8u);
  for (uint32_t i = 0; i < nlines; ++i) {
    uint32_t cur = perm[i];
    uint32_t nxt = perm[(i + 1) % nlines];
    for (uint32_t lane = 0; lane < 8u; ++lane)
      arr[(size_t)cur * 8u + lane] = (uint64_t)nxt * 8ULL + lane;
  }
  return arr;
}

int main(int argc, char **argv) {
  if (argc < 4) return 1;
  const char *op = argv[1];
  int occ = atoi(argv[2]);
  int lds = atoi(argv[3]);
  int iters = (argc >= 5) ? atoi(argv[4]) : 512;
  int grid = (BENCH_SE_CAP_GRID > 0 && occ >= 9) ? BENCH_SE_CAP_GRID : (BENCH_CUS * occ);
  int nthr = grid * BENCH_BLOCK;

  uint64_t *dout = nullptr;
  CHECK(hipMalloc(&dout, (size_t)nthr * 8));
  uint32_t *dout32 = reinterpret_cast<uint32_t*>(dout);

  // Determine working set for global cases
  uint32_t nlines = 0;
  if (strstr(op, "_l1_")) nlines = BENCH_L1_LINES;
  else if (strstr(op, "_l2_")) nlines = BENCH_L2_LINES;
  else if (strstr(op, "_mall_")) nlines = BENCH_MALL_LINES;
  else if (strstr(op, "_hbm_")) nlines = BENCH_VRAM_LINES;

  void *darr = nullptr;
  if (nlines > 0) {
    if (strstr(op, "_64")) {
      auto h = build_chase64(nlines);
      CHECK(hipMalloc(&darr, h.size() * 8));
      CHECK(hipMemcpy(darr, h.data(), h.size() * 8, hipMemcpyHostToDevice));
    } else {
      auto h = build_chase32(nlines);
      CHECK(hipMalloc(&darr, h.size() * 4));
      CHECK(hipMemcpy(darr, h.data(), h.size() * 4, hipMemcpyHostToDevice));
    }
  }

  auto launch = [&]() {
    if (!strcmp(op, "lat_base32")) hipLaunchKernelGGL(k_lat_base32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters);
    else if (!strcmp(op, "load_lds_32")) hipLaunchKernelGGL(k_load_lds_32, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, dout32, iters);
    else if (!strcmp(op, "load_lds_64")) hipLaunchKernelGGL(k_load_lds_64, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, dout, iters);
    else if (!strcmp(op, "atomic_lds_32")) hipLaunchKernelGGL(k_atomic_lds_32, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, dout32, iters);
    else if (!strcmp(op, "atomic_lds_64")) hipLaunchKernelGGL(k_atomic_lds_64, dim3(grid), dim3(BENCH_BLOCK), std::max(lds, 4096), 0, dout, iters);
    else if (!strncmp(op, "load_g_", 7) && strstr(op, "_32")) hipLaunchKernelGGL(k_load_g_32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, (const uint32_t*)darr, dout32, nlines, iters);
    else if (!strncmp(op, "load_g_", 7) && strstr(op, "_64")) hipLaunchKernelGGL(k_load_g_64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, (const uint64_t*)darr, dout, nlines, iters);
    else if (!strncmp(op, "atomic_g_", 9) && strstr(op, "_32")) hipLaunchKernelGGL(k_atomic_g_32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, (uint32_t*)darr, dout32, nlines, iters);
    else if (!strncmp(op, "atomic_g_", 9) && strstr(op, "_64")) hipLaunchKernelGGL(k_atomic_g_64, dim3(grid), dim3(BENCH_BLOCK), lds, 0, (unsigned long long*)darr, dout, nlines, iters);
    else { fprintf(stderr, "Unknown op %s\n", op); exit(2); }
  };
#if BENCH_USE_HIPEVENT
  hipEvent_t ev0, ev1;
  CHECK(hipEventCreate(&ev0));
  CHECK(hipEventCreate(&ev1));
  for (int r = 0; r < 7; ++r) {
    CHECK(hipEventRecord(ev0));
    launch();
    CHECK(hipEventRecord(ev1));
    CHECK(hipEventSynchronize(ev1));
    float ms = 0.0f;
    CHECK(hipEventElapsedTime(&ms, ev0, ev1));
    if (r >= 2) printf("SAMPLE_NS %.3f\n", (double)ms * 1e6);
  }
  CHECK(hipEventDestroy(ev0));
  CHECK(hipEventDestroy(ev1));
#else
  for (int r = 0; r < 4; ++r) { launch(); CHECK(hipDeviceSynchronize()); }
#endif
  if (darr) CHECK(hipFree(darr));
  CHECK(hipFree(dout));
  return 0;
}
"""

# ==============================================================================
# C3: Select (sigma), Branches (kappa1/kappa2), and R2R/B2R Structural Costs
# ==============================================================================
C3_SRC = r"""
#include <hip/hip_runtime.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#ifndef BENCH_BLOCK
#define BENCH_BLOCK 256
#endif
#ifndef BENCH_CUS
#define BENCH_CUS 60
#endif
#ifndef BENCH_SE_CAP_GRID
#define BENCH_SE_CAP_GRID 0
#endif
#ifndef BENCH_WAVES_PER_BLK
#define BENCH_WAVES_PER_BLK (BENCH_BLOCK / 64)
#endif
#ifndef BENCH_RDNA
#define BENCH_RDNA 0
#endif
#ifndef BENCH_L1_LINES
#define BENCH_L1_LINES 32
#endif
#ifndef BENCH_L2_LINES
#define BENCH_L2_LINES 32768
#endif
#ifndef BENCH_MALL_LINES
#define BENCH_MALL_LINES 524288
#endif
#ifndef BENCH_VRAM_LINES
#define BENCH_VRAM_LINES 1048576
#endif
#ifndef BENCH_USE_HIPEVENT
#define BENCH_USE_HIPEVENT 0
#endif
#if BENCH_RDNA
#define V_ADD_U32_INST "v_add_nc_u32_e32"
#else
#define V_ADD_U32_INST "v_add_u32_e32"
#endif

#define CHECK(x) do { hipError_t e = (x); if (e != hipSuccess) { \
  fprintf(stderr, "HIP err %d at %d: %s\n", (int)e, __LINE__, hipGetErrorString(e)); exit(1); } } while(0)

extern __shared__ uint32_t dyn_lds[];

__launch_bounds__(BENCH_BLOCK)
__global__ void k_c3_base32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c1 + 3u, x2 = c1 + 7u, x3 = c1 + 11u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3));
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

// sigma: i32 var/var (v_cndmask_b32)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i32_vv(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c1 + 3u, x2 = c1 + 7u, x3 = c1 + 11u;
  uint32_t y = c2 + (threadIdx.x ^ 5u);
  bool cond = ((threadIdx.x + c1) & 1u) != 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      x0 = cond ? x0 : y; x1 = cond ? x1 : y; x2 = cond ? x2 : y; x3 = cond ? x3 : y;
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3), "+v"(y));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

// sigma: i32 var / non-inline const (v_mov_b32 + v_cndmask_b32; asm prevents LICM hoisting of literal)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i32_vc_noninl(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c1 + 3u, x2 = c1 + 7u, x3 = c1 + 11u;
  uint32_t cond = (threadIdx.x + c1) & 1u;
  uint64_t mask;
  asm volatile("v_cmp_ne_u32_e64 %0, 0, %1" : "=s"(mask) : "v"(cond));
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile(
        "v_mov_b32_e32 v10, 0x12345671\n\t"
        "v_mov_b32_e32 v11, 0x22345673\n\t"
        "v_mov_b32_e32 v12, 0x32345675\n\t"
        "v_mov_b32_e32 v13, 0x42345677\n\t"
        "v_cndmask_b32_e64 %0, %0, v10, %4\n\t"
        "v_cndmask_b32_e64 %1, %1, v11, %4\n\t"
        "v_cndmask_b32_e64 %2, %2, v12, %4\n\t"
        "v_cndmask_b32_e64 %3, %3, v13, %4\n\t"
        : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3) : "s"(mask) : "v10", "v11", "v12", "v13");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

// sigma: i64 var/var (2 x v_cndmask_b32)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i64_vv(uint64_t *out, int iters, uint64_t c1, uint64_t c2) {
  uint64_t x0 = c1 + threadIdx.x, x1 = c1 + 3ULL, x2 = c1 + 7ULL, x3 = c1 + 11ULL;
  uint64_t y = c2 + (threadIdx.x ^ 5u);
  bool cond = ((threadIdx.x + (uint32_t)c1) & 1u) != 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      x0 = cond ? x0 : y; x1 = cond ? x1 : y; x2 = cond ? x2 : y; x3 = cond ? x3 : y;
      asm volatile("" : "+v"(x0), "+v"(x1), "+v"(x2), "+v"(x3), "+v"(y));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ x2 ^ x3;
}

// sigma: i1 var/var (5-op sequence matching gfx906 lowering: 2x v_cndmask(0,1) + v_cndmask + v_and + v_cmp_eq)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i1_vv(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c2 + threadIdx.x;
  bool d = ((threadIdx.x + c1) & 1u) != 0;
  bool a = ((threadIdx.x + c1) & 2u) != 0;
  bool b = ((threadIdx.x + c2) & 4u) != 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      bool r = d ? a : b;
      x0 = r ? x0 : x1;
      a = ((x0 ^ k) & 2u) != 0;
      b = ((x1 ^ k) & 4u) != 0;
      asm volatile("" : "+v"(x0), "+v"(x1));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i1_vv_base(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t x0 = c1 + threadIdx.x, x1 = c2 + threadIdx.x;
  bool a = ((threadIdx.x + c1) & 2u) != 0;
  bool b = ((threadIdx.x + c2) & 4u) != 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      x0 = a ? x0 : x1;
      a = ((x0 ^ k) & 2u) != 0;
      b = ((x1 ^ k) & 4u) != 0;
      asm volatile("" : "+v"(x0), "+v"(x1));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x0 ^ x1 ^ (uint32_t)b;
}

// sigma: i1 var/const (s_and_b64 / s_or_b64 -> 1 SALU; matches s_and_b64 mask lowering)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_sel_i1_vc(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint64_t m0 = (uint64_t)c1 | 1ULL, m1 = (uint64_t)c2 | 2ULL;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) {
      asm volatile("s_and_b64 %0, %0, %1\n\ts_or_b64 %1, %1, %0\n\t" : "+s"(m0), "+s"(m1) : : "scc");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = (uint32_t)(m0 ^ m1);
}

// Non-foldable FlipXor (s_xor_b64; NOTE: s_xor_b64 writes scc!)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_flip_xor(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint64_t m0 = (uint64_t)c1 | 1ULL, m1 = (uint64_t)c2 | 2ULL;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 32; ++k) {
      asm volatile("s_xor_b64 %0, %0, %1\n\ts_xor_b64 %1, %1, %0\n\t" : "+s"(m0), "+s"(m1) : : "scc");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = (uint32_t)(m0 ^ m1);
}

// kappa1 & kappa2: Controlled divergence branches!
// mode == 0: 100% divergent (threadIdx.x & 1); mode == 1: 100% uniform (blockIdx.x & 1)
// Baseline executes the exact same 4 ALU ops unconditionally (no branch).
// Target wraps the ops in a real non-if-converted 1-way or 2-way exec-masked branch!
__launch_bounds__(BENCH_BLOCK)
__global__ void k_br_base(uint32_t *out, int iters, uint32_t c1, uint32_t mode) {
  uint32_t x = c1 + threadIdx.x;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile(V_ADD_U32_INST " %0, 1, %0\n\t" : "+v"(x));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x;
}

// Real 1-way guard segment: s_and_saveexec_b64 + s_cbranch_execz + [body] + s_or_b64 exec
__launch_bounds__(BENCH_BLOCK)
__global__ void k_br_1way(uint32_t *out, int iters, uint32_t c1, uint32_t mode) {
  uint32_t x = c1 + threadIdx.x;
  uint32_t cond_v = (mode == 0) ? (threadIdx.x & 1u) : (blockIdx.x & 1u);
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      // Real AMDGPU 1-way divergent branch lowering:
      // v_cmp_ne_u32_e64 + s_and_saveexec_b64 + s_cbranch_execz + body + s_or_b64 exec
      asm volatile(
        "v_cmp_ne_u32_e64 s[30:31], 0, %1\n\t"
        "s_and_saveexec_b64 s[28:29], s[30:31]\n\t"
        "s_cbranch_execz 1f\n\t"
        V_ADD_U32_INST " %0, 1, %0\n\t"
        "1:\n\t"
        "s_or_b64 exec, exec, s[28:29]\n\t"
        : "+v"(x) : "v"(cond_v) : "s28", "s29", "s30", "s31", "scc");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x;
}

// Real 2-way divergent branch: s_and_saveexec + cbranch + [then] + s_andn2_b64/s_xor + cbranch + [else] + s_or_b64
// Baseline for 2-way executes TWO v_add_u32_e32 per iteration when divergent (1 when uniform),
// so we subtract the exact executed body cost!
__launch_bounds__(BENCH_BLOCK)
__global__ void k_br_2way_base(uint32_t *out, int iters, uint32_t c1, uint32_t mode) {
  uint32_t x = c1 + threadIdx.x;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile(V_ADD_U32_INST " %0, 1, %0\n\t" V_ADD_U32_INST " %0, 2, %0\n\t" : "+v"(x));
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x;
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_br_2way(uint32_t *out, int iters, uint32_t c1, uint32_t mode) {
  uint32_t x = c1 + threadIdx.x;
  uint32_t cond_v = (mode == 0) ? (threadIdx.x & 1u) : (blockIdx.x & 1u);
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile(
        "v_cmp_ne_u32_e64 s[30:31], 0, %1\n\t"
        "s_and_saveexec_b64 s[28:29], s[30:31]\n\t"
        "s_cbranch_execz 1f\n\t"
        V_ADD_U32_INST " %0, 1, %0\n\t"
        "1:\n\t"
        "s_andn2_b64 exec, s[28:29], exec\n\t"
        "s_cbranch_execz 2f\n\t"
        V_ADD_U32_INST " %0, 2, %0\n\t"
        "2:\n\t"
        "s_or_b64 exec, exec, s[28:29]\n\t"
        : "+v"(x) : "v"(cond_v) : "s28", "s29", "s30", "s31", "scc");
    }
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = x;
}

// SafeRMWStore on scratch/private memory (buffer_load_dword + v_cndmask_b32 + buffer_store_dword)
__launch_bounds__(BENCH_BLOCK)
__global__ void k_safe_rmw_32(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t local_arr[16];
  #pragma unroll
  for (int j = 0; j < 16; ++j) local_arr[j] = c1 + threadIdx.x + j;
  bool cond = ((threadIdx.x + c1) & 1u) != 0;
  uint32_t idx = (threadIdx.x ^ c2) & 15u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      uint32_t pos = (idx + k) & 15u;
      uint32_t oldv = local_arr[pos];
      uint32_t newv = oldv + c2;
      local_arr[pos] = cond ? newv : oldv;
    }
    asm volatile("" ::: "memory");
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = local_arr[idx];
}

__launch_bounds__(BENCH_BLOCK)
__global__ void k_safe_rmw_32_base(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t local_arr[16];
  #pragma unroll
  for (int j = 0; j < 16; ++j) local_arr[j] = c1 + threadIdx.x + j;
  uint32_t idx = (threadIdx.x ^ c2) & 15u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      uint32_t pos = (idx + k) & 15u;
      local_arr[pos] = c1 + k;
    }
    asm volatile("" ::: "memory");
  }
  out[blockIdx.x * BENCH_BLOCK + threadIdx.x] = local_arr[idx];
}

int main(int argc, char **argv) {
  if (argc < 4) return 1;
  const char *op = argv[1];
  int occ = atoi(argv[2]);
  int lds = atoi(argv[3]);
  int iters = (argc >= 5) ? atoi(argv[4]) : 2048;
  int grid = (BENCH_SE_CAP_GRID > 0 && occ >= 9) ? BENCH_SE_CAP_GRID : (BENCH_CUS * occ);
  int nthr = grid * BENCH_BLOCK;

  uint64_t *dout = nullptr;
  CHECK(hipMalloc(&dout, (size_t)nthr * 8));
  uint32_t *dout32 = reinterpret_cast<uint32_t*>(dout);

  auto launch = [&]() {
    if (!strcmp(op, "c3_base32")) hipLaunchKernelGGL(k_c3_base32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "sel_i32_vv")) hipLaunchKernelGGL(k_sel_i32_vv, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "sel_i32_vc_noninl")) hipLaunchKernelGGL(k_sel_i32_vc_noninl, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "sel_i64_vv")) hipLaunchKernelGGL(k_sel_i64_vv, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout, iters, 13ULL, 7ULL);
    else if (!strcmp(op, "sel_i1_vv")) hipLaunchKernelGGL(k_sel_i1_vv, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "sel_i1_vv_base")) hipLaunchKernelGGL(k_sel_i1_vv_base, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "sel_i1_vc")) hipLaunchKernelGGL(k_sel_i1_vc, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "flip_xor")) hipLaunchKernelGGL(k_flip_xor, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "br_base")) hipLaunchKernelGGL(k_br_base, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 0u);
    else if (!strcmp(op, "br_1way_div")) hipLaunchKernelGGL(k_br_1way, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 0u);
    else if (!strcmp(op, "br_1way_unif")) hipLaunchKernelGGL(k_br_1way, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 1u);
    else if (!strcmp(op, "br_2way_base")) hipLaunchKernelGGL(k_br_2way_base, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 0u);
    else if (!strcmp(op, "br_2way_div")) hipLaunchKernelGGL(k_br_2way, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 0u);
    else if (!strcmp(op, "br_2way_unif")) hipLaunchKernelGGL(k_br_2way, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 1u);
    else if (!strcmp(op, "safe_rmw_32")) hipLaunchKernelGGL(k_safe_rmw_32, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else if (!strcmp(op, "safe_rmw_32_base")) hipLaunchKernelGGL(k_safe_rmw_32_base, dim3(grid), dim3(BENCH_BLOCK), lds, 0, dout32, iters, 13u, 7u);
    else { fprintf(stderr, "Unknown op %s\n", op); exit(2); }
  };
#if BENCH_USE_HIPEVENT
  hipEvent_t ev0, ev1;
  CHECK(hipEventCreate(&ev0));
  CHECK(hipEventCreate(&ev1));
  for (int r = 0; r < 7; ++r) {
    CHECK(hipEventRecord(ev0));
    launch();
    CHECK(hipEventRecord(ev1));
    CHECK(hipEventSynchronize(ev1));
    float ms = 0.0f;
    CHECK(hipEventElapsedTime(&ms, ev0, ev1));
    if (r >= 2) printf("SAMPLE_NS %.3f\n", (double)ms * 1e6);
  }
  CHECK(hipEventDestroy(ev0));
  CHECK(hipEventDestroy(ev1));
#else
  for (int r = 0; r < 4; ++r) { launch(); CHECK(hipDeviceSynchronize()); }
#endif
  CHECK(hipFree(dout));
  return 0;
}
"""


def run_rocprof(exe: Path, args, work_dir: Path, pmc_path: Path, tag: str, reuse: bool = False):
    out_csv = work_dir / f"{tag}.csv"
    if not (reuse and out_csv.exists() and out_csv.stat().st_size > 100):
        cmd = [ROCPROF, "-i", str(pmc_path), "-o", str(out_csv), str(exe)] + [str(a) for a in args]
        p = subprocess.run(cmd, cwd=str(work_dir), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=180)
        if p.returncode != 0:
            raise RuntimeError(f"rocprof failed ({tag}): {p.stderr[-600:]}")
    rows = []
    with open(out_csv) as f:
        for r in csv.DictReader(f):
            rows.append(r)
    # Skip 1st warmup dispatch, take median of dispatches 1..3
    meas = rows[1:] if len(rows) >= 2 else rows
    def med(col):
        vals = [float(r[col]) for r in meas if col in r and r[col]]
        return statistics.median(vals) if vals else 0.0
    return {
        "grbm": med("GRBM_GUI_ACTIVE"),
        "waves": med("SQ_WAVES"),
        "valu": med("SQ_INSTS_VALU"),
        "salu": med("SQ_INSTS_SALU"),
        "lds": med("SQ_INSTS_LDS"),
        "vmem_rd": med("SQ_INSTS_VMEM_RD"),
        "vmem_wr": med("SQ_INSTS_VMEM_WR"),
        "l2_hit": med("L2CacheHit"),
        "grbm_samples": [float(r["GRBM_GUI_ACTIVE"]) for r in meas if "GRBM_GUI_ACTIVE" in r],
        "vgpr": int(meas[0].get("arch_vgpr", 0)) if meas else 0,
        "sgpr": int(meas[0].get("sgpr", 0)) if meas else 0,
        "scr": int(meas[0].get("scr", 0)) if meas else 0,
        "lds_alloc": int(meas[0].get("lds", 0)) if meas else 0,
    }


GLOBAL_META = {}
GLOBAL_CLK_GHZ = {}

def lookup_meta(op_name: str):
    ksub = f"k_{op_name}"
    if op_name.startswith("load_g_"):
        ksub = "k_load_g_64" if op_name.endswith("_64") else "k_load_g_32"
    elif op_name.startswith("atomic_g_"):
        ksub = "k_atomic_g_64" if op_name.endswith("_64") else "k_atomic_g_32"
    elif op_name.startswith("br_1way_"):
        ksub = "k_br_1way"
    elif op_name.startswith("br_2way_") and op_name != "br_2way_base":
        ksub = "k_br_2way"
    for sym, m in GLOBAL_META.items():
        if ksub in sym:
            return m
    return {"vgpr": 16, "sgpr": 32, "static_lds": 0, "spill": 0}

def run_hipevent(topo, exe: Path, args, work_dir: Path, tag: str):
    op_name = str(args[0])
    occ = int(args[1])
    lds = int(args[2])
    cmd = [str(exe)] + [str(a) for a in args]
    p = subprocess.run(cmd, cwd=str(work_dir), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=180)
    if p.returncode != 0:
        raise RuntimeError(f"bench failed ({tag}): {p.stderr[-400:]}\n{p.stdout[-200:]}")
    samples = [float(ln.split()[1]) for ln in p.stdout.splitlines() if ln.startswith("SAMPLE_NS ")]
    if not samples:
        raise RuntimeError(f"No SAMPLE_NS parsed for {tag}: {p.stdout[-200:]}")
    med_ns = statistics.median(samples)
    meta = lookup_meta(op_name)
    clk_ghz = GLOBAL_CLK_GHZ.get(occ, GLOBAL_CLK_GHZ.get(4, 1.80))
    grbm_cyc = med_ns * clk_ghz
    grid = topo["se_cap_grid"] if (topo["se_cap_grid"] > 0 and occ >= 9) else (topo["num_cus"] * occ)
    waves = float(grid * topo["waves_per_blk"])
    return {
        "grbm": grbm_cyc, "ns": med_ns, "clk_ghz": clk_ghz, "waves": waves,
        "valu": 0.0, "salu": 0.0, "lds": 0.0, "vmem_rd": 0.0, "vmem_wr": 0.0, "l2_hit": 0.0,
        "grbm_samples": [s * clk_ghz for s in samples],
        "vgpr": meta["vgpr"], "sgpr": meta["sgpr"], "scr": meta["spill"],
        "lds_alloc": max(lds, meta["static_lds"]),
    }

def main():
    global ARCH, NUM_CUS, SIMDS_PER_CU, TOTAL_SIMDS, OCC_GRID, LDS_FOR_OCC
    ap = argparse.ArgumentParser(description="Auto-detecting AMDGPU cycle calibration microbenchmark suite.")
    ap.add_argument("--gpu-index", type=int, default=0, help="GPU index in KFD topology (default: 0)")
    ap.add_argument("--timer", choices=["auto", "rocprof", "hipevent"], default="auto",
                    help="Timing backend: auto (rocprof on GCN/CDNA, hipevent+SCLK on RDNA), rocprof, or hipevent")
    ap.add_argument("--print-topology", action="store_true", help="Print auto-detected GPU topology and exit")
    ap.add_argument("--work-dir", default=None)
    ap.add_argument("--out-json", default=None)
    ap.add_argument("--only", default="all", help="all, c1, c2, c3")
    ap.add_argument("--reuse-csv", action="store_true", help="Reuse valid existing CSVs for rocprof mode")
    ap.add_argument("--case", help="Run one operation name within --only")
    args = ap.parse_args()

    topo = detect_amdgpu_topology(args.gpu_index)
    ARCH = topo["arch"]
    NUM_CUS = topo["num_cus"]
    SIMDS_PER_CU = topo["simds_per_cu"]
    TOTAL_SIMDS = topo["total_simds"]
    OCC_GRID = topo["occ_grid"]
    LDS_FOR_OCC = topo["lds_for_occ"]

    use_hipevent = (args.timer == "hipevent") or (args.timer == "auto" and (topo["is_rdna"] or not Path(ROCPROF).exists()))
    print(f"[AUTO-DETECT] arch={ARCH} ({'RDNA' if topo['is_rdna'] else 'GCN/CDNA'}), "
          f"CUs={NUM_CUS}, SIMDs/CU={SIMDS_PER_CU} (total={TOTAL_SIMDS}), "
          f"LDS={topo['lds_kb']}KB, L1={topo['l1_kb']}KB, L2={topo['l2_kb']}KB, L3/MALL={topo['l3_kb']}KB, "
          f"block={topo['block_size']}, occ_grid={OCC_GRID}, timer={'hipevent' if use_hipevent else 'rocprof'}", flush=True)
    if args.print_topology:
        print(json.dumps(topo, indent=2))
        return
    if not args.out_json:
        ap.error("--out-json is required unless --print-topology is set")

    wdir = Path(args.work_dir or f"/tmp/cycle_microbench_{ARCH}")
    wdir.mkdir(parents=True, exist_ok=True)
    pmc = wdir / "pmc.txt"
    pmc.write_text(
        "pmc: GRBM_GUI_ACTIVE SQ_WAVES SQ_INSTS_VALU SQ_INSTS_SALU SQ_INSTS_LDS SQ_INSTS_VMEM_RD SQ_INSTS_VMEM_WR\n"
        "pmc: L2CacheHit\n"
    )

    def build(name, src_text):
        sp = wdir / f"{name}.hip.cpp"
        sp.write_text(src_text)
        exe = wdir / name
        sdir = wdir / f"{name}_temps"
        sdir.mkdir(exist_ok=True)
        defs = [
            f"-DBENCH_BLOCK={topo['block_size']}",
            f"-DBENCH_CUS={topo['num_cus']}",
            f"-DBENCH_SE_CAP_GRID={topo['se_cap_grid']}",
            f"-DBENCH_WAVES_PER_BLK={topo['waves_per_blk']}",
            f"-DBENCH_RDNA={1 if topo['is_rdna'] else 0}",
            f"-DBENCH_L1_LINES={topo['l1_lines']}",
            f"-DBENCH_L2_LINES={topo['l2_lines']}",
            f"-DBENCH_MALL_LINES={max(1, topo['mall_lines'])}",
            f"-DBENCH_VRAM_LINES={topo['vram_lines']}",
            f"-DBENCH_USE_HIPEVENT={1 if use_hipevent else 0}",
        ]
        cmd = [HIPCC, "-O3", f"--offload-arch={ARCH}"]
        if topo["is_rdna"]:
            cmd.append("-mwavefrontsize64")
        cmd += defs + ["-save-temps", str(sp), "-o", str(exe)]
        subprocess.run(cmd, cwd=str(sdir), check=True)
        s_files = list(sdir.glob(f"*{ARCH}*.s"))
        meta = parse_s_metadata(s_files[0]) if s_files else {}
        GLOBAL_META.update(meta)
        return exe, meta

    def measure(exe, m_args, tag, reuse=False):
        if use_hipevent:
            return run_hipevent(topo, exe, m_args, wdir, tag)
        return run_rocprof(exe, m_args, wdir, pmc, tag, reuse=reuse)

    results = {"arch": ARCH, "topology": topo, "cus": NUM_CUS, "simds_per_cu": SIMDS_PER_CU, "occ_grid": OCC_GRID,
               "timer": "hipevent" if use_hipevent else "rocprof",
               "c1": {}, "c2": {}, "c3": {}, "isa_meta": {}}

    exe1_cal = None
    if use_hipevent:
        exe1_cal, meta1_cal = build("bench_c1", C1_HEADER)
        results["isa_meta"]["c1"] = meta1_cal
        base_cyc = topo["wave64_base_cycles"]
        print(f"=== Self-Calibrating {ARCH} Effective SCLK via and_i32 ({base_cyc:.1f} cyc/Wave64) ===", flush=True)
        cal_iters = 4096
        for occ in OCC_GRID:
            lds = LDS_FOR_OCC[occ]
            m_base = measure(exe1_cal, ["base_u32", occ, lds, cal_iters], f"cal_base_o{occ}")
            m_xor  = measure(exe1_cal, ["and_i32", occ, lds, cal_iters], f"cal_xor_o{occ}")
            m_salu = measure(exe1_cal, ["salu_add32", occ, lds, cal_iters], f"cal_salu_o{occ}")
            dt_xor  = max(1.0, m_xor["ns"] - m_base["ns"])
            dt_salu = max(1.0, m_salu["ns"] - m_base["ns"])
            o_waves = m_xor["waves"] / TOTAL_SIMDS
            exp_cyc = float(64 * cal_iters * o_waves * base_cyc)
            clk_ghz = exp_cyc / dt_xor
            GLOBAL_CLK_GHZ[occ] = clk_ghz
            salu_cyc = (dt_salu * clk_ghz) / (o_waves * 64 * cal_iters)
            print(f"  O={occ}: eff_SCLK={clk_ghz*1000:.1f} MHz  (cross-check salu_add32={salu_cyc:.3f} cyc/op)", flush=True)
        results["calibrated_sclk_ghz"] = {str(k): round(v, 4) for k, v in GLOBAL_CLK_GHZ.items()}

    # ---- C1: Compute & Store Throughput ----
    if args.only in ("all", "c1"):
        exe1, meta1 = (exe1_cal, results["isa_meta"]["c1"]) if exe1_cal else build("bench_c1", C1_HEADER)
        results["isa_meta"]["c1"] = meta1
        # (op_name, base_name, ops_per_iter, iters, occ_list)
        c1_cases = [
            ("add_i32",            "base_u32", 64, 2048, OCC_GRID),
            ("and_i32",            "base_u32", 64, 2048, OCC_GRID),
            ("mul_i32",            "base_u32", 64, 2048, OCC_GRID),
            ("fadd_f32",           "base_f32", 64, 2048, OCC_GRID),
            ("fmul_f32",           "base_f32", 64, 2048, OCC_GRID),
            ("fma_f32",            "base_f32", 64, 2048, OCC_GRID),
            ("min_f32_ieee",       "base_f32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("fadd_f16",           "base_f32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("add_i64",            "base_u64", 64, 1024, OCC_GRID),
            ("shl_i64",            "base_u64", 64, 1024, [1, 4, OCC_GRID[-1]]),
            ("mul_i64",            "base_u64", 32, 1024, OCC_GRID),
            ("fadd_f64",           "base_f64", 32, 1024, OCC_GRID),
            ("fmul_f64",           "base_f64", 32, 1024, OCC_GRID),
            ("fma_f64",            "base_f64", 32, 1024, OCC_GRID),
            ("fdiv_f32",           "base_f32", 16, 1024, OCC_GRID),
            ("fdiv_f64",           "base_f64", 16, 512,  OCC_GRID),
            ("frem_f32",           "base_f32", 8,  256,  [1, 4, 8]),
            ("frem_f64",           "base_f64", 8,  256,  [1, 4, 8]),
            ("udiv_i32",           "base_u32", 16, 512,  [1, 4, 8]),
            ("sdiv_i32",           "base_u32", 16, 512,  [1, 4, 8]),
            ("urem_i32",           "base_u32", 16, 512,  [1, 4, 8]),
            ("srem_i32",           "base_u32", 16, 512,  [1, 4, 8]),
            ("udiv_i64",           "base_u64", 4,  256,  [1, 4]),
            ("sdiv_i64",           "base_u64", 4,  256,  [1, 4]),
            ("sqrt_f32",           "base_f32", 16, 1024, [1, 4, OCC_GRID[-1]]),
            ("sqrt_f64",           "base_f64", 16, 512,  [1, 4, 8]),
            ("exp2_f32",           "base_f32", 16, 1024, [1, 4, OCC_GRID[-1]]),
            ("log2_f32",           "base_f32", 16, 1024, [1, 4, OCC_GRID[-1]]),
            ("exp_f32",            "base_f32", 16, 1024, [1, 4, OCC_GRID[-1]]),
            ("log_f32",            "base_f32", 16, 1024, [1, 4, OCC_GRID[-1]]),
            ("sin_f32",            "base_f32", 8,  512,  [1, 4, 8]),
            ("cos_f32",            "base_f32", 8,  512,  [1, 4, 8]),
            ("pow_f32",            "base_f32", 8,  512,  [1, 4, 8]),
            ("exp_f64",            "base_f64", 8,  256,  [1, 4]),
            ("log_f64",            "base_f64", 8,  256,  [1, 4]),
            ("sin_f64",            "base_f64", 8,  256,  [1, 4]),
            ("cos_f64",            "base_f64", 8,  256,  [1, 4]),
            ("icmp_i32",           "base_u32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("fcmp_f32",           "base_f32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("fptosi_f32_i32",     "base_u32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("sitofp_i32_f32",     "base_u32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("fpext_trunc_f32_f64","base_f32", 64, 2048, [1, 4, OCC_GRID[-1]]),
            ("fptosi_f64_i64",     "base_u64", 16, 1024, [1, 4, 8]),
            ("sitofp_i64_f64",     "base_u64", 16, 1024, [1, 4, 8]),
            ("salu_add32",         "base_u32", 64, 2048, OCC_GRID),
            ("salu_mul32",         "base_u32", 64, 2048, OCC_GRID),
            ("store_lds_32",       "base_u32", 32, 1024, OCC_GRID),
            ("store_lds_64",       "base_u64", 32, 1024, OCC_GRID),
            ("store_global_32",    "base_u32", 16, 512,  OCC_GRID),
            ("store_global_64",    "base_u64", 16, 512,  OCC_GRID),
        ]
        # Cache base runs by (base_name, occ, iters)
        base_cache = {}
        def get_base1(bname, occ, iters):
            key = (bname, occ, iters)
            if key not in base_cache:
                base_cache[key] = measure(exe1, [bname, occ, LDS_FOR_OCC[occ], iters], f"c1_{bname}_o{occ}_i{iters}", reuse=args.reuse_csv)
            return base_cache[key]

        for op, bname, k_ops, iters, occs in c1_cases:
            if args.case and op != args.case:
                continue
            results["c1"][op] = {}
            N = k_ops * iters
            for occ in occs:
                lds = LDS_FOR_OCC[occ]
                m_t = measure(exe1, [op, occ, lds, iters], f"c1_{op}_o{occ}", reuse=args.reuse_csv)
                o_hw = hw_occ_for_topo(topo, m_t["vgpr"], m_t["sgpr"], max(lds, m_t["lds_alloc"]))
                o_eff = min(occ, o_hw)
                m_b = get_base1(bname, o_eff, iters)
                # If target capped occupancy below requested occ, rerun target at o_eff for exact 1-batch match
                if o_eff < occ:
                    m_t = measure(exe1, [op, o_eff, LDS_FOR_OCC[o_eff], iters], f"c1_{op}_oe{o_eff}", reuse=args.reuse_csv)
                o_waves = m_t["waves"] / TOTAL_SIMDS
                d_cyc = max(0.0, m_t["grbm"] - m_b["grbm"])
                cyc_per_op = d_cyc / (o_waves * N)
                results["c1"][op][str(occ)] = {
                    "o_req": occ, "o_eff": round(o_waves, 3), "waves": m_t["waves"],
                    "vgpr": m_t["vgpr"], "sgpr": m_t["sgpr"], "scr": m_t["scr"],
                    "grbm_t": m_t["grbm"], "grbm_b": m_b["grbm"],
                    "cyc_per_op": round(cyc_per_op, 3),
                    "d_valu_per_op": round((m_t["valu"] - m_b["valu"]) / (m_t["waves"] * N), 3),
                    "d_salu_per_op": round((m_t["salu"] - m_b["salu"]) / (m_t["waves"] * N), 3),
                }
            vals = [results["c1"][op][str(o)]["cyc_per_op"] for o in occs]
            print(f"[C1] {op:22s}: " + " ".join(f"O{o}={results['c1'][op][str(o)]['cyc_per_op']:.2f}" for o in occs), flush=True)

    # ---- C2: Latency-Exposed Load & Atomic ----
    if args.only in ("all", "c2"):
        exe2, meta2 = build("bench_c2", C2_SRC)
        results["isa_meta"]["c2"] = meta2
        c2_cases = [
            ("load_lds_32",    32, 1024),
            ("load_lds_64",    32, 1024),
            ("atomic_lds_32",  32, 1024),
            ("atomic_lds_64",  32, 1024),
            ("load_g_l1_32",   16, 1024),
            ("load_g_l1_64",   16, 1024),
            ("load_g_l2_32",   16, 512),
            ("load_g_l2_64",   16, 512),
            ("atomic_g_l2_32", 16, 512),
            ("atomic_g_l2_64", 16, 512),
            *( [("load_g_mall_32", 16, 256), ("load_g_mall_64", 16, 256)] if topo["has_mall"] else [] ),
            ("load_g_hbm_32",  16, 128 if topo["has_mall"] else 256),
            ("load_g_hbm_64",  16, 128 if topo["has_mall"] else 256),
            ("atomic_g_hbm_32",16, 128 if topo["has_mall"] else 256),
        ]
        b2_cache = {}
        def get_base2(occ, iters):
            key = (occ, iters)
            if key not in b2_cache:
                b2_cache[key] = measure(exe2, ["lat_base32", occ, LDS_FOR_OCC[occ], iters], f"c2_base_o{occ}_i{iters}", reuse=(args.reuse_csv and occ <= 8))
            return b2_cache[key]

        for op, k_ops, iters in c2_cases:
            if args.case and op != args.case:
                continue
            results["c2"][op] = {}
            N = k_ops * iters
            for occ in OCC_GRID:
                lds = LDS_FOR_OCC[occ]
                m_t = measure(exe2, [op, occ, lds, iters], f"c2_{op}_o{occ}", reuse=(args.reuse_csv and occ <= 8))
                o_hw = hw_occ_for_topo(topo, m_t["vgpr"], m_t["sgpr"], max(lds, m_t["lds_alloc"]))
                o_eff = min(occ, o_hw)
                m_b = get_base2(o_eff, iters)
                o_waves = m_t["waves"] / TOTAL_SIMDS
                d_cyc = max(0.0, m_t["grbm"] - m_b["grbm"])
                cyc_per_op = d_cyc / (o_waves * N)
                results["c2"][op][str(occ)] = {
                    "o_req": occ, "o_eff": round(o_waves, 3), "waves": m_t["waves"],
                    "vgpr": m_t["vgpr"], "sgpr": m_t["sgpr"], "scr": m_t["scr"],
                    "l2_hit": round(m_t["l2_hit"], 2),
                    "grbm_t": m_t["grbm"], "grbm_b": m_b["grbm"],
                    "cyc_per_op": round(cyc_per_op, 3),
                }
            print(f"[C2] {op:18s}: " + " ".join(f"O{o}={results['c2'][op][str(o)]['cyc_per_op']:.1f}" for o in OCC_GRID)
                  + f"  (L2Hit@O4={results['c2'][op]['4']['l2_hit']:.1f}%)", flush=True)

    # ---- C3: Select (sigma), Branches (kappa1/kappa2), R2R/B2R Structural ----
    if args.only in ("all", "c3"):
        exe3, meta3 = build("bench_c3", C3_SRC)
        results["isa_meta"]["c3"] = meta3
        c3_cases = [
            ("sel_i32_vv",        "c3_base32",        64, 2048, [1, 4, OCC_GRID[-1]]),
            ("sel_i32_vc_noninl", "c3_base32",        64, 2048, [1, 4, OCC_GRID[-1]]),
            ("sel_i64_vv",        "c3_base32",        64, 2048, [1, 4, OCC_GRID[-1]]),
            ("sel_i1_vv",         "sel_i1_vv_base",   16, 2048, [1, 4, OCC_GRID[-1]]),
            ("sel_i1_vc",         "c3_base32",        64, 2048, [1, 4, OCC_GRID[-1]]),
            ("flip_xor",          "c3_base32",        64, 2048, [1, 4, OCC_GRID[-1]]),
            ("br_1way_div",       "br_base",          16, 2048, OCC_GRID),
            ("br_1way_unif",      "br_base",          16, 2048, OCC_GRID),
            ("br_2way_div",       "br_2way_base",     16, 2048, OCC_GRID),
            ("br_2way_unif",      "br_base",          16, 2048, OCC_GRID),
            ("safe_rmw_32",       "safe_rmw_32_base", 16, 1024, OCC_GRID),
        ]
        b3_cache = {}
        def get_base3(bname, occ, iters):
            key = (bname, occ, iters)
            if key not in b3_cache:
                b3_cache[key] = measure(exe3, [bname, occ, LDS_FOR_OCC[occ], iters], f"c3_{bname}_o{occ}_i{iters}")
            return b3_cache[key]

        for op, bname, k_ops, iters, occs in c3_cases:
            if args.case and op != args.case:
                continue
            results["c3"][op] = {}
            N = k_ops * iters
            for occ in occs:
                lds = LDS_FOR_OCC[occ]
                m_t = measure(exe3, [op, occ, lds, iters], f"c3_{op}_o{occ}")
                o_hw = hw_occ_for_topo(topo, m_t["vgpr"], m_t["sgpr"], max(lds, m_t["lds_alloc"]))
                o_eff = min(occ, o_hw)
                if o_eff < occ:
                    m_t = measure(exe3, [op, o_eff, LDS_FOR_OCC[o_eff], iters], f"c3_{op}_oe{o_eff}")
                m_b = get_base3(bname, o_eff, iters)
                o_waves = m_t["waves"] / TOTAL_SIMDS
                d_cyc = m_t["grbm"] - m_b["grbm"]
                cyc_per_op = d_cyc / (o_waves * N)
                results["c3"][op][str(occ)] = {
                    "o_req": occ, "o_eff": round(o_waves, 3), "waves": m_t["waves"],
                    "vgpr": m_t["vgpr"], "sgpr": m_t["sgpr"], "scr": m_t["scr"],
                    "grbm_t": m_t["grbm"], "grbm_b": m_b["grbm"],
                    "cyc_per_op": round(cyc_per_op, 3),
                    "d_valu_per_op": round((m_t["valu"] - m_b["valu"]) / (m_t["waves"] * N), 3),
                    "d_salu_per_op": round((m_t["salu"] - m_b["salu"]) / (m_t["waves"] * N), 3),
                }
            print(f"[C3] {op:20s}: " + " ".join(f"O{o}={results['c3'][op][str(o)]['cyc_per_op']:.2f}" for o in occs), flush=True)

    if args.case and not any(results[g] for g in ("c1", "c2", "c3")):
        ap.error("unknown case for --only")
    Path(args.out_json).write_text(json.dumps(results, indent=2))
    print(f"SAVED -> {args.out_json}")


if __name__ == "__main__":
    main()
