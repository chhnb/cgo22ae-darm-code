#!/usr/bin/env python3
"""Measure the marginal cost of retaining EXECZ in matched gfx906 guards.

Use the occupancy grid and GRBM normalization from the cycle calibration.
The masked control executes the same opcodes under the same lane masks, with
only the forward EXECZ skips omitted. The timings include the interaction of
branch issue and avoided empty-EXEC issue. No memory latency is assumed.
"""

import argparse
import csv
import itertools
import json
import re
import shlex
import statistics
import subprocess
from pathlib import Path

from measure_gfx906_cycles import GRID_FOR_OCC, LDS_FOR_OCC, gfx906_hw_occ

CONTENTS = ("alu", "lds", "global")
DISTRIBUTIONS = ("on", "off", "mixed")
OCCUPANCIES = (1, 2, 4, 6, 8, 10)
TOTAL_SIMDS = 240
SPECS = tuple(itertools.product((1, 2), CONTENTS, (0, 1))) + ((1, "alu", 2), (2, "alu", 2))


def run(args, log):
    args = list(map(str, args))
    log.with_suffix(log.suffix + ".argv").write_text(shlex.join(args) + "\n")
    with log.open("w") as file:
        subprocess.run(args, stdout=file, stderr=subprocess.STDOUT, check=True)


def instructions(ways, content, retained):
    target = {"alu": [], "lds": ["ds_write_b32 %[laddr], %[work]"],
              "global": ["global_store_dword %[gaddr], %[work], off"]}[content]
    body = ["v_add_u32_e32 %[work], 1, %[work]", *target]
    if retained == 2:
        return [".Lguard_loop_%=:", *body * ways, "s_sub_u32 %[n], %[n], 1", "s_cmp_lg_u32 %[n], 0",
                "s_cbranch_scc1 .Lguard_loop_%="]
    seq = [".Lguard_loop_%=:", "v_cmp_ne_u32_e64 s[30:31], 0, %[predicate]",
           "s_and_saveexec_b64 s[28:29], s[30:31]"]
    if retained:
        seq += ["s_cbranch_execz .Lafter_left_%="]
    seq += body + [".Lafter_left_%=:"]
    if ways == 2:
        seq += ["s_xor_b64 exec, exec, s[28:29]"]
        if retained:
            seq += ["s_cbranch_execz .Lafter_right_%="]
        seq += body + [".Lafter_right_%=:"]
    return seq + ["s_or_b64 exec, exec, s[28:29]", "s_sub_u32 %[n], %[n], 1", "s_cmp_lg_u32 %[n], 0",
                  "s_cbranch_scc1 .Lguard_loop_%="]


def kernel(ways, content, retained):
    name = f"g_{ways}_{content}_{retained}"
    asm = "\n".join(f'      "{op}\\n\\t"' for op in instructions(ways, content, retained))
    return f"""
extern "C" __global__ __launch_bounds__(256) void {name}(uint32_t *out, uint32_t *mem,
                                                          uint32_t n, uint32_t mode) {{
  extern __shared__ uint32_t shared[];
  const uint32_t tid = threadIdx.x;
  const uint32_t id = blockIdx.x * 256 + tid;
  uint32_t work = 1;
  const uint32_t condition = mode == 2 ? tid & 1 : mode == 0;
  const uint32_t localAddress = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&shared[tid]));
  const bool isLDS = {str(content == 'lds').lower()};
  if (isLDS)
    shared[tid] = 0;
  asm volatile(
{asm}
      : [work] "+&v"(work), [n] "+&s"(n)
      : [predicate] "v"(condition), [laddr] "v"(localAddress), [gaddr] "v"(&mem[id])
      : "s28", "s29", "s30", "s31", "scc", "memory");
  if (isLDS) {{
    asm volatile("s_waitcnt lgkmcnt(0)" ::: "memory");
    mem[id] = shared[tid];
  }}
  out[id] = work;
}}
"""


