# Release v1.0 复刻指南（自包含纯 Bash 版，`gfx906`）

本分支（`release/v1.0`）包含完整的编译器核心实现（`llvm/lib/Transforms/CFMelder/`）、`gfx906` 周期微基准校准套件（`calibration/`）、FileCheck 回归测试（`test_b2b/`），以及全部 **36 个 GPU 基准**（Table 1: 26 项 CGO'22 原基准 + Table 2: 10 项开源原生 GPU 应用）的源码、共享输入 IR、驱动与**纯 Bash 一键复刻脚本**（零 Python、零外部数据目录依赖）。

## 目录结构

```text
.
├── llvm/lib/Transforms/CFMelder/   # 周期成本模型、DDG-MILP/LagFlow、多路贪心调度
├── calibration/                    # gfx906 周期 / ISA / Guard 微基准校准脚本
├── test_b2b/                       # 30 项 FileCheck 回归测试
└── release/
    ├── build_opt.sh                # 自动下载并静态编译 HiGHS v1.10.0 + 编译 opt / FileCheck + 跑回归测试
    ├── build_darm_baseline.sh      # 从本仓库 git 历史 (e9bc05403) 编译原版 CGO'22 DARM 对照 opt
    ├── lib_common.sh               # 公共 Bash 工具（中位数/几何平均/llc/bundler）
    ├── d2h_diff.c                  # Table 1 浮点输出 buffer 1e-4 容差校验工具
    ├── verify_d2h.c                # Table 1 D2H 输出拦截 LD_PRELOAD 校验库
    ├── native_gpu_runner.cpp       # Table 2 固定种子输入生成 + 内存 Base 校验计时器（0 字节外部 fixture）
    ├── run_table1.sh               # 纯 Bash 复刻 Table 1（CGO'22 26 个配置）
    ├── run_table2.sh               # 纯 Bash 复刻 Table 2（10 个开源原生 GPU 应用）
    ├── run_all.sh                  # 总控入口（自动汇总生成 all_36_results.csv）
    ├── inputs/                     # 全部 32 项共享输入 IR（Table 1 26 项 + Table 2 6 项，共 4.2 MB）
    └── benchmarks/                 # 源码打包的基准（cgo22/ 8 个基准 + tigre_siddon / clink / xsbench / quicksort）
```

## 环境依赖

- GPU：AMD Radeon VII (`gfx906`)
- 工具链（均为外部工具链，不入库）：
  - ROCm 6.3.4（默认 `--rocm63 /opt/rocm-6.3.4`）
  - ROCm 4.2.0（默认 `--rocm42 /home/chh/darm-toolchains/rocm-4.2.0`，用于 Table 1 同款 `llc` 与 LLVM 12 IR 前端）
  - HiGHS 1.10.0：无需手动预装，`build_opt.sh` 自动拉取官方 `v1.10.0` 源码在 `build/third_party/highs-install` 静态编译安装（若离线可通过 `HIGHS_TARBALL=<path>` 或 `HIGHS_DIR=<cmake_dir>` 指定）
  - 原版 `darm-opt`：可运行 `bash release/build_darm_baseline.sh` 从本仓库 git 历史直接编译到 `build/bin/darm-opt`，或通过 `--darm-opt <path>` 指定已有二进制

## 一键复刻步骤

### 1. 编译我们的 `opt`（自动静态构建 HiGHS 1.10.0）并跑 30 项回归测试

```bash
bash release/build_opt.sh
```

### 2. （可选）从零编译原版 CGO'22 `darm-opt` 对照基线

若机器上尚无现成的 `darm-opt`，直接从本仓库历史基线 commit 编译（需完整 git 历史）：

```bash
bash release/build_darm_baseline.sh
```

### 3. 一键运行全部 36 个基准

```bash
bash release/run_all.sh --suite all --out-dir release_out
```

也可单独运行某个表格或快速抽测指定样例：

```bash
# 仅跑 Table 1（26 项）或 Table 2（10 项）
bash release/run_all.sh --suite table1 --out-dir release_out
bash release/run_all.sh --suite table2 --out-dir release_out

# 快速冒烟抽测
bash release/run_table1.sh --out-dir /tmp/smoke_t1 --filter BIT-bs64,LUD-bs32 --rounds 2
bash release/run_table2.sh --out-dir /tmp/smoke_t2 --filter TIGRE_Siddon,vLLM_quant,TPACF --rounds 2
```

### 4. 查看输出

运行结束后在 `release_out/` 下生成：
- `table1/table1_cgo22.csv`
- `table2/table2_native_gpu.csv`
- `all_36_results.csv`
