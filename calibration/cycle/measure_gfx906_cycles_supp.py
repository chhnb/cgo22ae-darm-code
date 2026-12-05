#!/usr/bin/env python3
# Measures additional casts, compares, scratch accesses, GEPs and pointer selects.
# Supplements the cycles opcode weights and kLoadScratch32Cycles evidence.
"""
Supplemental Stage C microbenchmarks (gfx906) for remaining ops that were folded
or omitted in the main sweep:
  - salu_add32 (with proper SALU-only base loop so delta > 0)
  - fpext_f32_f64 (v_cvt_f64_f32), fptrunc_f64_f32 (v_cvt_f32_f64)
  - fcmp_f64 (v_cmp_lt_f64), icmp_i32_pure, fcmp_f32_pure
  - zext_i1_i32, trunc_i32_i1, gep_var_as3, gep_var_as1
  - store_scratch_32, load_scratch_32
  - sel_ptr_as3_vv, sel_ptr_as3_vc (constant LDS pointer select)
"""
import argparse
import csv, json, statistics, subprocess
from pathlib import Path

HIPCC = "/opt/rocm/bin/hipcc"
ROCPROF = "/opt/rocm/bin/rocprof"
ARCH = "gfx906"
LDS_FOR_OCC = {1: 33024, 2: 22016, 3: 16640, 4: 13312, 5: 11264, 6: 9472, 7: 8448, 8: 7424, 9: 6656, 10: 4096}
GFX906_VGPR_TIERS = [(24,10),(28,9),(32,8),(36,7),(40,6),(48,5),(64,4),(84,3),(128,2),(256,1)]