def build_source():
    spec = SPECS
    kernels = "\n".join(kernel(*case) for case in spec)
    dispatch = "\n".join(f"    case {i}: g_{w}_{c}_{r}<<<grid, 256, lds>>>(out, mem, n, mode); break;"
                         for i, (w, c, r) in enumerate(spec))
    return r'''
#include <hip/hip_runtime.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (auto rc = (x); rc != hipSuccess) { \
  std::fprintf(stderr, "%s: %s\n", #x, hipGetErrorString(rc)); std::exit(1); \
} } while (false)
''' + kernels + r'''
int main(int argc, char **argv) {
  if (argc != 5) return 2;
  const unsigned grid = std::atoi(argv[1]), lds = std::atoi(argv[2]);
  const unsigned n = std::atoi(argv[3]), repeats = std::atoi(argv[4]);
  const size_t size = grid * 256, bytes = size * sizeof(uint32_t);
  uint32_t *out = nullptr, *mem = nullptr;
  CHECK(hipMalloc(&out, bytes)); CHECK(hipMalloc(&mem, bytes));
  std::vector<uint32_t> actual(size), stored(size);
  hipEvent_t before{}, after{};
  CHECK(hipEventCreate(&before)); CHECK(hipEventCreate(&after));
  std::puts("dispatch,case,distribution,round,milliseconds");
  unsigned serial = 0;
  for (unsigned round = 0; round <= repeats; ++round) {
    for (unsigned pos = 0; pos < 42; ++pos) {
      const unsigned item = (round + (round % 2 ? 41 - pos : pos)) % 42;
      const unsigned slot = item / 3, mode = item % 3;
      const bool bare = slot >= 12;
      const bool writes = !bare && ((slot / 2) % 3) != 0;
      const bool two = slot >= 6 && (!bare || slot == 13);
      CHECK(hipMemset(mem, 0, bytes));
      CHECK(hipEventRecord(before));
      switch (slot) {
''' + dispatch + r'''
      }
      CHECK(hipGetLastError()); CHECK(hipEventRecord(after));
      CHECK(hipEventSynchronize(after));
      float ms = 0;
      CHECK(hipEventElapsedTime(&ms, before, after));
      CHECK(hipMemcpy(actual.data(), out, bytes, hipMemcpyDeviceToHost));
      if (writes) CHECK(hipMemcpy(stored.data(), mem, bytes, hipMemcpyDeviceToHost));
      for (size_t id = 0; id < size; ++id) {
        const bool active = bare || two || (mode == 2 ? id % 2 : mode == 0);
        const uint32_t expected = 1 + (active ? n * (bare && two ? 2 : 1) : 0);
        if (actual[id] != expected || (writes && stored[id] != (active ? expected : 0))) {
          std::fprintf(stderr, "oracle case=%u mode=%u lane=%zu actual=%u stored=%u expected=%u\n",
                       slot, mode, id, actual[id], stored[id], expected);
          return 3;
        }
      }
      std::printf("%u,%u,%u,%u,%.9g\n", serial++, slot, mode, round, ms);
    }
  }
  CHECK(hipEventDestroy(before)); CHECK(hipEventDestroy(after));
  CHECK(hipFree(out)); CHECK(hipFree(mem));
}
'''


