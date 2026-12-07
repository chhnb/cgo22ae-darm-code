#include <hip/hip_runtime.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <string>
#include <vector>
#include "types_TIGRE.hpp"
#include "geometry.inc"

#define CK(x) do { auto e = (x); if (e != hipSuccess) { fprintf(stderr, "%s:%d %s\n", #x, __LINE__, hipGetErrorString(e)); exit(2); } } while (0)

// Standard 3D Shepp-Logan CT head phantom (64x64x64)
static std::vector<float> make_shepp_logan_64() {
  struct Ell { float A, a, b, c, x0, y0, z0, phi; };
  const Ell E[] = {
    { 1.0f,  0.6900f, 0.9200f, 0.810f,  0.00f,  0.000f,  0.000f,   0.0f},
    {-0.8f,  0.6624f, 0.8740f, 0.780f,  0.00f, -0.0184f, 0.000f,   0.0f},
    {-0.2f,  0.1100f, 0.3100f, 0.220f,  0.22f,  0.000f, -0.250f, -18.0f},
    {-0.2f,  0.1600f, 0.4100f, 0.280f, -0.22f,  0.000f, -0.250f,  18.0f},
    { 0.1f,  0.2100f, 0.2500f, 0.410f,  0.00f,  0.350f, -0.250f,   0.0f},
    { 0.1f,  0.0460f, 0.0460f, 0.050f,  0.00f,  0.100f, -0.250f,   0.0f},
    { 0.1f,  0.0460f, 0.0460f, 0.050f,  0.00f, -0.100f, -0.250f,   0.0f},
    { 0.1f,  0.0460f, 0.0230f, 0.050f, -0.08f, -0.605f, -0.250f,   0.0f},
    { 0.1f,  0.0230f, 0.0230f, 0.020f,  0.00f, -0.606f, -0.250f,   0.0f},
    { 0.1f,  0.0230f, 0.0460f, 0.020f,  0.06f, -0.605f, -0.250f,   0.0f},
  };
  const int N = 64;
  std::vector<float> img(N * N * N, 0.0f);
  for (int z = 0; z < N; ++z) {
    float zp = -1.0f + 2.0f * (z + 0.5f) / N;
    for (int y = 0; y < N; ++y) {
      float yp = -1.0f + 2.0f * (y + 0.5f) / N;
      for (int x = 0; x < N; ++x) {
        float xp = -1.0f + 2.0f * (x + 0.5f) / N;
        float val = 0.0f;
        for (const auto &e : E) {
          float rad = e.phi * 3.14159265358979f / 180.0f;
          float c = cosf(rad), s = sinf(rad);
          float dx = xp - e.x0, dy = yp - e.y0, dz = zp - e.z0;
          float xr = dx * c + dy * s;
          float yr = -dx * s + dy * c;
          float r2 = (xr * xr) / (e.a * e.a) + (yr * yr) / (e.b * e.b) + (dz * dz) / (e.c * e.c);
          if (r2 <= 1.0f) val += e.A;
        }
        img[(z * N + y) * N + x] = std::max(0.0f, val);
      }
    }
  }
  return img;
}

