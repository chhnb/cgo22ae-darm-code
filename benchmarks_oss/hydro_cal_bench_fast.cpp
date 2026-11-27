// Standalone hipEvent timing harness for hydro-cal CalculateFluxKernel + full step.
// Compiled on-the-fly by scripts/reproduce_all.py so no /tmp artifacts are required.
#include "functors.cuh"
#include "mesh/side.hpp"
#include "mesh/cell.hpp"
#include "mesh/mesh.hpp"
#include <cstdio>
#include <string>

int main(int argc, char *argv[]) {
  std::string path = argv[1];
  if (path.back() != '/')
    path += '/';
  MeshData mesh_data(path);
  MeshView mesh_view(mesh_data);
  hipStream_t stream;
  HIP_CHECK(hipStreamCreateWithFlags(&stream, hipStreamNonBlocking));

  // Warmup 50 steps so fluid evolves into realistic wet/dry/tidal state.
  for (int step = 1; step <= 50; ++step) {
    CalculateFlux(mesh_view, step, 0, stream);
    UpdateCell(mesh_view, step, 0, stream);
  }
  HIP_CHECK(hipStreamSynchronize(stream));

  hipEvent_t e0, e1, e2;
  HIP_CHECK(hipEventCreate(&e0));
  HIP_CHECK(hipEventCreate(&e1));
  HIP_CHECK(hipEventCreate(&e2));

  // Time 400 evolved steps (Flux + UpdateCell batched async).
  HIP_CHECK(hipEventRecord(e0, stream));
  for (int step = 51; step <= 450; ++step) {
    CalculateFlux(mesh_view, step, 0, stream);
    UpdateCell(mesh_view, step, 0, stream);
  }
  HIP_CHECK(hipEventRecord(e1, stream));
  HIP_CHECK(hipEventSynchronize(e1));
  float tot_ms = 0.0f;
  HIP_CHECK(hipEventElapsedTime(&tot_ms, e0, e1));

  // Time 400 calls of CalculateFlux alone at evolved step 450 state.
  HIP_CHECK(hipEventRecord(e0, stream));
  for (int i = 0; i < 400; ++i) {
    CalculateFlux(mesh_view, 450, 0, stream);
  }
  HIP_CHECK(hipEventRecord(e2, stream));
  HIP_CHECK(hipEventSynchronize(e2));
  float flux_ms = 0.0f;
  HIP_CHECK(hipEventElapsedTime(&flux_ms, e0, e2));

  printf("STEP_US=%.3f FLUX_US=%.3f\n", tot_ms * 1000.0f / 400.0f,
         flux_ms * 1000.0f / 400.0f);
  return 0;
}