def quantify(occ, timing, profile, iters):
    # Only the HIP kernel rows are used. Other dispatches may be launch helpers.
    rows = [row for row in csv.DictReader(profile.open()) if re.search(r"\bg_[12]_", row['KernelName'])]
    samples = list(csv.DictReader(timing.open()))
    if len(rows) != len(samples):
        raise RuntimeError(f"profiling rows {len(rows)} != validated kernel samples {len(samples)}")
    shaped = {}
    spec = SPECS
    for row, sample in zip(rows, samples):
        ways, content, retained = spec[int(sample['case'])]
        role = f"g_{ways}_{content}_{retained}"
        if role not in row['KernelName']:
            raise RuntimeError(f"profile order: expected {role}, got {row['KernelName']}")
        waves = int(float(row['SQ_WAVES']))
        effective = waves / TOTAL_SIMDS
        hw = gfx906_hw_occ(int(row['arch_vgpr']), int(row['sgpr']), int(row['lds']))
        if waves != 4 * GRID_FOR_OCC[occ] or hw < effective or int(row['scr']):
            raise RuntimeError(f"unexpected occupancy or scratch for {role}: {row}")
        if int(sample['round']):
            key = ways, content, DISTRIBUTIONS[int(sample['distribution'])], retained
            shaped.setdefault(key, {})[int(sample['round'])] = (float(row['GRBM_GUI_ACTIVE']) /
                                                                (effective * iters),
                                                                float(sample['milliseconds']),
                                                                effective, hw)
    result = []
    for ways, content, dist in itertools.product((1, 2), CONTENTS, DISTRIBUTIONS):
        no = shaped[ways, content, dist, 0]
        yes = shaped[ways, content, dist, 1]
        diff = [yes[k][0] - no[k][0] for k in no]
        mask = shaped[ways, 'alu', dist, 0]
        bare = shaped[ways, 'alu', dist, 2]
        overhead = [mask[k][0] - bare[k][0] for k in no]
        full = [a+b for a,b in zip(diff,overhead)]
        q1, _, q3 = statistics.quantiles(diff, method='inclusive')
        f1, _, f3 = statistics.quantiles(full, method='inclusive')
        result.append(dict(ways=ways, content=content, distribution=dist, requested_waves_per_simd=occ,
                           effective_waves_per_simd=no[1][2], iters=iters, samples=len(diff),
                           retained_cycles=statistics.median(x[0] for x in yes.values()),
                           masked_cycles=statistics.median(x[0] for x in no.values()),
                           surcharge_cycles=statistics.median(diff), surcharge_iqr_cycles=q3-q1,
                           alu_mask_overhead_cycles=statistics.median(overhead),
                           estimated_guard_cycles=statistics.median(full), guard_iqr_cycles=f3-f1))
    return result


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--work-dir', type=Path, required=True)
    cli.add_argument('--rocm', type=Path, default=Path('/opt/rocm'))
    cli.add_argument('--iters', type=int, default=4096)
    cli.add_argument('--repeats', type=int, default=11)
    cli.add_argument('--occupancy', type=int, nargs='+', choices=OCCUPANCIES, default=OCCUPANCIES)
    args = cli.parse_args()
    if args.iters < 1 or args.repeats < 2:
        cli.error('need positive iterations and at least two timed rounds')
    d = args.work_dir.resolve()
    d.mkdir(parents=True, exist_ok=True)
    src = d/'guard.hip.cpp'; exe = d/'guard'; asm = d/'guard.s'
    src.write_text(build_source())
    compiler = args.rocm/'bin/hipcc'
    run([compiler, '-O3', '--offload-arch=gfx906', src, '-o', exe], d/'build.log')
    run([compiler, '-O3', '--offload-arch=gfx906', '--cuda-device-only', '-S', src, '-o', asm], d/'asm.log')
    text = asm.read_text()
    for ways, content, retained in SPECS:
        name = f'g_{ways}_{content}_{retained}'
        body = re.search(fr'(?ms)^{name}:.*?^\.Lfunc_end\d+:', text)[0]
        tail = re.search(r'(?ms)^[ \t]*\.Lguard_loop_.*?^[ \t]*s_cbranch_scc1 [^\n]*$', body)[0]
        if tail.count('s_cbranch_execz') != ways * (retained == 1):
            raise RuntimeError(f'wrong EXECZ count for {name}')
        if content != 'alu' and tail.count('ds_write_b32' if content == 'lds' else 'global_store_dword') != ways:
            raise RuntimeError(f'wrong store count for {name}')
    counters = d/'pmc.txt'
    counters.write_text('pmc: GRBM_GUI_ACTIVE SQ_WAVES\n')
    results = []
    for occ in sorted(set(args.occupancy)):
        timing = d/f'occ{occ}.log'; profile = d/f'occ{occ}.csv'
        smi = args.rocm/'bin/rocm-smi'
        run([smi, '--showclocks', '--showtemp', '--showperflevel'], d/f'occ{occ}-before.smi')
        run([args.rocm/'bin/rocprof', '-i', counters, '-o', profile, exe,
             GRID_FOR_OCC[occ], LDS_FOR_OCC[occ], args.iters, args.repeats], timing)
        run([smi, '--showclocks', '--showtemp', '--showperflevel'], d/f'occ{occ}-after.smi')
        # rocprof forwards executable stdout and adds tool-specific messages.
        target = d/f'occ{occ}-samples.csv'
        target.write_text('\n'.join(line for line in timing.read_text().splitlines()
                                    if line.startswith('dispatch,') or re.match(r'^\d+,\d+,\d+,\d+,', line))+'\n')
        results.extend(quantify(occ, target, profile, args.iters))
    fit = {}
    for ways, content, dist in itertools.product((1, 2), CONTENTS, DISTRIBUTIONS):
        points = [r for r in results if (r['ways'], r['content'], r['distribution']) == (ways, content, dist)]
        fit[f'{ways}/{content}/{dist}'] = dict(occupancy=[r['effective_waves_per_simd'] for r in points],
                                                surcharge_cycles=[r['surcharge_cycles'] for r in points],
                                                estimated_guard_cycles=[r['estimated_guard_cycles'] for r in points])
    (d/'summary.json').write_text(json.dumps(dict(rows=results, linear_interpolation=fit), indent=2)+'\n')


if __name__ == '__main__':
    main()
