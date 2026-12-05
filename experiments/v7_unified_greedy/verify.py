#!/usr/bin/env python3
"""Run G1, G2, gain auditing and FileCheck in one bounded worker pool."""

import argparse
import concurrent.futures
import filecmp
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


def run(command, stdin=None):
    return subprocess.run(
        [str(arg) for arg in command], input=stdin, capture_output=True, timeout=900
    )


def fields(line):
    return dict(re.findall(r"(\w+)=([^ ]+)", line))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--v6", type=Path)
    parser.add_argument("--v7", type=Path, required=True)
    parser.add_argument("--inputs", type=Path,
                        help="JSON object mapping the 41 configuration names to IR files")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    parser.add_argument("--static", action="store_true",
                        help="Also emit the v6 auto-mode IR for static comparison")
    parser.add_argument("--suite", choices=("all", "filecheck"), default="all")
    parser.add_argument("--filecheck", type=Path,
                        help="FileCheck binary, defaults to a sibling of v7 opt")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    inputs = {}
    if args.suite == "all":
        if args.v6 is None or args.inputs is None:
            parser.error("--v6 and --inputs are required for the all suite")
        inputs = json.loads(args.inputs.read_text())
        if len(inputs) != 41:
            parser.error("--inputs must contain 41 configurations")
    args.out.mkdir(parents=True, exist_ok=True)
    repo = Path(__file__).resolve().parents[2]
    common = ["-cfmelder", "-verify", "-S"]
    modes = {
        "v6_k2": (args.v6, ["-cfmelder-multiway-mode=off"]),
        "v7_k2": (args.v7, ["-darm-dispatch-k2-only"]),
        "cache": (args.v7, []),
        "no_cache": (args.v7, ["-darm-greedy-no-cache"]),
        "verify_cache": (args.v7, ["-darm-greedy-verify-cache"]),
        "audit": (args.v7, ["-darm-audit-gain"]),
    }

    if args.static:
        modes["v6_auto"] = (args.v6, [])

    def benchmark(name, mode, path):
        opt, flags = modes[mode]
        result = run([opt, *common, *flags, path])
        row = {"ok": result.returncode == 0,
               "sha256": hashlib.sha256(result.stdout).hexdigest()}
        (args.out / f"{name}.{mode}.ll").write_bytes(result.stdout)
        log = result.stderr.decode(errors="replace")
        if not row["ok"]:
            (args.out / f"{name}.{mode}.log").write_text(log)
        if mode == "v6_auto":
            row["merged_default"] = sorted({fields(line)["fn"]
                for line in log.splitlines() if line.startswith("V6_MERGED_DEFAULT ")})
        if mode == "audit":
            row["cascade"] = [fields(line) for line in log.splitlines()
                              if line.startswith("AUDIT_CASCADE ")]
            row["gains"] = [fields(line) for line in log.splitlines()
                            if line.startswith("AUDIT_GAIN ")]
        return row

    def filecheck(path, mode, flags):
        insts = mode == "insts" or path.name == "non_gfx906_cycles_guard.ll"
        result = run([args.v7, *common, "-darm-audit-gain",
                      "-darm-greedy-verify-cache", *flags,
                      *(["-darm-cost-mode=insts"] if insts else []), path])
        if result.returncode:
            (args.out / f"{path.stem}.{mode}.opt.log").write_bytes(result.stderr)
            return "ERROR"
        if mode == "insts":
            return "PASS"
        directives = path.read_text().splitlines()
        xfail = "; XFAIL: *" in directives
        k2 = "; K2-CHECK: *" in directives
        filecheck_bin = args.filecheck or args.v7.with_name("FileCheck")

        if k2:
            legacy = run([args.v7, *common, "-darm-dispatch-k2-only",
                          "-darm-audit-gain", "-darm-greedy-verify-cache", *flags, path])
            if legacy.returncode:
                (args.out / f"{path.stem}.{mode}.k2.opt.log").write_bytes(legacy.stderr)
                return "ERROR"
            checked = run([filecheck_bin, path], legacy.stdout)
            if checked.returncode:
                (args.out / f"{path.stem}.{mode}.k2.filecheck.log").write_bytes(checked.stderr)
                return "FAIL"

        if any(line.startswith("; UNIFIED-LABEL:") for line in directives):
            unified = run([filecheck_bin, "--check-prefix=UNIFIED", path], result.stdout)
            if unified.returncode:
                (args.out / f"{path.stem}.{mode}.unified.filecheck.log").write_bytes(
                    unified.stderr
                )
                return "FAIL"
            if k2 and not xfail:
                return "PASS"
        checked = run([filecheck_bin, path], result.stdout)
        if checked.returncode:
            (args.out / f"{path.stem}.{mode}.filecheck.log").write_bytes(checked.stderr)
            return "XFAIL" if xfail else "FAIL"
        if path.name == "non_gfx906_cycles_guard.ll":
            guard = run([args.v7, "-cfmelder", "-darm-cost-mode=cycles",
                         "-disable-output", path])
            if not guard.returncode or b"only calibrated for gfx906" not in guard.stderr:
                return "FAIL"
        return "XPASS" if xfail else "PASS"

    jobs = {}
    results, checks = {}, {}
    start = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for path in sorted((repo / "test_b2b").glob("*.ll")):
            for mode, flags in (("ilp", []), ("lagflow", ["-darm-use-builtin-ilp=false"]),
                                ("insts", [])):
                jobs[pool.submit(filecheck, path, mode, flags)] = (path.name, mode)
        if args.suite == "all":
            # Start expensive inputs first to shorten the tail on shared hosts.
            for name, path in sorted(inputs.items(),
                                     key=lambda item: (-Path(item[1]).stat().st_size, item[0])):
                for mode in modes:
                    jobs[pool.submit(benchmark, name, mode, path)] = (name, mode)
        for index, future in enumerate(concurrent.futures.as_completed(jobs), 1):
            name, mode = jobs[future]
            try:
                result = future.result()
            except (subprocess.TimeoutExpired, OSError) as error:
                result = {"ok": False, "error": str(error)} if name in inputs else "ERROR"
            if name in inputs:
                results.setdefault(name, {})[mode] = result
                ok = result["ok"]
            else:
                checks.setdefault(name, {})[mode] = result
                ok = result in ("PASS", "XFAIL")
            if not ok or index % 25 == 0 or index == len(jobs):
                print(f"{index}/{len(jobs)} {name} {mode} {'OK' if ok else 'ERROR'}",
                      flush=True)

    def matches(name, row, modes):
        first, *rest = modes
        return all(row[mode]["ok"] for mode in modes) and all(
            filecmp.cmp(args.out / f"{name}.{first}.ll",
                        args.out / f"{name}.{mode}.ll", shallow=False)
            for mode in rest
        )

    g1 = [name for name, row in sorted(results.items())
          if not matches(name, row, ("v6_k2", "v7_k2"))]
    g2 = [name for name, row in sorted(results.items())
          if not matches(name, row, ("cache", "no_cache", "verify_cache"))]
    audit_diff = [name for name, row in sorted(results.items())
                  if not matches(name, row, ("cache", "audit"))]
    audits = [row["audit"] for row in results.values() if row["audit"]["ok"]]
    commits = [entry for row in audits for entry in row["cascade"]]
    gains = [entry for row in audits for entry in row["gains"]]
    errors = [float(entry["error"]) for entry in gains]
    audit = {
        "commits": sum(int(entry["commits"]) for entry in commits),
        "commit_failures": sum(int(entry["commit_failures"]) for entry in commits),
        "sign_flips": sum(float(entry["actual"]) <= 0 for entry in gains),
        "overestimates": sum(error > 1e-9 for error in errors),
        "mean_error": sum(errors) / len(errors) if errors else 0,
        "max_abs_error": max(map(abs, errors), default=0),
    }
    static_failures = [name for name, row in sorted(results.items())
                       if args.static and not row["v6_auto"]["ok"]]
    summary = {"inputs": len(results), "g1_mismatches": g1,
               "g2_mismatches": g2, "audit_mismatches": audit_diff,
               "audit": audit, "filecheck": checks, "static_failures": static_failures,
               "elapsed_seconds": time.monotonic() - start}
    (args.out / "results.json").write_text(json.dumps(summary, indent=2, sort_keys=True))
    (args.out / "input-results.json").write_text(json.dumps(results, indent=2, sort_keys=True))
    print({key: value for key, value in summary.items() if key != "filecheck"})
    failed_checks = any(status not in ("PASS", "XFAIL")
                        for row in checks.values() for status in row.values())
    return int(bool(g1 or g2 or audit_diff or static_failures or failed_checks or audit["commit_failures"]))


if __name__ == "__main__":
    raise SystemExit(main())