def hw_occ(vgpr, sgpr, lds):
    wv = next((w for lim, w in GFX906_VGPR_TIERS if vgpr <= lim), 1)
    ws = min(10, 800 // max(16, ((max(1, sgpr) + 15) // 16) * 16))
    wl = 10 if lds <= 0 else min(10, 65536 // lds)
    return max(1, min(wv, ws, wl))

SRC = r"""
#include <hip/hip_runtime.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { hipError_t e = (x); if (e != hipSuccess) { \
  fprintf(stderr, "HIP err %d at %d\n", (int)e, __LINE__); exit(1); } } while(0)

__launch_bounds__(256)
__global__ void k_sbase(uint32_t *out, int iters, uint32_t c1, uint32_t c2) {
  uint32_t s0 = c1, s1 = c1 + 1, s2 = c1 + 2, s3 = c1 + 3;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+s"(s0), "+s"(s1), "+s"(s2), "+s"(s3));
  }
  out[blockIdx.x * 256 + threadIdx.x] = s0 ^ s1 ^ s2 ^ s3;
}

__launch_bounds__(256)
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
  out[blockIdx.x * 256 + threadIdx.x] = s0 ^ s1 ^ s2 ^ s3;
}

__launch_bounds__(256)
__global__ void k_vbase(uint64_t *out, int iters, uint32_t c1) {
  double d0 = c1 + threadIdx.x * 1e-4, d1 = c1 + 1.1;
  float f0 = c1 + threadIdx.x * 1e-4f, f1 = c1 + 1.1f;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    asm volatile("" : "+v"(d0), "+v"(d1), "+v"(f0), "+v"(f1));
  }
  out[blockIdx.x * 256 + threadIdx.x] = (uint64_t)(d0 + d1 + f0 + f1);
}

__launch_bounds__(256)
__global__ void k_fpext_f32_f64(uint64_t *out, int iters, uint32_t c1) {
  double d0 = 0.0, d1 = 0.0;
  float f0 = c1 + threadIdx.x * 1e-4f, f1 = c1 + 1.1f;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("v_cvt_f64_f32_e32 %0, %2\n\tv_cvt_f64_f32_e32 %1, %3\n\t"
                   : "=v"(d0), "=v"(d1) : "v"(f0), "v"(f1));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = (uint64_t)(d0 + d1);
}

__launch_bounds__(256)
__global__ void k_fptrunc_f64_f32(uint64_t *out, int iters, uint32_t c1) {
  double d0 = c1 + threadIdx.x * 1e-4, d1 = c1 + 1.1;
  float f0 = 0.0f, f1 = 0.0f;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("v_cvt_f32_f64_e32 %0, %2\n\tv_cvt_f32_f64_e32 %1, %3\n\t"
                   : "=v"(f0), "=v"(f1) : "v"(d0), "v"(d1));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = (uint64_t)(f0 + f1);
}

__launch_bounds__(256)
__global__ void k_fcmp_f64(uint64_t *out, int iters, uint32_t c1) {
  double d0 = c1 + threadIdx.x * 1e-4, d1 = c1 + 1.1;
  uint64_t m0 = 0, m1 = 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("v_cmp_lt_f64_e64 %0, %2, %3\n\tv_cmp_lt_f64_e64 %1, %3, %2\n\t"
                   : "=s"(m0), "=s"(m1) : "v"(d0), "v"(d1));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = m0 ^ m1;
}

__launch_bounds__(256)
__global__ void k_icmp_pure(uint64_t *out, int iters, uint32_t c1) {
  uint32_t a = c1 + threadIdx.x, b = c1 + 7u;
  uint64_t m0 = 0, m1 = 0;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("v_cmp_lt_u32_e64 %0, %2, %3\n\tv_cmp_gt_u32_e64 %1, %2, %3\n\t"
                   : "=s"(m0), "=s"(m1) : "v"(a), "v"(b));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = m0 ^ m1;
}

__launch_bounds__(256)
__global__ void k_gep_var_as3(uint64_t *out, int iters, uint32_t c1) {
  uint32_t x0 = threadIdx.x, x1 = threadIdx.x + 1, base = c1;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile("v_lshl_add_u32 %0, %0, 2, %2\n\tv_lshl_add_u32 %1, %1, 2, %2\n\t"
                   : "+v"(x0), "+v"(x1) : "v"(base));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = x0 ^ x1;
}

__launch_bounds__(256)
__global__ void k_gep_var_as1(uint64_t *out, int iters, uint32_t c1) {
  uint64_t idx0 = threadIdx.x + c1, idx1 = threadIdx.x + c1 + 1;
  uint64_t p0 = (uint64_t)out, p1 = (uint64_t)out;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      p0 = (uint64_t)((uint32_t*)p0 + (idx0 & 15ULL));
      p1 = (uint64_t)((uint32_t*)p1 + (idx1 & 15ULL));
      asm volatile("" : "+v"(p0), "+v"(p1));
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = p0 ^ p1;
}

// Constant-pointer select: v_mov_b32 imm + v_cndmask_b32
__launch_bounds__(256)
__global__ void k_sel_ptr_vc(uint64_t *out, int iters, uint32_t c1) {
  uint32_t x0 = threadIdx.x + c1, x1 = threadIdx.x + c1 + 5u;
  uint64_t mask = 0;
  asm volatile("v_cmp_ne_u32_e64 %0, 0, %1\n\t" : "=s"(mask) : "v"(threadIdx.x & 1u));
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 16; ++k) {
      asm volatile(
        "v_mov_b32_e32 v10, 0x13fc\n\t"
        "v_cndmask_b32_e64 %0, %0, v10, %2\n\t"
        "v_mov_b32_e32 v11, 0x0ffc\n\t"
        "v_cndmask_b32_e64 %1, %1, v11, %2\n\t"
        : "+v"(x0), "+v"(x1) : "s"(mask) : "v10", "v11");
    }
  }
  out[blockIdx.x * 256 + threadIdx.x] = x0 ^ x1;
}

// Scratch load (coalesced uniform-offset pointer chase on 64-elem private array -> real buffer_load_dword, scr=272)
__launch_bounds__(256)
__global__ void k_load_scratch_32(uint64_t *out, int iters, uint32_t c1) {
  uint32_t arr[64];
  for (int j = 0; j < 64; ++j) arr[j] = (j + 3u) & 63u;
  uint32_t idx = c1 & 63u;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 64; ++k) idx = arr[idx];
    asm volatile("" : "+v"(idx) : : "memory");
  }
  out[blockIdx.x * 256 + threadIdx.x] = idx;
}

__launch_bounds__(256)
__global__ void k_store_scratch_32(uint64_t *out, int iters, uint32_t c1) {
  uint32_t arr[64];
  uint32_t idx = c1 & 63u;
  uint32_t v = threadIdx.x + c1;
  #pragma unroll 1
  for (int i = 0; i < iters; ++i) {
    #pragma unroll
    for (int k = 0; k < 64; ++k) arr[(idx + k) & 63u] = v + k;
    asm volatile("" : "+v"(v) : : "memory");
  }
  out[blockIdx.x * 256 + threadIdx.x] = arr[idx];
}

int main(int argc, char **argv) {
  if (argc < 4) return 1;
  const char *op = argv[1];
  int occ = atoi(argv[2]), lds = atoi(argv[3]), iters = (argc >= 5) ? atoi(argv[4]) : 2048;
  int grid = (occ >= 9) ? 512 : (60 * occ);
  uint64_t *dout = nullptr; CHECK(hipMalloc(&dout, (size_t)grid * 256 * 8));
  uint32_t *du32 = reinterpret_cast<uint32_t*>(dout);
  auto launch = [&]() {
    if (!strcmp(op, "sbase")) hipLaunchKernelGGL(k_sbase, dim3(grid), dim3(256), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "salu_add32")) hipLaunchKernelGGL(k_salu_add32, dim3(grid), dim3(256), lds, 0, du32, iters, 13u, 7u);
    else if (!strcmp(op, "vbase")) hipLaunchKernelGGL(k_vbase, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "fpext_f32_f64")) hipLaunchKernelGGL(k_fpext_f32_f64, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "fptrunc_f64_f32")) hipLaunchKernelGGL(k_fptrunc_f64_f32, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "fcmp_f64")) hipLaunchKernelGGL(k_fcmp_f64, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "icmp_pure")) hipLaunchKernelGGL(k_icmp_pure, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "gep_var_as3")) hipLaunchKernelGGL(k_gep_var_as3, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "gep_var_as1")) hipLaunchKernelGGL(k_gep_var_as1, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "sel_ptr_vc")) hipLaunchKernelGGL(k_sel_ptr_vc, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "load_scratch_32")) hipLaunchKernelGGL(k_load_scratch_32, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else if (!strcmp(op, "store_scratch_32")) hipLaunchKernelGGL(k_store_scratch_32, dim3(grid), dim3(256), lds, 0, dout, iters, 13u);
    else exit(2);
    CHECK(hipDeviceSynchronize());
  };
  for (int r = 0; r < 4; ++r) launch();
  CHECK(hipFree(dout));
  return 0;
}
"""

def run_rp(exe, args, wdir, pmc, tag):
    out = wdir / f"{tag}.csv"
    subprocess.run([ROCPROF, "-i", str(pmc), "-o", str(out), str(exe)] + [str(a) for a in args],
                   cwd=str(wdir), stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    rows = list(csv.DictReader(open(out)))[1:]
    return {
        "grbm": statistics.median(float(r["GRBM_GUI_ACTIVE"]) for r in rows),
        "waves": statistics.median(float(r["SQ_WAVES"]) for r in rows),
        "vgpr": int(rows[0]["arch_vgpr"]), "sgpr": int(rows[0]["sgpr"]), "lds": int(rows[0]["lds"]),
    }

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path, required=True)
    parser.add_argument("--out-json", type=Path, required=True)
    parser.add_argument("--case", help="Run one operation name")
    parser.add_argument("--occupancy", type=int, choices=LDS_FOR_OCC)
    args = parser.parse_args()
    wdir = args.work_dir.resolve()
    wdir.mkdir(parents=True, exist_ok=True)
    pmc = wdir / "pmc_supp.txt"
    pmc.write_text("pmc: GRBM_GUI_ACTIVE SQ_WAVES\n")
    sp = wdir / "bench_supp.hip.cpp"
    sp.write_text(SRC)
    exe = wdir / "bench_supp"
    subprocess.run([HIPCC, "-O3", f"--offload-arch={ARCH}", str(sp), "-o", str(exe)], check=True)

    cases = [
        ("salu_add32",      "sbase", 64, 2048, [1, 2, 4, 6, 8, 10]),
        ("fpext_f32_f64",   "vbase", 32, 2048, [1, 4, 10]),
        ("fptrunc_f64_f32", "vbase", 32, 2048, [1, 4, 10]),
        ("fcmp_f64",        "vbase", 32, 2048, [1, 4, 10]),
        ("icmp_pure",       "vbase", 32, 2048, [1, 4, 10]),
        ("gep_var_as3",     "vbase", 32, 2048, [1, 4, 10]),
        ("gep_var_as1",     "vbase", 32, 2048, [1, 4, 10]),
        ("sel_ptr_vc",      "vbase", 32, 2048, [1, 4, 10]),
        ("load_scratch_32", "vbase", 64, 256,  [1, 2, 4, 6, 8]),
        ("store_scratch_32","vbase", 64, 256,  [1, 2, 4, 6, 8]),
    ]
    if args.case:
        cases = [case for case in cases if case[0] == args.case]
        if not cases:
            parser.error("unknown case")
    bcache = {}
    out = {}
    for op, bname, k, iters, occs in cases:
        out[op] = {}
        N = k * iters
        requested_occs = [args.occupancy] if args.occupancy else occs
        for occ in requested_occs:
            mt = run_rp(exe, [op, occ, LDS_FOR_OCC[occ], iters], wdir, pmc, f"s_{op}_o{occ}")
            oe = min(occ, hw_occ(mt["vgpr"], mt["sgpr"], max(LDS_FOR_OCC[occ], mt["lds"])))
            if oe < occ:
                mt = run_rp(exe, [op, oe, LDS_FOR_OCC[oe], iters], wdir, pmc, f"s_{op}_oe{oe}")
            bk = (bname, oe, iters)
            if bk not in bcache:
                bcache[bk] = run_rp(exe, [bname, oe, LDS_FOR_OCC[oe], iters], wdir, pmc, f"s_{bname}_o{oe}_i{iters}")
            mb = bcache[bk]
            o_waves = mt["waves"] / 240.0
            c = max(0.0, mt["grbm"] - mb["grbm"]) / (o_waves * N)
            out[op][str(occ)] = {"o_eff": round(o_waves, 3), "vgpr": mt["vgpr"], "cyc_per_op": round(c, 3)}
        print(f"[SUPP] {op:18s}: " + " ".join(f"O{o}={out[op][str(o)]['cyc_per_op']:.2f}" for o in requested_occs), flush=True)
    args.out_json.write_text(json.dumps(out, indent=2))
    print("SUPP DONE")

if __name__ == "__main__":
    main()
