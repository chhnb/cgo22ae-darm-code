#!/usr/bin/env python3
"""Compare the same static IR cost on v6 and v7 output kernels."""

import argparse
import concurrent.futures
import csv
import json
import os
from pathlib import Path
import re

from verify import fields, run


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, required=True,
                        help="Results directory from verify.py --static")
    parser.add_argument("--v7", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    args = parser.parse_args()
    inputs = json.loads((args.results / "input-results.json").read_text())

    def costs(ir):
        result = run([args.v7, "-cfmelder", "-darm-report-static-cost",
                      "-verify", "-disable-output", ir])
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))
        entries = (fields(line) for line in result.stderr.decode().splitlines()
                   if line.startswith("DARM_STATIC_COST "))
        return {row["fn"]: float(row["cost"]) for row in entries}

    def compare(item):
        name, result = item
        v6_ir = args.results / f"{name}.v6_auto.ll"
        v7_ir = args.results / f"{name}.cache.ll"
        defaults = set(result["v6_auto"]["merged_default"])
        old, new = costs(v6_ir), costs(v7_ir)
        kernels = set(re.findall(
            r"^define .*\bamdgpu_kernel\b.*?@([-\w.$]+)\(",
            v6_ir.read_text(), re.MULTILINE
        ))
        if not kernels:
            raise RuntimeError(f"{name}: no AMDGPU kernel definitions")
        return [(name, fn, old[fn], new[fn], new[fn] - old[fn], int(fn in defaults))
                for fn in sorted(kernels)]

    rows = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = {pool.submit(compare, item): item[0] for item in inputs.items()}
        for future in concurrent.futures.as_completed(futures):
            rows.extend(future.result())
            print(futures[future], "compared", flush=True)
    with (args.results / "kernel-costs.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("config", "kernel", "v6_static_cost", "v7_static_cost",
                         "v7_minus_v6", "v6_merged_default"))
        writer.writerows(sorted(rows))


if __name__ == "__main__":
    main()
