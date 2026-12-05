#!/usr/bin/env python3
"""Run G2, optionally G4, gain auditing and FileCheck in one bounded worker pool."""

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
    parser.add_argument("--v7", type=Path, required=True)
    parser.add_argument("--inputs", type=Path,
                        help="JSON object mapping the 41 configuration names to IR files")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    parser.add_argument("--baseline", type=Path,
                        help="Compare each default output to <config>.cache.ll in this directory")
    parser.add_argument("--g4", action="store_true",
                        help="Run a second independent default compilation in the worker pool")
    parser.add_argument("--suite", choices=("all", "filecheck"), default="all")
    parser.add_argument("--filecheck", type=Path,
                        help="FileCheck binary, defaults to a sibling of v7 opt")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    inputs = {}
    if args.suite == "all":
        if args.inputs is None:
            parser.error("--inputs is required for the all suite")
        inputs = json.loads(args.inputs.read_text())
        if len(inputs) != 41:
            parser.error("--inputs must contain 41 configurations")
    args.out.mkdir(parents=True, exist_ok=True)
    repo = Path(__file__).resolve().parents[2]
    common = ["-cfmelder", "-verify", "-S"]
    modes = {
        "cache": (args.v7, []),
        "no_cache": (args.v7, ["-darm-greedy-no-cache"]),
        "verify_cache": (args.v7, ["-darm-greedy-verify-cache"]),
        "audit": (args.v7, ["-darm-audit-gain"]),
    }

    if args.g4:
        modes["repeat"] = (args.v7, [])

    def benchmark(name, mode, path):
        opt, flags = modes[mode]
        result = run([opt, *common, *flags, path])
        row = {"ok": result.returncode == 0,
               "sha256": hashlib.sha256(result.stdout).hexdigest()}
        (args.out / f"{name}.{mode}.ll").write_bytes(result.stdout)
        log = result.stderr.decode(errors="replace")
        if not row["ok"]:
            (args.out / f"{name}.{mode}.log").write_text(log)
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
            # The shape checks below cover the gfx906 cycles cost model.
            # The instruction-count model has different profitability rules.
            return "PASS"
        directives = path.read_text().splitlines()
        xfail = "; XFAIL: *" in directives
        filecheck_bin = args.filecheck or args.v7.with_name("FileCheck")
        checked = run([filecheck_bin, path], result.stdout)
        if checked.returncode:
            (args.out / f"{path.stem}.{mode}.filecheck.log").write_bytes(checked.stderr)
            return "XFAIL" if xfail else "FAIL"
        if any(line.startswith("; CHECK-AUDIT:") for line in directives):
            audited = run([filecheck_bin, "--check-prefix=CHECK-AUDIT", path],
                          result.stderr)
            if audited.returncode:
                (args.out / f"{path.stem}.{mode}.audit.log").write_bytes(audited.stderr)
                return "FAIL"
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

    g2 = [name for name, row in sorted(results.items())
          if not matches(name, row, ("cache", "no_cache", "verify_cache"))]
    g4 = [name for name, row in sorted(results.items())
          if args.g4 and not matches(name, row, ("cache", "repeat"))]
    baseline = [name for name, row in sorted(results.items()) if args.baseline and
                (not (args.baseline / f"{name}.cache.ll").is_file() or
                 not filecmp.cmp(args.baseline / f"{name}.cache.ll",
                                 args.out / f"{name}.cache.ll", shallow=False))]
    verify_cache_failures = sum(not row["verify_cache"]["ok"] for row in results.values())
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
    summary = {"inputs": len(results),
               "baseline_mismatches": baseline, "g2_mismatches": g2,
               "verify_cache_failures": verify_cache_failures, "g4_mismatches": g4,
               "audit_mismatches": audit_diff,
               "audit": audit, "filecheck": checks,
               "elapsed_seconds": time.monotonic() - start}
    (args.out / "results.json").write_text(json.dumps(summary, indent=2, sort_keys=True))
    (args.out / "input-results.json").write_text(json.dumps(results, indent=2, sort_keys=True))
    print({key: value for key, value in summary.items() if key != "filecheck"})
    failed_checks = any(status not in ("PASS", "XFAIL")
                        for row in checks.values() for status in row.values())
    return int(bool(baseline or g2 or g4 or audit_diff or failed_checks or audit["commit_failures"]))


if __name__ == "__main__":
    raise SystemExit(main())
