#!/usr/bin/env python3
"""Full CGO'22 DARM Paper Figure 7 multi-block-size sweep on Radeon VII (gfx906).
Saves full JSON results (timings, speedups, meldings, VGPR/SGPR/EXEC/Mask/ISA)
for plotting and analysis."""

import json
import os
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_all_artifacts as R

NRUNS = int(os.environ.get("NRUNS", "3"))
OUT_JSON = os.environ.get("OUT_JSON", "/tmp/darm_fig7_results.json")


def main():
    os.makedirs(R.OUT_ROOT, exist_ok=True)

    # Exact Paper Figure 7 block-size sweep from scripts/run_speedups.sh
    sweep = [
        ("BIT",  "bitonic_sort.cpp",   [32, 64, 128, 256], lambda bs: [], "-O3", []),
        ("PCM",  "pcm.hip.cpp",        [32, 64, 128, 256], lambda bs: [], "-O3", []),
        ("DCT",  "dctq.cpp",           [4, 8, 16],         lambda bs: [], "-O3", []),
        ("MS",   "mergesort.cpp",      [32, 64, 128, 256], lambda bs: [], "-O3", []),
        ("LUD",  "lud_kernel.hip.cpp", [8, 16, 32, 64],    lambda bs: ["-s", "4096"], "-O2", []),
        ("SRAD", "srad.hip.cpp",       [16, 32],           lambda bs: ["4096", "4096", "0", "127", "0", "127", "0.5", "2"], "-O3", []),
        ("NQU",  "nqueen.hip.cpp",     [64, 96, 128, 256], lambda bs: ["-g", "15", str(bs * 2)], "-O3",
         ["-I./common/inc/", "-L./common/lib/", "-lcutil_x86_64"]),
    ]

    if len(sys.argv) > 1:
        want = set(sys.argv[1:])
        sweep = [s for s in sweep if s[0] in want]

    modes = [
        ("Base",    []),
        ("BF",      ["-cfmelder", "--run-branch-fusion-only", "-stats"]),
        ("DARM-SW", ["-cfmelder", "-cfmelder-b2b-mode=sw", "--cf-merging-similarity-threshold=0.2", "-stats"]),
        ("DDG-B2B", ["-cfmelder", "-cfmelder-b2b-mode=ddg", "--cf-merging-similarity-threshold=0.2", "-stats"]),
    ]

    print(f"=== CGO'22 Figure 7 Full Multi-Block-Size Sweep on Radeon VII (gfx906, median of {NRUNS} runs) ===\n")
    hdr = (
        f"{'Bench':<5} {'BS':>3} {'Mode':<8} | "
        f"{'Meld':>4} {'B2B':>3} {'R2R':>3} {'B2R':>3} | "
        f"{'VGPR':>4} {'SGPR':>4} {'EXEC':>4} {'Mask':>4} {'ISA':>5} | "
        f"{'Time(ms)':>9} {'vsBase':>7} {'vsSW':>7} {'Chk':>4}"
    )
    print(hdr)
    print("-" * len(hdr))

    all_records = []

    for name, src, bs_list, args_fn, opt_lvl, hipcc_extra in sweep:
        bdir = f"{R.BENCH_ROOT}/{name}"
        for bs in bs_list:
            cfg = {
                "name": name,
                "src": src,
                "block_size": bs,
                "opt_level": opt_lvl,
                "extra_defs": ["-mllvm", "-jump-threading-threshold=0"] if name == "NQU" else [],
                "hipcc_extra": hipcc_extra,
                "args": args_fn(bs),
            }
            base_t = None
            sw_t = None
            for mname, flags in modes:
                tag = f"{mname}_bs{bs}"
                try:
                    exe, st, isa = R.build_benchmark(cfg, tag, flags)
                    times = []
                    ok = True
                    R.run([exe] + cfg["args"], cwd=bdir)  # warmup
                    for _ in range(NRUNS):
                        p = R.run([exe] + cfg["args"], cwd=bdir)
                        if not R.check_correctness(name, p.stdout):
                            ok = False
                        times.append(R.parse_time_ms(name, p.stdout))
                    med_t = statistics.median(times)
                    if mname == "Base":
                        base_t = med_t
                    if mname == "DARM-SW":
                        sw_t = med_t
                    sp_base = (base_t / med_t) if (base_t and med_t > 0) else 1.0
                    sp_sw = (sw_t / med_t) if (sw_t and med_t > 0) else None
                    sp_sw_s = f"{sp_sw:.3f}x" if sp_sw is not None else "   -  "

                    print(
                        f"{name:<5} {bs:>3} {mname:<8} | "
                        f"{st['meld']:>4} {st['b2b']:>3} {st['r2r']:>3} {st['b2r']:>3} | "
                        f"{isa['vgpr']:>4} {isa['sgpr']:>4} {isa['exec']:>4} {isa['mask']:>4} {isa['isa']:>5} | "
                        f"{med_t:>9.3f} {sp_base:>6.3f}x {sp_sw_s:>7} {'PASS' if ok else 'FAIL':>4}",
                        flush=True,
                    )
                    all_records.append({
                        "bench": name,
                        "bs": bs,
                        "mode": mname,
                        "stats": st,
                        "isa": isa,
                        "time_ms": med_t,
                        "speedup_vs_base": sp_base,
                        "speedup_vs_sw": sp_sw,
                        "ok": ok,
                    })
                except Exception as e:
                    msg = str(e).splitlines()[0]
                    print(f"{name:<5} {bs:>3} {mname:<8} | ERROR: {msg}", flush=True)
                    all_records.append({
                        "bench": name,
                        "bs": bs,
                        "mode": mname,
                        "error": msg,
                    })
            print("-" * len(hdr), flush=True)

            # Checkpoint JSON after each (bench, bs)
            with open(OUT_JSON, "w") as f:
                json.dump(all_records, f, indent=2)

    print(f"\nSaved full sweep results to {OUT_JSON}")


if __name__ == "__main__":
    main()
