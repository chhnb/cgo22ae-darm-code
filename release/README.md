# Release v1.0 复刻指南（实验室 `z390` / `gfx906` 环境）

本分支（`release/v1.0`）包含完整的编译器核心实现（`llvm/lib/Transforms/CFMelder/`）、`gfx906` 周期微基准校准套件（`calibration/`）、FileCheck 回归测试（`test_b2b/`），以及 36 个 GPU 基准（Table 1: 26 项 CGO'22 DARM 原基准 + Table 2: 10 项开源原生 GPU 应用）的一键复刻脚本。

## 目录结构

```text
.
├── llvm/lib/Transforms/CFMelder/   # 周期成本模型、DDG-MILP/LagFlow、多路贪心调度
├── calibration/                    # gfx906 周期 / ISA / Guard 微基准校准脚本
├── test_b2b/                       # FileCheck 回归测试
└── release/
    ├── build_opt.sh                # 一键编译 opt / FileCheck（开启 HiGHS）并跑回归测试
    ├── run_table1.py               # 复刻 Table 1（CGO'22 26 个配置）
    ├── run_table2.py               # 复刻 Table 2（10 个开源原生 GPU 应用）
    ├── run_all.py                  # 总控入口（自动汇总生成 all_36_results.csv）
    └── benchmarks/                 # 源码打包的 4 个原生 GPU 基准（TIGRE_Siddon / clink / XSBench / Quicksort）
```

## 环境依赖（`z390` 默认路径已预配置）

- GPU：AMD Radeon VII (`gfx906`)
- 工具链：ROCm 6.3.4（`/opt/rocm-6.3.4`）、ROCm 4.2（`/home/chh/v7-results/2026-12-06-nqu-rocm42/toolchain/opt/rocm-4.2.0`）、HiGHS 1.10.0（`/home/chh/cgo22ae-darm-v7/tools/cmake`）
- 只读基准输入与二进制 fixture：`/home/chh/v7-results`（包含 `darm-opt` 对照二进制、CGO'22 共享输入 IR 及 `vLLM_quant / HLLD / CED-NMS / TPACF` 的只读 fixture）

## 三步一键复刻

### 1. 编译 `opt` 并运行回归测试

```bash
bash release/build_opt.sh
```

构建完成后产出 `build/bin/opt`，并自动执行 `test_b2b/*.ll` 全部 FileCheck 测试。

### 2. 一键运行全部 36 个基准

```bash
python3 release/run_all.py --suite all --out-dir release_out
```

也可单独运行某个表格或快速冒烟测试指定样例：

```bash
# 仅跑 Table 1（26 项）或 Table 2（10 项）
python3 release/run_all.py --suite table1 --out-dir release_out
python3 release/run_all.py --suite table2 --out-dir release_out

# 快速冒烟测试单个样例
python3 release/run_table1.py --ours-opt build/bin/opt --out-dir /tmp/smoke_t1 --filter BIT-bs64 --rounds 2
python3 release/run_table2.py --ours-opt build/bin/opt --out-dir /tmp/smoke_t2 --filter TIGRE_Siddon,clink --rounds 2
```

### 3. 查看输出

运行结束后在 `release_out/` 下生成：
- `table1/table1_cgo22.csv`、`table1/table1_geomeans.json`
- `table2/table2_native_gpu.csv`、`table2/table2_geomeans.json`
- `all_36_results.csv`、`combined_geomeans.json`
