# Release v1.0 复刻指南（实验室 `z390` / `gfx906` 纯 Bash 版）

本分支（`release/v1.0`）包含完整的编译器核心实现（`llvm/lib/Transforms/CFMelder/`）、`gfx906` 周期微基准校准套件（`calibration/`）、FileCheck 回归测试（`test_b2b/`），以及 36 个 GPU 基准（Table 1: 26 项 CGO'22 DARM 原基准 + Table 2: 10 项开源原生 GPU 应用）的**纯 Bash 一键复刻脚本**（零 Python 依赖）。

## 目录结构

```text
.
├── llvm/lib/Transforms/CFMelder/   # 周期成本模型、DDG-MILP/LagFlow、多路贪心调度
├── calibration/                    # gfx906 周期 / ISA / Guard 微基准校准脚本
├── test_b2b/                       # FileCheck 回归测试
└── release/
    ├── build_opt.sh                # 一键编译 opt / FileCheck（开启 HiGHS）并跑回归测试
    ├── lib_common.sh               # 公共 Bash 工具（中位数/几何平均/llc/bundler）
    ├── d2h_diff.c                  # Table 1 浮点输出 buffer 1e-4 容差校验工具
    ├── verify_d2h.c                # Table 1 D2H 输出拦截 LD_PRELOAD 校验库
    ├── native_gpu_runner.cpp       # Table 2 固定种子输入生成 + 内存 Base 校验计时器（0 字节外部 fixture）
    ├── run_table1.sh               # 纯 Bash 复刻 Table 1（CGO'22 26 个配置）
    ├── run_table2.sh               # 纯 Bash 复刻 Table 2（10 个开源原生 GPU 应用）
    ├── run_all.sh                  # 总控入口（自动汇总生成 all_36_results.csv）
    └── benchmarks/                 # 源码打包的 4 个原生 GPU 基准（TIGRE_Siddon / clink / XSBench / Quicksort）
```

## 环境依赖（`z390` 默认路径已预配置）

- GPU：AMD Radeon VII (`gfx906`)
- 工具链：ROCm 6.3.4（`/opt/rocm-6.3.4`）、ROCm 4.2（`/home/chh/v7-results/2026-12-06-nqu-rocm42/toolchain/opt/rocm-4.2.0`）、HiGHS 1.10.0（`/home/chh/v7-results/highs-1.10.0/cmake`）
- 只读共享 IR 与对照工具：`/home/chh/v7-results`（仅需 `darm-opt` 对照二进制、32 项共享输入 IR 及 CGO'22 benchmark 源码，**零外部二进制 fixture / 参考输出**）

## 三步一键复刻

### 1. 编译 `opt` 并运行回归测试

```bash
bash release/build_opt.sh
```

### 2. 一键运行全部 36 个基准

```bash
bash release/run_all.sh --suite all --out-dir release_out
```

也可单独运行某个表格或快速冒烟测试指定样例：

```bash
# 仅跑 Table 1（26 项）或 Table 2（10 项）
bash release/run_all.sh --suite table1 --out-dir release_out
bash release/run_all.sh --suite table2 --out-dir release_out

# 快速冒烟测试指定样例
bash release/run_table1.sh --out-dir /tmp/smoke_t1 --filter BIT-bs64,LUD-bs32 --rounds 2
bash release/run_table2.sh --out-dir /tmp/smoke_t2 --filter TIGRE_Siddon,cholla_exact,XSBench --rounds 2
```

### 3. 查看输出

运行结束后在 `release_out/` 下生成：
- `table1/table1_cgo22.csv`
- `table2/table2_native_gpu.csv`
- `all_36_results.csv`
