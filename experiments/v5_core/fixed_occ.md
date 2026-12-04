# Fixed Occupancy Experiment: `O = 1` vs `O = 2` (`exp/v5-core`)

- **Codebase:** `exp/v5-core` HEAD (`1e92b3aeb`, `c9`, zero code edits)
- **Method:** Main method (`opt -cfmelder`) with `-darm-occ-override=1` (`v5_occ1`) and `-darm-occ-override=2` (`v5_occ2`) across all 32 configs (`32/32 opt -verify` PASS for both).
- **Reference:** `v5_c4` (`0da34b7c3`, production ROCm 6.3.4 per-kernel $O_f$ probe; 32-config geomean `1.1182x` from `experiments/v5_core/z390_eval_c4_results.json`).
- **GPU Protocol:** Only configs whose emitted IR differs byte-for-byte from `v5_c4` (union of 13 configs) were evaluated in the same interleaved rounds alongside `Base_c` and `v5_c4` on `z390` (`gfx906`, ROCm 6.3.4; raw JSON: `experiments/v5_core/z390_eval_fixed_occ_results.json`). Unchanged configs reuse `v5_c4`'s `vs_Base_c` ratios from `z390_eval_c4_results.json`.

---

## 1. Summary Table

| `O` | 输出变化的配置数 (vs `v5_c4`) | 32 配置几何平均 (vs `Base_c`) | 14-Kernel 几何平均 | 相对 `v5_c4` 变慢的配置（附 ISA 指令数与 VGPR 变化） |
|---:|---:|---:|---:|---|
| **`1`** | **10** *(vs `c9`: 9)* | **1.1220x** *(hybrid `v5_c4`: 1.1187x)* | **1.1037x** | **5 个**：<br>- `nqu_bs64`: `0.9860x [S]`, ISA `190→186 (-4)`, VGPR `8→9 (+1)`<br>- `nqu_bs96`: `0.9875x [S]`, ISA `198→194 (-4)`, VGPR `8→9 (+1)`<br>- `nqu_bs128`: `0.9859x [S]`, ISA `199→195 (-4)`, VGPR `8→9 (+1)`<br>- `srad_bs32`: `0.9716x [S]`, ISA `561→530 (-31)`, VGPR `21→20 (-1)`<br>- `su2_ausm_up`: `0.9916x [S]`, ISA `490→492 (+2)`, VGPR `82→82 (+0)` |
| **`2`** | **8** *(vs `c9`: 6)* | **1.1195x** *(hybrid `v5_c4`: 1.1190x)* | **1.0995x** | **0 个**（无任何配置相对 `v5_c4` 显著变慢；`srad_bs32` 反而 `1.0127x [FASTER]`，ISA `561→528 (-33)`, VGPR `21→23 (+2)`） |

> **Notes on `vs v5_c4` vs `vs c9` diff counts:**
> - `quantlib_ivol` differs from `v5_c4` under both `O=1` and `O=2` solely because `c8` removed `flattenDivergentPureDiamonds` (it is byte-identical to `c9` under both `O=1` and `O=2`, and `0.9988x [NOISE]` vs `v5_c4`).
> - `lud_bs8` differs from `v5_c4` due to HiGHS MIP hitting its wall-clock `time_limit` (`0.9920x [NOISE]` at `O=1`, `1.0011x [NOISE]` at `O=2`).

---

## 2. Per-Config Details (All Changed Configs)

### `O = 1` (`v5_occ1`, 10 configs changed vs `v5_c4`)

