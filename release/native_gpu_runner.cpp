// Self-contained deterministic GPU runner for Table 2 (6 IR-based native GPU benchmarks).
// Generates deterministic seeded inputs in memory, captures Base output in RAM as oracle,
// verifies DARM / Ours against Base, and measures interleaved HIP event timing.
// Usage: native_gpu_runner <case> <rounds> Base:<hsaco> [DARM:<hsaco>] Ours:<hsaco>
#include <hip/hip_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define HIP_CHECK(x)                                                             \
  do {                                                                           \
    hipError_t e__ = (x);                                                        \
    if (e__ != hipSuccess) {                                                     \
      fprintf(stderr, "HIP error %s:%d: %s\n", __FILE__, __LINE__,               \
              hipGetErrorString(e__));                                           \
      std::exit(2);                                                              \
    }                                                                            \
  } while (0)

static uint64_t splitmix64(uint64_t &x) {
  uint64_t z = (x += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

static double urand(uint64_t &st, double lo, double hi) {
  double u = (splitmix64(st) >> 11) * (1.0 / 9007199254740992.0);
  return lo + u * (hi - lo);
}

struct Variant {
  std::string name;
  std::string hsaco;
  hipModule_t mod = nullptr;
  hipFunction_t fn = nullptr;
  hipDeviceptr_t extra_sym = 0;
};

struct Cartesian {
  double *x, *y, *z;
  int *jk;
};
static_assert(sizeof(Cartesian) == 32, "ACFKernel ABI");

static double median_vec(std::vector<double> v) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return (n & 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

int main(int argc, char **argv) {
  if (argc < 4) {
    fprintf(stderr, "Usage: %s <case> <rounds> Name1:hsaco1 [Name2:hsaco2 ...]\n", argv[0]);
    return 1;
  }
  std::string kcase = argv[1];
  int rounds = std::atoi(argv[2]);
  if (rounds <= 0) rounds = 20;

  std::string ksym;
  if (kcase == "TPACF") ksym = "ACFKernel";
  else if (kcase == "vLLM_quant") ksym = "cache_eval";
  else if (kcase == "cholla_exact") ksym = "cholla_exact_kernel";
  else if (kcase == "rsbench_faddeeva") ksym = "rsbench_faddeeva_kernel";
  else if (kcase == "HLLD") ksym = "_ZN3mhd26Calculate_HLLD_Fluxes_CUDAEPKdS1_S1_Pdidii";
  else if (kcase == "CED-NMS") ksym = "_Z19non_max_supp_kernelPKhPhS0_ii";
  else {
    fprintf(stderr, "Unknown case: %s\n", kcase.c_str());
    return 1;
  }

  HIP_CHECK(hipInit(0));
  HIP_CHECK(hipSetDevice(0));

  std::vector<Variant> vars;
  for (int i = 3; i < argc; ++i) {
    std::string arg = argv[i];
    auto pos = arg.find(':');
    if (pos == std::string::npos) {
      fprintf(stderr, "Bad role:hsaco arg: %s\n", arg.c_str());
      return 1;
    }
    Variant v;
    v.name = arg.substr(0, pos);
    v.hsaco = arg.substr(pos + 1);
    HIP_CHECK(hipModuleLoad(&v.mod, v.hsaco.c_str()));
    HIP_CHECK(hipModuleGetFunction(&v.fn, v.mod, ksym.c_str()));
    vars.push_back(v);
  }

  uint64_t rng = 0x123456789abcdef0ULL;
  std::vector<std::vector<double>> samples_us(vars.size());
  std::vector<int> verified(vars.size(), 1);

  hipEvent_t ev_s, ev_e;
  HIP_CHECK(hipEventCreate(&ev_s));
  HIP_CHECK(hipEventCreate(&ev_e));

  auto run_timed_loop = [&](auto reset_out, auto launch_fn, auto check_fn, int warmup, int nrounds) {
    // 1. Oracle verification pass: Base (index 0) generates in-memory reference; others compare.
    for (size_t vi = 0; vi < vars.size(); ++vi) {
      reset_out();
      launch_fn(vars[vi]);
      HIP_CHECK(hipDeviceSynchronize());
      if (!check_fn(vi, vi == 0)) {
        verified[vi] = 0;
        fprintf(stderr, "[VERIFY FAIL] %s %s\n", kcase.c_str(), vars[vi].name.c_str());
      }
    }
    // 2. Interleaved warmup + measured rounds
    int total = warmup + nrounds;
    for (int r = 0; r < total; ++r) {
      for (size_t k = 0; k < vars.size(); ++k) {
        size_t vi = (r + k) % vars.size();
        reset_out();
        HIP_CHECK(hipEventRecord(ev_s, 0));
        launch_fn(vars[vi]);
        HIP_CHECK(hipEventRecord(ev_e, 0));
        HIP_CHECK(hipEventSynchronize(ev_e));
        float ms = 0.0f;
        HIP_CHECK(hipEventElapsedTime(&ms, ev_s, ev_e));
        if (r >= warmup) samples_us[vi].push_back((double)ms * 1000.0);
      }
    }
  };

  if (kcase == "TPACF") {
    constexpr int N = 16384;
    constexpr size_t WORDS = (size_t)N * N / 4;
    constexpr size_t BYTES = WORDS * sizeof(uint32_t);
    std::vector<double> a0(N), a1(N), a2(N), b0(N), b1(N), b2(N);
    auto gen_sphere = [&](std::vector<double> &x, std::vector<double> &y, std::vector<double> &z) {
      for (int i = 0; i < N; ++i) {
        double cz = urand(rng, -1.0, 1.0);
        double phi = urand(rng, 0.0, 6.28318530717958647692);
        double r = std::sqrt(std::max(0.0, 1.0 - cz * cz));
        x[i] = r * std::cos(phi);
        y[i] = r * std::sin(phi);
        z[i] = cz;
      }
    };
    gen_sphere(a0, a1, a2);
    gen_sphere(b0, b1, b2);
    std::vector<double> bounds(63, -2.0);
    for (int k = 0; k <= 30; ++k) bounds[k] = 0.96 - 0.064 * k;

    double *da0, *da1, *da2, *db0, *db1, *db2;
    uint32_t *dout;
    HIP_CHECK(hipMalloc(&da0, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&da1, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&da2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&db0, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&db1, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&db2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&dout, BYTES));
    HIP_CHECK(hipMemcpy(da0, a0.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(da1, a1.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(da2, a2.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(db0, b0.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(db1, b1.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(db2, b2.data(), N * sizeof(double), hipMemcpyHostToDevice));
    for (auto &v : vars) {
      size_t nbytes = 0;
      HIP_CHECK(hipModuleGetGlobal(&v.extra_sym, &nbytes, v.mod, "binbounds"));
      HIP_CHECK(hipMemcpy((void *)v.extra_sym, bounds.data(), 63 * sizeof(double), hipMemcpyHostToDevice));
    }

    Cartesian ca{da0, da1, da2, nullptr}, cb{db0, db1, db2, nullptr};
    void *dp = dout;
    void *args[] = {&ca, &cb, &dp};
    std::vector<uint32_t> ref(WORDS), got(WORDS);

    run_timed_loop(
        [&]() { HIP_CHECK(hipMemset(dout, 0xa5, BYTES)); },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, 128, 128, 1, 128, 1, 1,
                                          128 * 3 * sizeof(double), 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          if (is_ref) {
            HIP_CHECK(hipMemcpy(ref.data(), dout, BYTES, hipMemcpyDeviceToHost));
            return true;
          }
          HIP_CHECK(hipMemcpy(got.data(), dout, BYTES, hipMemcpyDeviceToHost));
          return std::memcmp(ref.data(), got.data(), BYTES) == 0;
        },
        2, rounds);

    HIP_CHECK(hipFree(da0)); HIP_CHECK(hipFree(da1)); HIP_CHECK(hipFree(da2));
    HIP_CHECK(hipFree(db0)); HIP_CHECK(hipFree(db1)); HIP_CHECK(hipFree(db2));
    HIP_CHECK(hipFree(dout));

  } else if (kcase == "vLLM_quant") {
    constexpr int TOKENS = 65536;
    constexpr int HEADS = 8, DIM = 128, PAGE = 16, STRIDE = 1024;
    constexpr float KG = 1.0f, VG = 1.25f;
    constexpr size_t KV_ELEMS = (size_t)TOKENS * STRIDE;
    constexpr size_t D_BYTES = KV_ELEMS / 2;   // 32 MiB packed FP4
    constexpr size_t S_BYTES = KV_ELEMS / 16;  // 4 MiB E8M0/FP8 scales

    // Deterministic shuffled slots with ~1/17 invalid (-1) padding tokens
    std::vector<int64_t> slots(TOKENS);
    for (int i = 0; i < TOKENS; ++i) slots[i] = i;
    for (int i = TOKENS - 1; i > 0; --i) {
      int j = (int)(splitmix64(rng) % (uint64_t)(i + 1));
      std::swap(slots[i], slots[j]);
    }
    for (int i = 0; i < TOKENS; i += 17) slots[i] = -1;

    // Independent N(0,1) BF16 activations (matching standard KV-Cache distribution) + ~1% zero 16-elem blocks
    auto f32_to_bf16 = [](float f) -> uint16_t {
      uint32_t u;
      std::memcpy(&u, &f, 4);
      u += 0x7fffu + ((u >> 16) & 1u);
      return (uint16_t)(u >> 16);
    };
    auto fast_gauss_bf16 = [&](uint64_t &st) -> uint16_t {
      uint64_t r = splitmix64(st);
      // Sum of 4 independent 16-bit uniforms -> mean 0, std 1.0 (range ~[-3.46, 3.46])
      int s = (int)(r & 0xffffu) + (int)((r >> 16) & 0xffffu) +
              (int)((r >> 32) & 0xffffu) + (int)((r >> 48) & 0xffffu) - 131070;
      float f = (float)s * (1.7320508f / 65536.0f);
      return f32_to_bf16(f);
    };
    std::vector<uint16_t> hkey(KV_ELEMS, 0), hval(KV_ELEMS, 0);
    for (int t = 0; t < TOKENS; ++t) {
      if (slots[t] < 0) continue;
      size_t base = (size_t)t * STRIDE;
      for (int g = 0; g < STRIDE; g += 16) {
        if ((splitmix64(rng) % 100) != 0) {
          for (int c = 0; c < 16; ++c) hkey[base + g + c] = fast_gauss_bf16(rng);
        }
        if ((splitmix64(rng) % 100) != 0) {
          for (int c = 0; c < 16; ++c) hval[base + g + c] = fast_gauss_bf16(rng);
        }
      }
    }

    uint16_t *dkey, *dval;
    int64_t *dslots;
    uint8_t *dkd, *dvd, *dks, *dvs;
    HIP_CHECK(hipMalloc(&dkey, KV_ELEMS * sizeof(uint16_t)));
    HIP_CHECK(hipMalloc(&dval, KV_ELEMS * sizeof(uint16_t)));
    HIP_CHECK(hipMalloc(&dslots, TOKENS * sizeof(int64_t)));
    HIP_CHECK(hipMalloc(&dkd, D_BYTES));
    HIP_CHECK(hipMalloc(&dvd, D_BYTES));
    HIP_CHECK(hipMalloc(&dks, S_BYTES));
    HIP_CHECK(hipMalloc(&dvs, S_BYTES));
    HIP_CHECK(hipMemcpy(dkey, hkey.data(), KV_ELEMS * sizeof(uint16_t), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(dval, hval.data(), KV_ELEMS * sizeof(uint16_t), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(dslots, slots.data(), TOKENS * sizeof(int64_t), hipMemcpyHostToDevice));

    int heads = HEADS, dim = DIM, page = PAGE, stride = STRIDE;
    float kg = KG, vg = VG;
    void *args[] = {&dkey, &dval, &dslots, &dkd, &dvd, &dks, &dvs,
                    &heads, &dim, &page, &stride, &kg, &vg};
    std::vector<uint8_t> rkd(D_BYTES), rvd(D_BYTES), rks(S_BYTES), rvs(S_BYTES);
    std::vector<uint8_t> gkd(D_BYTES), gvd(D_BYTES), gks(S_BYTES), gvs(S_BYTES);

    run_timed_loop(
        [&]() {
          HIP_CHECK(hipMemset(dkd, 0xa5, D_BYTES));
          HIP_CHECK(hipMemset(dvd, 0xa5, D_BYTES));
          HIP_CHECK(hipMemset(dks, 0xa5, S_BYTES));
          HIP_CHECK(hipMemset(dvs, 0xa5, S_BYTES));
        },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, TOKENS, 1, 1, 64, 1, 1, 0, 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          if (is_ref) {
            HIP_CHECK(hipMemcpy(rkd.data(), dkd, D_BYTES, hipMemcpyDeviceToHost));
            HIP_CHECK(hipMemcpy(rvd.data(), dvd, D_BYTES, hipMemcpyDeviceToHost));
            HIP_CHECK(hipMemcpy(rks.data(), dks, S_BYTES, hipMemcpyDeviceToHost));
            HIP_CHECK(hipMemcpy(rvs.data(), dvs, S_BYTES, hipMemcpyDeviceToHost));
            return true;
          }
          HIP_CHECK(hipMemcpy(gkd.data(), dkd, D_BYTES, hipMemcpyDeviceToHost));
          HIP_CHECK(hipMemcpy(gvd.data(), dvd, D_BYTES, hipMemcpyDeviceToHost));
          HIP_CHECK(hipMemcpy(gks.data(), dks, S_BYTES, hipMemcpyDeviceToHost));
          HIP_CHECK(hipMemcpy(gvs.data(), dvs, S_BYTES, hipMemcpyDeviceToHost));
          return std::memcmp(rkd.data(), gkd.data(), D_BYTES) == 0 &&
                 std::memcmp(rvd.data(), gvd.data(), D_BYTES) == 0 &&
                 std::memcmp(rks.data(), gks.data(), S_BYTES) == 0 &&
                 std::memcmp(rvs.data(), gvs.data(), S_BYTES) == 0;
        },
        2, rounds);

    HIP_CHECK(hipFree(dkey)); HIP_CHECK(hipFree(dval)); HIP_CHECK(hipFree(dslots));
    HIP_CHECK(hipFree(dkd)); HIP_CHECK(hipFree(dvd)); HIP_CHECK(hipFree(dks)); HIP_CHECK(hipFree(dvs));

  } else if (kcase == "cholla_exact") {
    int N = 65536;
    double gamma = 1.4;
    std::vector<double> hL(5 * N), hR(5 * N);
    for (int i = 0; i < N; ++i) {
      int reg = i % 8;
      double dL = urand(rng, 0.2, 3.0), dR = urand(rng, 0.2, 3.0);
      double pL = (reg & 1) ? urand(rng, 2.0, 8.0) : urand(rng, 0.1, 0.8);
      double pR = (reg & 2) ? urand(rng, 2.0, 8.0) : urand(rng, 0.1, 0.8);
      double uL = (reg & 4) ? urand(rng, 0.5, 3.0) : urand(rng, -3.0, -0.5);
      double uR = (reg & 4) ? urand(rng, -0.5, 2.0) : urand(rng, -2.0, 0.5);
      hL[i + 0 * N] = dL; hL[i + 1 * N] = uL; hL[i + 2 * N] = urand(rng, -1, 1); hL[i + 3 * N] = urand(rng, -1, 1); hL[i + 4 * N] = pL;
      hR[i + 0 * N] = dR; hR[i + 1 * N] = uR; hR[i + 2 * N] = urand(rng, -1, 1); hR[i + 3 * N] = urand(rng, -1, 1); hR[i + 4 * N] = pR;
    }
    double *d0, *d1, *d2;
    size_t out_n = (size_t)5 * N;
    HIP_CHECK(hipMalloc(&d0, out_n * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, out_n * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, out_n * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hL.data(), out_n * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hR.data(), out_n * sizeof(double), hipMemcpyHostToDevice));
    void *args[] = {&d0, &d1, &d2, &N, &gamma};
    std::vector<double> ref(out_n), got(out_n);

    run_timed_loop(
        [&]() { HIP_CHECK(hipMemset(d2, 0, out_n * sizeof(double))); },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, N / 256, 1, 1, 256, 1, 1, 0, 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          if (is_ref) {
            HIP_CHECK(hipMemcpy(ref.data(), d2, out_n * sizeof(double), hipMemcpyDeviceToHost));
            return true;
          }
          HIP_CHECK(hipMemcpy(got.data(), d2, out_n * sizeof(double), hipMemcpyDeviceToHost));
          for (size_t k = 0; k < out_n; ++k) {
            if (std::isnan(ref[k]) != std::isnan(got[k])) return false;
            if (!std::isnan(ref[k]) && std::fabs(ref[k] - got[k]) > 1e-5 * std::max(1.0, std::fabs(ref[k])))
              return false;
          }
          return true;
        },
        2, rounds);

    HIP_CHECK(hipFree(d0)); HIP_CHECK(hipFree(d1)); HIP_CHECK(hipFree(d2));

  } else if (kcase == "rsbench_faddeeva") {
    int N = 65536;
    std::vector<double> hR(N), hI(N);
    for (int i = 0; i < N; ++i) {
      if (i % 4 == 0) { hR[i] = urand(rng, -3.5, 3.5); hI[i] = urand(rng, 0.2, 3.5); }
      else { hR[i] = urand(rng, 6.5, 25.0); hI[i] = urand(rng, 0.2, 6.0); }
    }
    double *d0, *d1, *d2, *d3;
    HIP_CHECK(hipMalloc(&d0, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d3, N * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hR.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hI.data(), N * sizeof(double), hipMemcpyHostToDevice));
    void *args[] = {&d0, &d1, &d2, &d3, &N};
    std::vector<double> ref(2 * N), got(2 * N);

    run_timed_loop(
        [&]() {
          HIP_CHECK(hipMemset(d2, 0, N * sizeof(double)));
          HIP_CHECK(hipMemset(d3, 0, N * sizeof(double)));
        },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, N / 256, 1, 1, 256, 1, 1, 0, 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          auto &dst = is_ref ? ref : got;
          HIP_CHECK(hipMemcpy(dst.data(), d2, N * sizeof(double), hipMemcpyDeviceToHost));
          HIP_CHECK(hipMemcpy(dst.data() + N, d3, N * sizeof(double), hipMemcpyDeviceToHost));
          if (is_ref) return true;
          for (size_t k = 0; k < (size_t)2 * N; ++k) {
            if (std::isnan(ref[k]) != std::isnan(got[k])) return false;
            if (!std::isnan(ref[k]) && std::fabs(ref[k] - got[k]) > 1e-5 * std::max(1.0, std::fabs(ref[k])))
              return false;
          }
          return true;
        },
        2, rounds);

    HIP_CHECK(hipFree(d0)); HIP_CHECK(hipFree(d1)); HIP_CHECK(hipFree(d2)); HIP_CHECK(hipFree(d3));

  } else if (kcase == "HLLD") {
    int N = 1048576;
    double gamma = 5.0 / 3.0;
    int dir = 0, n_fields = 7;
    std::vector<double> hL((size_t)7 * N), hR((size_t)7 * N), hBx(N);
    for (int i = 0; i < N; ++i) {
      int reg = i % 6;
      double dL = urand(rng, 0.7, 1.3), dR = urand(rng, 0.7, 1.3);
      double pL = urand(rng, 0.6, 1.8), pR = urand(rng, 0.6, 1.8);
      double vxL, vxR;
      if (reg == 0) { vxL = urand(rng, 4.5, 6.0); vxR = urand(rng, 4.0, 6.0); }
      else if (reg == 1) { vxL = urand(rng, -6.0, -4.5); vxR = urand(rng, -6.0, -4.0); }
      else if (reg == 2) { vxL = urand(rng, 1.0, 2.5); vxR = urand(rng, 0.4, 1.8); }
      else if (reg == 3) { vxL = urand(rng, -1.8, -0.4); vxR = urand(rng, -2.5, -1.0); }
      else if (reg == 4) { vxL = urand(rng, 0.05, 0.5); vxR = urand(rng, -0.2, 0.2); }
      else { vxL = urand(rng, -0.2, 0.2); vxR = urand(rng, -0.5, -0.05); }
      double vyL = urand(rng, -0.4, 0.4), vzL = urand(rng, -0.4, 0.4);
      double vyR = urand(rng, -0.4, 0.4), vzR = urand(rng, -0.4, 0.4);
      double byL = urand(rng, -0.4, 0.4), bzL = urand(rng, -0.4, 0.4);
      double byR = urand(rng, -0.4, 0.4), bzR = urand(rng, -0.4, 0.4);
      double bx = urand(rng, 0.1, 0.6);
      double eL = pL / (gamma - 1.0) + 0.5 * dL * (vxL * vxL + vyL * vyL + vzL * vzL) + 0.5 * (bx * bx + byL * byL + bzL * bzL);
      double eR = pR / (gamma - 1.0) + 0.5 * dR * (vxR * vxR + vyR * vyR + vzR * vzR) + 0.5 * (bx * bx + byR * byR + bzR * bzR);
      hL[i + (size_t)0 * N] = dL; hL[i + (size_t)1 * N] = dL * vxL; hL[i + (size_t)2 * N] = dL * vyL; hL[i + (size_t)3 * N] = dL * vzL;
      hL[i + (size_t)4 * N] = eL; hL[i + (size_t)5 * N] = byL; hL[i + (size_t)6 * N] = bzL;
      hR[i + (size_t)0 * N] = dR; hR[i + (size_t)1 * N] = dR * vxR; hR[i + (size_t)2 * N] = dR * vyR; hR[i + (size_t)3 * N] = dR * vzR;
      hR[i + (size_t)4 * N] = eR; hR[i + (size_t)5 * N] = byR; hR[i + (size_t)6 * N] = bzR;
      hBx[i] = bx;
    }
    double *dL, *dR, *dBx, *dFlux;
    size_t flx_n = (size_t)7 * N;
    HIP_CHECK(hipMalloc(&dL, flx_n * sizeof(double)));
    HIP_CHECK(hipMalloc(&dR, flx_n * sizeof(double)));
    HIP_CHECK(hipMalloc(&dBx, (size_t)N * sizeof(double)));
    HIP_CHECK(hipMalloc(&dFlux, flx_n * sizeof(double)));
    HIP_CHECK(hipMemcpy(dL, hL.data(), flx_n * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(dR, hR.data(), flx_n * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(dBx, hBx.data(), (size_t)N * sizeof(double), hipMemcpyHostToDevice));
    void *args[] = {&dL, &dR, &dBx, &dFlux, &N, &gamma, &dir, &n_fields};
    std::vector<double> ref(flx_n), got(flx_n);

    run_timed_loop(
        [&]() { HIP_CHECK(hipMemset(dFlux, 0, flx_n * sizeof(double))); },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, N / 128, 1, 1, 128, 1, 1, 0, 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          if (is_ref) {
            HIP_CHECK(hipMemcpy(ref.data(), dFlux, flx_n * sizeof(double), hipMemcpyDeviceToHost));
            return true;
          }
          HIP_CHECK(hipMemcpy(got.data(), dFlux, flx_n * sizeof(double), hipMemcpyDeviceToHost));
          for (size_t k = 0; k < flx_n; ++k) {
            if (std::isnan(ref[k]) != std::isnan(got[k])) return false;
            if (!std::isnan(ref[k]) && std::fabs(ref[k] - got[k]) > 1e-9 + 1e-9 * std::fabs(ref[k]))
              return false;
          }
          return true;
        },
        2, rounds);

    HIP_CHECK(hipFree(dL)); HIP_CHECK(hipFree(dR)); HIP_CHECK(hipFree(dBx)); HIP_CHECK(hipFree(dFlux));

  } else if (kcase == "CED-NMS") {
    int rows = 1026, cols = 1026;
    size_t sz = (size_t)rows * cols;
    std::vector<uint8_t> hdata(sz), htheta(sz);
    static const uint8_t th_lut[9] = {0, 0, 45, 45, 90, 90, 135, 135, 255};
    for (size_t i = 0; i < sz; ++i) {
      uint64_t r = splitmix64(rng);
      hdata[i] = (uint8_t)(r & 0xff);
      htheta[i] = th_lut[(r >> 8) % 9];
    }
    uint8_t *ddata, *dout, *dtheta;
    HIP_CHECK(hipMalloc(&ddata, sz));
    HIP_CHECK(hipMalloc(&dout, sz));
    HIP_CHECK(hipMalloc(&dtheta, sz));
    HIP_CHECK(hipMemcpy(ddata, hdata.data(), sz, hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(dtheta, htheta.data(), sz, hipMemcpyHostToDevice));
    void *args[] = {&ddata, &dout, &dtheta, &rows, &cols};
    std::vector<uint8_t> ref(sz), got(sz);

    run_timed_loop(
        [&]() { HIP_CHECK(hipMemset(dout, 0xa5, sz)); },
        [&](Variant &v) {
          HIP_CHECK(hipModuleLaunchKernel(v.fn, 64, 64, 1, 16, 16, 1, 0, 0, args, nullptr));
        },
        [&](size_t, bool is_ref) -> bool {
          if (is_ref) {
            HIP_CHECK(hipMemcpy(ref.data(), dout, sz, hipMemcpyDeviceToHost));
            return true;
          }
          HIP_CHECK(hipMemcpy(got.data(), dout, sz, hipMemcpyDeviceToHost));
          return std::memcmp(ref.data(), got.data(), sz) == 0;
        },
        2, rounds);

    HIP_CHECK(hipFree(ddata)); HIP_CHECK(hipFree(dout)); HIP_CHECK(hipFree(dtheta));
  }

  HIP_CHECK(hipEventDestroy(ev_s));
  HIP_CHECK(hipEventDestroy(ev_e));
  for (auto &v : vars) HIP_CHECK(hipModuleUnload(v.mod));

  int all_ok = 1;
  for (size_t vi = 0; vi < vars.size(); ++vi) {
    double med = median_vec(samples_us[vi]);
    printf("RESULT %s %.6f %d\n", vars[vi].name.c_str(), med, verified[vi]);
    if (!verified[vi]) all_ok = 0;
  }
  return all_ok ? 0 : 3;
}
