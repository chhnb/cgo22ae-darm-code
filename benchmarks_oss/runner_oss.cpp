// Unified HIP GPU runner for benchmarks_oss/ open-source scientific kernels.
// Supports interleaved A/B/C timing via hipEventElapsedTime + numerical verification vs Base.
#include <hip/hip_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define HIP_CHECK(call)                                                        \
  do {                                                                         \
    hipError_t e = (call);                                                     \
    if (e != hipSuccess) {                                                     \
      fprintf(stderr, "HIP error %s:%d: %s\n", __FILE__, __LINE__,             \
              hipGetErrorString(e));                                           \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

struct Variant {
  std::string name;
  std::string hsaco;
  hipModule_t mod = nullptr;
  hipFunction_t fn = nullptr;
  std::vector<float> times_ms;
  double max_abs = 0.0;
  double max_rel = 0.0;
};

static double median_val(std::vector<float> v) {
  std::sort(v.begin(), v.end());
  size_t m = v.size() / 2;
  return (v.size() % 2 == 1) ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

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

int main(int argc, char **argv) {
  if (argc < 6) {
    fprintf(stderr, "Usage: %s <case> <N> <iters> <rounds> <name1:hsaco1> [name2:hsaco2 ...]\n", argv[0]);
    return 1;
  }
  std::string kcase = argv[1];
  int N = atoi(argv[2]);
  int iters = atoi(argv[3]);
  int rounds = atoi(argv[4]);

  std::string ksym;
  if (kcase == "cholla_hlld") ksym = "cholla_hlld_kernel";
  else if (kcase == "athena_hlld") ksym = "athena_hlld_kernel";
  else if (kcase == "cholla_exact") ksym = "cholla_exact_kernel";
  else if (kcase == "su2_ausm_up") ksym = "su2_ausm_up_kernel";
  else if (kcase == "quantlib_ivol") ksym = "quantlib_ivol_kernel";
  else if (kcase == "rsbench_faddeeva") ksym = "rsbench_faddeeva_kernel";
  else if (kcase == "opencv_hsv_lab") ksym = "opencv_hsv_lab_kernel";
  else {
    fprintf(stderr, "Unknown case: %s\n", kcase.c_str());
    return 1;
  }

  std::vector<Variant> vars;
  for (int i = 5; i < argc; ++i) {
    std::string arg = argv[i];
    auto pos = arg.find(':');
    Variant v;
    v.name = arg.substr(0, pos);
    v.hsaco = arg.substr(pos + 1);
    HIP_CHECK(hipModuleLoad(&v.mod, v.hsaco.c_str()));
    HIP_CHECK(hipModuleGetFunction(&v.fn, v.mod, ksym.c_str()));
    vars.push_back(v);
  }

  int block = 256;
  int grid = (N + block - 1) / block;
  uint64_t rng = 0x123456789abcdef0ULL;

  // Allocate case-specific device buffers + launch lambda + output reader
  std::vector<double> ref_out_d;
  std::vector<float> ref_out_f;
  size_t out_count = 0;
  bool is_float_out = false;

  void *d0 = nullptr, *d1 = nullptr, *d2 = nullptr, *d3 = nullptr, *d4 = nullptr, *d5 = nullptr;
  double gamma = 1.4, minf = 0.2;

  if (kcase == "cholla_hlld" || kcase == "athena_hlld") {
    std::vector<double> hL(7 * N), hR(7 * N), hBx(N);
    for (int i = 0; i < N; ++i) {
      // Span all 6 MHD HLLD wave-fan regimes across lanes in each wavefront!
      int reg = i % 6;
      double dL = urand(rng, 0.5, 2.5), dR = urand(rng, 0.5, 2.5);
      double pL = urand(rng, 0.2, 2.0), pR = urand(rng, 0.2, 2.0);
      double vxL, vxR;
      if (reg == 0) { vxL = urand(rng, 4.0, 6.0); vxR = urand(rng, 3.5, 5.5); }       // S_L > 0 (supersonic R)
      else if (reg == 1) { vxL = urand(rng, -6.0, -4.0); vxR = urand(rng, -5.5, -3.5); } // S_R < 0 (supersonic L)
      else if (reg == 2) { vxL = urand(rng, 1.0, 2.0); vxR = urand(rng, 0.4, 1.4); }  // L*
      else if (reg == 3) { vxL = urand(rng, -1.4, -0.4); vxR = urand(rng, -2.0, -1.0); } // R*
      else if (reg == 4) { vxL = urand(rng, 0.1, 0.5); vxR = urand(rng, -0.2, 0.2); } // L**
      else { vxL = urand(rng, -0.2, 0.2); vxR = urand(rng, -0.5, -0.1); }             // R**
      hL[i + 0 * N] = dL; hL[i + 1 * N] = vxL; hL[i + 2 * N] = urand(rng, -1, 1); hL[i + 3 * N] = urand(rng, -1, 1);
      hL[i + 4 * N] = pL; hL[i + 5 * N] = urand(rng, -1.5, 1.5); hL[i + 6 * N] = urand(rng, -1.5, 1.5);
      hR[i + 0 * N] = dR; hR[i + 1 * N] = vxR; hR[i + 2 * N] = urand(rng, -1, 1); hR[i + 3 * N] = urand(rng, -1, 1);
      hR[i + 4 * N] = pR; hR[i + 5 * N] = urand(rng, -1.5, 1.5); hR[i + 6 * N] = urand(rng, -1.5, 1.5);
      hBx[i] = (i % 17 == 0) ? 0.0 : urand(rng, -1.2, 1.2);
    }
    out_count = 7ULL * N;
    HIP_CHECK(hipMalloc(&d0, 7 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, 7 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d3, out_count * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hL.data(), 7 * N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hR.data(), 7 * N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d2, hBx.data(), N * sizeof(double), hipMemcpyHostToDevice));
  } else if (kcase == "cholla_exact") {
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
    out_count = 5ULL * N;
    HIP_CHECK(hipMalloc(&d0, 5 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, 5 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, out_count * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hL.data(), 5 * N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hR.data(), 5 * N * sizeof(double), hipMemcpyHostToDevice));
  } else if (kcase == "su2_ausm_up") {
    std::vector<double> hL(5 * N), hR(5 * N), hN(3 * N);
    for (int i = 0; i < N; ++i) {
      int reg = i % 4; // span subsonic/supersonic L & R and +/- mass flux
      double uL = (reg & 1) ? urand(rng, 1.5, 3.0) : urand(rng, -0.6, 0.6);
      double uR = (reg & 2) ? urand(rng, -3.0, -1.5) : urand(rng, -0.6, 0.6);
      hL[i + 0 * N] = urand(rng, 0.5, 2.0); hL[i + 1 * N] = uL; hL[i + 2 * N] = urand(rng, -0.5, 0.5); hL[i + 3 * N] = urand(rng, -0.5, 0.5); hL[i + 4 * N] = urand(rng, 0.5, 2.0);
      hR[i + 0 * N] = urand(rng, 0.5, 2.0); hR[i + 1 * N] = uR; hR[i + 2 * N] = urand(rng, -0.5, 0.5); hR[i + 3 * N] = urand(rng, -0.5, 0.5); hR[i + 4 * N] = urand(rng, 0.5, 2.0);
      hN[i + 0 * N] = urand(rng, 0.5, 1.5); hN[i + 1 * N] = urand(rng, -0.5, 0.5); hN[i + 2 * N] = urand(rng, -0.5, 0.5);
    }
    out_count = 5ULL * N;
    HIP_CHECK(hipMalloc(&d0, 5 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, 5 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, 3 * N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d3, out_count * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hL.data(), 5 * N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hR.data(), 5 * N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d2, hN.data(), 3 * N * sizeof(double), hipMemcpyHostToDevice));
  } else if (kcase == "quantlib_ivol") {
    std::vector<double> hK(N), hF(N), hP(N), hDf(N);
    std::vector<int> hCall(N);
    for (int i = 0; i < N; ++i) {
      double K = urand(rng, 80.0, 120.0);
      double F = (i & 1) ? K * urand(rng, 1.01, 1.45) : K * urand(rng, 0.65, 0.99);
      double df = urand(rng, 0.90, 0.99);
      int isCall = (i >> 1) & 1;
      // Black-76 exact price from random sigma in [0.05, 1.2] so beta spans <0.5 and >=0.5!
      double sig = ((i >> 2) & 1) ? urand(rng, 0.55, 1.4) : urand(rng, 0.08, 0.35);
      double d1 = (log(F / K) + 0.5 * sig * sig) / sig;
      double d2 = d1 - sig;
      auto ncdf = [](double x) { return 0.5 * erfc(-x * 0.7071067811865475); };
      double price = isCall ? df * (F * ncdf(d1) - K * ncdf(d2)) : df * (K * ncdf(-d2) - F * ncdf(-d1));
      hK[i] = K; hF[i] = F; hP[i] = std::max(price, 1e-6); hDf[i] = df; hCall[i] = isCall;
    }
    out_count = N;
    HIP_CHECK(hipMalloc(&d0, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d3, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d4, N * sizeof(int)));
    HIP_CHECK(hipMalloc(&d5, out_count * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hK.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hF.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d2, hP.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d3, hDf.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d4, hCall.data(), N * sizeof(int), hipMemcpyHostToDevice));
  } else if (kcase == "rsbench_faddeeva") {
    std::vector<double> hR(N), hI(N);
    for (int i = 0; i < N; ++i) {
      // Mix near-resonance (|Z| < 6) and far-wing (|Z| >= 6) across lanes!
      if (i % 4 == 0) { hR[i] = urand(rng, -3.5, 3.5); hI[i] = urand(rng, 0.2, 3.5); }
      else { hR[i] = urand(rng, 6.5, 25.0); hI[i] = urand(rng, 0.2, 6.0); }
    }
    out_count = 2ULL * N;
    HIP_CHECK(hipMalloc(&d0, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d1, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d2, N * sizeof(double)));
    HIP_CHECK(hipMalloc(&d3, N * sizeof(double)));
    HIP_CHECK(hipMemcpy(d0, hR.data(), N * sizeof(double), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hI.data(), N * sizeof(double), hipMemcpyHostToDevice));
  } else if (kcase == "opencv_hsv_lab") {
    is_float_out = true;
    std::vector<float> hH(N), hS(N), hV(N);
    for (int i = 0; i < N; ++i) {
      hH[i] = (float)urand(rng, 0.0, 0.9999);
      hS[i] = (float)urand(rng, 0.05, 1.0);
      hV[i] = (i % 5 == 0) ? (float)urand(rng, 0.001, 0.038) : (float)urand(rng, 0.06, 1.0);
    }
    out_count = 3ULL * N;
    HIP_CHECK(hipMalloc(&d0, N * sizeof(float)));
    HIP_CHECK(hipMalloc(&d1, N * sizeof(float)));
    HIP_CHECK(hipMalloc(&d2, N * sizeof(float)));
    HIP_CHECK(hipMalloc(&d3, N * sizeof(float)));
    HIP_CHECK(hipMalloc(&d4, N * sizeof(float)));
    HIP_CHECK(hipMalloc(&d5, N * sizeof(float)));
    HIP_CHECK(hipMemcpy(d0, hH.data(), N * sizeof(float), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d1, hS.data(), N * sizeof(float), hipMemcpyHostToDevice));
    HIP_CHECK(hipMemcpy(d2, hV.data(), N * sizeof(float), hipMemcpyHostToDevice));
  }

  auto launch = [&](hipFunction_t fn) {
    if (kcase == "cholla_hlld" || kcase == "athena_hlld") {
      void *args[] = {&d0, &d1, &d2, &d3, &N, &gamma};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    } else if (kcase == "cholla_exact") {
      void *args[] = {&d0, &d1, &d2, &N, &gamma};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    } else if (kcase == "su2_ausm_up") {
      void *args[] = {&d0, &d1, &d2, &d3, &N, &gamma, &minf};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    } else if (kcase == "quantlib_ivol") {
      void *args[] = {&d0, &d1, &d2, &d3, &d4, &d5, &N};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    } else if (kcase == "rsbench_faddeeva") {
      void *args[] = {&d0, &d1, &d2, &d3, &N};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    } else if (kcase == "opencv_hsv_lab") {
      void *args[] = {&d0, &d1, &d2, &d3, &d4, &d5, &N};
      HIP_CHECK(hipModuleLaunchKernel(fn, grid, 1, 1, block, 1, 1, 0, 0, args, nullptr));
    }
  };

  auto fetch_out = [&](std::vector<double> &outd, std::vector<float> &outf) {
    if (!is_float_out) {
      outd.resize(out_count);
      if (kcase == "rsbench_faddeeva") {
        HIP_CHECK(hipMemcpy(outd.data(), d2, N * sizeof(double), hipMemcpyDeviceToHost));
        HIP_CHECK(hipMemcpy(outd.data() + N, d3, N * sizeof(double), hipMemcpyDeviceToHost));
      } else {
        void *dout = (kcase == "cholla_exact") ? d2 : (kcase == "quantlib_ivol" ? d5 : d3);
        HIP_CHECK(hipMemcpy(outd.data(), dout, out_count * sizeof(double), hipMemcpyDeviceToHost));
      }
    } else {
      outf.resize(out_count);
      HIP_CHECK(hipMemcpy(outf.data(), d3, N * sizeof(float), hipMemcpyDeviceToHost));
      HIP_CHECK(hipMemcpy(outf.data() + N, d4, N * sizeof(float), hipMemcpyDeviceToHost));
      HIP_CHECK(hipMemcpy(outf.data() + 2 * N, d5, N * sizeof(float), hipMemcpyDeviceToHost));
    }
  };

  // Correctness check vs vars[0] (Base)
  for (size_t vi = 0; vi < vars.size(); ++vi) {
    launch(vars[vi].fn);
    HIP_CHECK(hipDeviceSynchronize());
    std::vector<double> cd; std::vector<float> cf;
    fetch_out(cd, cf);
    if (vi == 0) {
      ref_out_d = std::move(cd);
      ref_out_f = std::move(cf);
    } else {
      double ma = 0.0, mr = 0.0;
      if (!is_float_out) {
        for (size_t k = 0; k < out_count; ++k) {
          double a = ref_out_d[k], b = cd[k];
          if (std::isnan(a) != std::isnan(b)) { ma = 1e30; mr = 1e30; break; }
          if (std::isnan(a)) continue;
          double d = std::fabs(a - b);
          ma = std::max(ma, d);
          mr = std::max(mr, d / std::max(1.0, std::fabs(a)));
        }
      } else {
        for (size_t k = 0; k < out_count; ++k) {
          double a = ref_out_f[k], b = cf[k];
          if (std::isnan(a) != std::isnan(b)) { ma = 1e30; mr = 1e30; break; }
          if (std::isnan(a)) continue;
          double d = std::fabs(a - b);
          ma = std::max(ma, d);
          mr = std::max(mr, d / std::max(1.0, std::fabs(a)));
        }
      }
      vars[vi].max_abs = ma;
      vars[vi].max_rel = mr;
    }
  }

  // Warmup
  for (auto &v : vars) {
    for (int it = 0; it < 3; ++it) launch(v.fn);
  }
  HIP_CHECK(hipDeviceSynchronize());

  hipEvent_t ev0, ev1;
  HIP_CHECK(hipEventCreate(&ev0));
  HIP_CHECK(hipEventCreate(&ev1));

  // Interleaved rounds
  for (int r = 0; r < rounds; ++r) {
    for (size_t k = 0; k < vars.size(); ++k) {
      size_t idx = (r + k) % vars.size();
      HIP_CHECK(hipEventRecord(ev0));
      for (int it = 0; it < iters; ++it) launch(vars[idx].fn);
      HIP_CHECK(hipEventRecord(ev1));
      HIP_CHECK(hipEventSynchronize(ev1));
      float ms = 0.0f;
      HIP_CHECK(hipEventElapsedTime(&ms, ev0, ev1));
      vars[idx].times_ms.push_back(ms / iters);
    }
  }

  double base_ms = median_val(vars[0].times_ms);
  for (auto &v : vars) {
    double med = median_val(v.times_ms);
    double mn = *std::min_element(v.times_ms.begin(), v.times_ms.end());
    double mx = *std::max_element(v.times_ms.begin(), v.times_ms.end());
    printf("RESULT %s %s med_ms=%.4f min_ms=%.4f max_ms=%.4f spd=%.4f maxAbs=%.3e maxRel=%.3e\n",
           kcase.c_str(), v.name.c_str(), med, mn, mx, base_ms / med, v.max_abs, v.max_rel);
  }
  return 0;
}