| Config | `v5_occ1` vs `Base_c` | `v5_occ1` vs `v5_c4` | ISA (`v5_c4 → O=1`) | VGPR (`v5_c4 → O=1`) | Scratch (B) |
|---|---:|---:|---:|---:|---:|
| `cholla_exact` | 1.1763x (F) | 0.9997x (N) | 3334 → 3213 (-121) | 125 → 125 (+0) | 0 → 0 |
| `lud_bs8` | 1.0053x (N) | 0.9920x (N) | 1179 → 1181 (+2) | 36 → 36 (+0) | 0 → 0 |
| `nqu_bs64` | 1.0160x (F) | **0.9860x (S)** | 190 → 186 (-4) | 8 → 9 (+1) | 0 → 0 |
| `nqu_bs96` | 1.0143x (F) | **0.9875x (S)** | 198 → 194 (-4) | 8 → 9 (+1) | 0 → 0 |
| `nqu_bs128` | 1.0187x (F) | **0.9859x (S)** | 199 → 195 (-4) | 8 → 9 (+1) | 0 → 0 |
| `opencv_hsv_lab` | 1.0596x (F) | 1.0109x (N) | 815 → 766 (-49) | 17 → 20 (+3) | 0 → 0 |
| `quantlib_ivol` | 1.2168x (F) | 0.9988x (N) | 1397 → 1416 (+19) | 54 → 54 (+0) | 0 → 0 |
| `srad_bs16` | **1.1490x (F)** | **1.1680x (F)** | 560 → 529 (-31) | 21 → 20 (-1) | 0 → 0 |
| `srad_bs32` | 0.9581x (S) | **0.9716x (S)** | 561 → 530 (-31) | 21 → 20 (-1) | 0 → 0 |
| `su2_ausm_up` | 0.9916x (S) | **0.9916x (S)** | 490 → 492 (+2) | 82 → 82 (+0) | 0 → 0 |

### `O = 2` (`v5_occ2`, 8 configs changed vs `v5_c4`)

| Config | `v5_occ2` vs `Base_c` | `v5_occ2` vs `v5_c4` | ISA (`v5_c4 → O=2`) | VGPR (`v5_c4 → O=2`) | Scratch (B) |
|---|---:|---:|---:|---:|---:|
| `cholla_hlld` | 1.0689x (F) | 0.9992x (N) | 891 → 901 (+10) | 136 → 136 (+0) | 0 → 0 |
| `lud_bs8` | 1.0110x (F) | 1.0011x (N) | 1179 → 1150 (-29) | 36 → 64 (+28) | 0 → 0 |
| `nqu_bs256` | 1.0218x (F) | 1.0049x (N) | 195 → 199 (+4) | 9 → 8 (-1) | 0 → 0 |
| `opencv_hsv_lab` | 1.0451x (F) | 1.0383x (N) | 815 → 766 (-49) | 17 → 20 (+3) | 0 → 0 |
| `pcm_bs256` | 1.7177x (F) | 0.9999x (N) | 1377 → 1379 (+2) | 100 → 100 (+0) | 0 → 0 |
| `quantlib_ivol` | 1.2168x (F) | 0.9988x (N) | 1397 → 1416 (+19) | 54 → 54 (+0) | 0 → 0 |
| `srad_bs16` | 0.9774x (S) | 0.9941x (N) | 560 → 527 (-33) | 21 → 23 (+2) | 0 → 0 |
| `srad_bs32` | 0.9988x (N) | **1.0127x (F)** | 561 → 528 (-33) | 21 → 23 (+2) | 0 → 0 |

---

## 3. Takeaway

- **Fixed `O = 2`** achieves **1.1195x** 32-config geomean (matching/slightly exceeding `v5_c4`'s `1.1182x`) with **0 regressions vs `v5_c4`** across all 32 configs, while keeping `su2_ausm_up`, `cholla_exact`, and `nqu_bs64/96/128` byte-identical to `v5_c4` and gaining `+1.27%` on `srad_bs32`.
- **Fixed `O = 1`** achieves a higher 32-config geomean (**1.1220x**) driven by a single large jump on `srad_bs16` (`+16.80%`), but causes **5 statistically significant regressions** vs `v5_c4` (`nqu_bs64/96/128`, `srad_bs32`, `su2_ausm_up`).
