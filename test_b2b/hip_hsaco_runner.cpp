// Minimal ROCm HIP HSACO runner for verifying and benchmarking LLVM-compiled
// AMDGPU kernels (Baseline vs DARM-SW vs DDG-B2B) on real AMD GPU hardware.
#include <hip/hip_runtime.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define HIP_CHECK(call)                                                        \
  do {                                                                         \
    hipError_t err = (call);                                                   \
    if (err != hipSuccess) {                                                   \
      fprintf(stderr, "HIP error %d (%s) at %s:%d\n", (int)err,                \
              hipGetErrorString(err), __FILE__, __LINE__);                     \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

static double benchmarkKernel(hipFunction_t fn, int gridX, int blockX,
                              void **args, int warmup, int iters) {
  for (int i = 0; i < warmup; ++i) {
    HIP_CHECK(hipModuleLaunchKernel(fn, gridX, 1, 1, blockX, 1, 1, 0, nullptr,
                                    args, nullptr));
  }
  HIP_CHECK(hipDeviceSynchronize());

  hipEvent_t start, stop;
  HIP_CHECK(hipEventCreate(&start));
  HIP_CHECK(hipEventCreate(&stop));
  HIP_CHECK(hipEventRecord(start));
  for (int i = 0; i < iters; ++i) {
    HIP_CHECK(hipModuleLaunchKernel(fn, gridX, 1, 1, blockX, 1, 1, 0, nullptr,
                                    args, nullptr));
  }
  HIP_CHECK(hipEventRecord(stop));
  HIP_CHECK(hipEventSynchronize(stop));

  float ms = 0.0f;
  HIP_CHECK(hipEventElapsedTime(&ms, start, stop));
  HIP_CHECK(hipEventDestroy(start));
  HIP_CHECK(hipEventDestroy(stop));
  return static_cast<double>(ms) / iters;
}

int main(int argc, char **argv) {
  if (argc < 6) {
    fprintf(stderr,
            "Usage: %s <kernel_name> <base.hsaco> <sw.hsaco> <ddg.hsaco> <N>\n",
            argv[0]);
    return 1;
  }

  std::string kernelName = argv[1];
  const char *paths[3] = {argv[2], argv[3], argv[4]};
  const char *labels[3] = {"Baseline", "DARM-SW", "DDG-B2B"};
  int N = atoi(argv[5]);
  int blockX = 256;
  int gridX = (N + blockX - 1) / blockX;
  size_t bytes = static_cast<size_t>(N + 64) * sizeof(float);

  std::vector<float> hA(N + 64), hB(N + 64), hC(N + 64);
  for (int i = 0; i < N + 64; ++i) {
    hA[i] = 1.0f + static_cast<float>((i * 17) % 97) * 0.03f;
    hB[i] = 0.5f + static_cast<float>((i * 31) % 89) * 0.02f;
    hC[i] = 0.25f + static_cast<float>((i * 13) % 71) * 0.01f;
  }

  float *dA = nullptr, *dB = nullptr, *dC = nullptr, *dOut = nullptr;
  HIP_CHECK(hipMalloc(&dA, bytes));
  HIP_CHECK(hipMalloc(&dB, bytes));
  HIP_CHECK(hipMalloc(&dC, bytes));
  HIP_CHECK(hipMalloc(&dOut, bytes));
  HIP_CHECK(hipMemcpy(dA, hA.data(), bytes, hipMemcpyHostToDevice));
  HIP_CHECK(hipMemcpy(dB, hB.data(), bytes, hipMemcpyHostToDevice));
  HIP_CHECK(hipMemcpy(dC, hC.data(), bytes, hipMemcpyHostToDevice));

  std::vector<float> refOut(N);
  std::vector<float> curOut(N);

  for (int m = 0; m < 3; ++m) {
    hipModule_t mod;
    hipFunction_t fn;
    HIP_CHECK(hipModuleLoad(&mod, paths[m]));
    HIP_CHECK(hipModuleGetFunction(&fn, mod, kernelName.c_str()));
    HIP_CHECK(hipMemset(dOut, 0, bytes));

    void *args4[] = {&dA, &dB, &dC, &dOut, &N};
    double avgMs = benchmarkKernel(fn, gridX, blockX, args4, 15, 100);

    HIP_CHECK(hipMemcpy(curOut.data(), dOut, N * sizeof(float),
                        hipMemcpyDeviceToHost));

    bool ok = true;
    float maxDiff = 0.0f;
    if (m == 0) {
      refOut = curOut;
    } else {
      for (int i = 0; i < N; ++i) {
        float diff = std::fabs(curOut[i] - refOut[i]);
        if (diff > maxDiff)
          maxDiff = diff;
        if (std::isnan(curOut[i]) || diff > 1e-4f)
          ok = false;
      }
    }

    printf("%-24s %-8s | avg_ms=%.4f | verify=%s (max_diff=%.2e)\n",
           kernelName.c_str(), labels[m], avgMs,
           (m == 0 ? "REF" : (ok ? "PASS" : "FAIL")), maxDiff);

    HIP_CHECK(hipModuleUnload(mod));
  }

  HIP_CHECK(hipFree(dA));
  HIP_CHECK(hipFree(dB));
  HIP_CHECK(hipFree(dC));
  HIP_CHECK(hipFree(dOut));
  return 0;
}