int main(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: %s Base.hsaco DARM.hsaco fix12.hsaco\n", argv[0]); return 1; }
  const char *names[3] = {"Base", "DARM", "fix12"};
  const char *sym = "_Z19kernelPixelDetector8GeometryPfiiP13__hip_texture";

  Geometry g{};
  g.nVoxelX = g.nVoxelY = g.nVoxelZ = 64;
  g.sVoxelX = g.sVoxelY = g.sVoxelZ = 256;
  g.dVoxelX = g.dVoxelY = g.dVoxelZ = 4;
  g.nDetecU = g.nDetecV = 128;
  g.dDetecU = g.dDetecV = 3.2f;
  g.sDetecU = g.sDetecV = 409.6f;
  std::vector<float> zero(50, 0), dso(50, 1000), dsd(50, 1536);
  g.offOrigX = g.offOrigY = g.offOrigZ = zero.data();
  g.offDetecU = g.offDetecV = zero.data();
  g.COR = g.dRoll = g.dPitch = g.dYaw = zero.data();
  g.DSO = dso.data();
  g.DSD = dsd.data();

  auto img = make_shepp_logan_64();
  hipArray_t array;
  auto desc = hipCreateChannelDesc<float>();
  auto ext = make_hipExtent(64, 64, 64);
  CK(hipMalloc3DArray(&array, &desc, ext, 0));
  hipMemcpy3DParms copy{};
  copy.srcPtr = make_hipPitchedPtr(img.data(), 64 * 4, 64, 64);
  copy.dstArray = array;
  copy.extent = ext;
  copy.kind = hipMemcpyHostToDevice;
  CK(hipMemcpy3D(&copy));
  hipResourceDesc res{};
  res.resType = hipResourceTypeArray;
  res.res.array.array = array;
  hipTextureDesc td{};
  td.normalizedCoords = 0;
  td.filterMode = hipFilterModePoint;
  td.readMode = hipReadModeElementType;
  for (int i = 0; i < 3; ++i) td.addressMode[i] = hipAddressModeBorder;
  hipTextureObject_t tex;
  CK(hipCreateTextureObject(&tex, &res, &td, nullptr));

  size_t plane = 128 * 128, count = plane * 9;
  float *raw;
  CK(hipMalloc(&raw, (count + 128) * 4));
  float *dst = raw + 64;
  std::vector<float> initial(count + 128, 12345.25f), gpu(count + 128);

  std::vector<Point3D> params(6 * 36);
  for (int batch = 0; batch < 6; ++batch)
    for (int j = 0; j < 9 && batch * 9 + j < 50; ++j) {
      int angle = batch * 9 + j;
      g.alpha = (float)(angle * (2 * acos(-1.0) / 50));
      computeDeltas_Siddon(g, angle, &params[batch * 36 + j * 4],
                           &params[batch * 36 + j * 4 + 1],
                           &params[batch * 36 + j * 4 + 2],
                           &params[batch * 36 + j * 4 + 3]);
    }

  struct Var { std::string name; hipModule_t mod; hipFunction_t fn; hipDeviceptr_t param; };
  Var vars[3];
  for (int k = 0; k < 3; ++k) {
    vars[k].name = names[k];
    CK(hipModuleLoad(&vars[k].mod, argv[k + 1]));
    CK(hipModuleGetFunction(&vars[k].fn, vars[k].mod, sym));
    size_t bytes = 0;
    CK(hipModuleGetGlobal(&vars[k].param, &bytes, vars[k].mod, "projParamsArrayDev"));
  }

  auto launch = [&](Var &v, int b) {
    int total = 50;
    void *args[] = {&g, &dst, &b, &total, &tex};
    CK(hipModuleLaunchKernel(v.fn, 15, 15, 1, 9, 9, 9, 0, nullptr, args, nullptr));
  };

  // Capture Base reference for all 6 batches & verify DARM and fix12
  std::vector<std::vector<float>> ref(6, std::vector<float>(count + 128));
  for (int b = 0; b < 6; ++b) {
    CK(hipMemcpyHtoD(vars[0].param, params.data() + b * 36, 36 * sizeof(Point3D)));
    CK(hipMemcpy(raw, initial.data(), initial.size() * 4, hipMemcpyHostToDevice));
    launch(vars[0], b);
    CK(hipDeviceSynchronize());
    CK(hipMemcpy(ref[b].data(), raw, ref[b].size() * 4, hipMemcpyDeviceToHost));
  }
  double ref_sum = 0.0;
  for (int b = 0; b < 6; ++b)
    for (size_t i = 64; i < 64 + std::min(9, 50 - b * 9) * plane; ++i)
      ref_sum += ref[b][i];
  printf("Base ref checksum=%.6f (non-zero CT sinogram)\n", ref_sum);

  for (int k = 1; k < 3; ++k) {
    double max_abs = 0.0;
    size_t bit_diffs = 0;
    for (int b = 0; b < 6; ++b) {
      CK(hipMemcpyHtoD(vars[k].param, params.data() + b * 36, 36 * sizeof(Point3D)));
      CK(hipMemcpy(raw, initial.data(), initial.size() * 4, hipMemcpyHostToDevice));
      launch(vars[k], b);
      CK(hipDeviceSynchronize());
      CK(hipMemcpy(gpu.data(), raw, gpu.size() * 4, hipMemcpyDeviceToHost));
      for (size_t i = 0; i < gpu.size(); ++i) {
        if (memcmp(&gpu[i], &ref[b][i], 4) != 0) {
          bit_diffs++;
          max_abs = std::max(max_abs, fabs((double)gpu[i] - (double)ref[b][i]));
        }
      }
    }
    printf("VERIFY %-5s vs Base: bit_diffs=%zu max_abs=%.3e\n", names[k], bit_diffs, max_abs);
  }

  // Interleaved benchmark: 3 warmup + 20 measured rounds, summing 6 batches per round
  hipEvent_t st, ed;
  CK(hipEventCreate(&st));
  CK(hipEventCreate(&ed));
  std::vector<double> totals[3];
  for (int rd = 0; rd < 23; ++rd) {
    for (int pos = 0; pos < 3; ++pos) {
      int idx = (rd + pos) % 3;
      double sum_ms = 0.0;
      for (int b = 0; b < 6; ++b) {
        CK(hipMemcpyHtoD(vars[idx].param, params.data() + b * 36, 36 * sizeof(Point3D)));
        CK(hipEventRecord(st));
        launch(vars[idx], b);
        CK(hipEventRecord(ed));
        CK(hipEventSynchronize(ed));
        float ms = 0.0f;
        CK(hipEventElapsedTime(&ms, st, ed));
        sum_ms += ms;
      }
      if (rd >= 3) totals[idx].push_back(sum_ms);
    }
  }
  double meds[3];
  for (int k = 0; k < 3; ++k) {
    std::sort(totals[k].begin(), totals[k].end());
    meds[k] = totals[k][totals[k].size() / 2];
    printf("TIMING %-5s (n=%zu): median=%.4f ms (min=%.4f, max=%.4f)\n",
           names[k], totals[k].size(), meds[k], totals[k].front(), totals[k].back());
  }
  printf("SPEEDUP: DARM/Base=%.4fx | fix12/Base=%.4fx | fix12/DARM=%.4fx\n",
         meds[0] / meds[1], meds[0] / meds[2], meds[1] / meds[2]);
  return 0;
}
