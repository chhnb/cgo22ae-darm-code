// SPDX-License-Identifier: GPL-3.0-only
// Self-contained HIP extraction of cuAdvectionNSWEs2ndCartesianKernel and
// cuHLLCRiemannSolverSWEs from HEMLab/HiPIMS-CUDA (GPL-3.0).
// Original author: Xilin Xia (High-Performance Integrated Modelling System).
// Third-party benchmark source kept under GPL-3.0; separate from compiler core.

#include <hip/hip_runtime.h>
#include <cmath>

namespace GC {

using Scalar = double;
using Flag = unsigned int;

struct Vector2 {
  __host__ __device__ __forceinline__ Vector2(Scalar _x = 0, Scalar _y = 0) : x(_x), y(_y) {}
  Scalar x;
  Scalar y;
};

struct Vector3 {
  __host__ __device__ __forceinline__ Vector3(Scalar _x = 0, Scalar _y = 0, Scalar _z = 0)
      : x(_x), y(_y), z(_z) {}
  __host__ __device__ __forceinline__ Vector3(const Vector2& a) : x(a.x), y(a.y), z(0) {}
  Scalar x;
  Scalar y;
  Scalar z;
};

using Vector = Vector2;

struct Tensor2 {
  __host__ __device__ __forceinline__ Tensor2(Scalar _xx = 0, Scalar _xy = 0,
                                              Scalar _yx = 0, Scalar _yy = 0)
      : xx(_xx), xy(_xy), yx(_yx), yy(_yy) {}
  Scalar xx;
  Scalar xy;
  Scalar yx;
  Scalar yy;
};

using Tensor = Tensor2;

__host__ __device__ __forceinline__ Vector2 operator+(const Vector2& a, const Vector2& b) {
  return Vector2(a.x + b.x, a.y + b.y);
}
__host__ __device__ __forceinline__ Vector2& operator+=(Vector2& a, const Vector2& b) {
  a.x += b.x;
  a.y += b.y;
  return a;
}
__host__ __device__ __forceinline__ Vector2 operator*(const Scalar& s, const Vector2& v) {
  return Vector2(s * v.x, s * v.y);
}
__host__ __device__ __forceinline__ Vector2 operator*(const Vector2& v, const Scalar& s) {
  return Vector2(v.x * s, v.y * s);
}
__host__ __device__ __forceinline__ Vector2 operator/(const Vector2& v, const Scalar& s) {
  return Vector2(v.x / s, v.y / s);
}
__host__ __device__ __forceinline__ Scalar dot(const Vector2& a, const Vector2& b) {
  return a.x * b.x + a.y * b.y;
}
__host__ __device__ __forceinline__ Scalar norm(const Vector2& a) {
  return sqrt(a.x * a.x + a.y * a.y);
}
__host__ __device__ __forceinline__ Vector2 uni(const Vector2& a) {
  if (norm(a) > 1e-15) {
    return Vector2(a.x / norm(a), a.y / norm(a));
  } else {
    return Vector2(0.0, 0.0);
  }
}
__host__ __device__ __forceinline__ Vector2 perpend(const Vector2& a) {
  return Vector2(-a.y, a.x);
}
__host__ __device__ __forceinline__ Vector2 dot(const Tensor2& t, const Vector2& v) {
  return Vector2(t.xx * v.x + t.xy * v.y, t.yx * v.x + t.yy * v.y);
}

class ShortDualHandle {
 protected:
  unsigned int mask;
 public:
  __host__ __device__ __forceinline__ ShortDualHandle(unsigned int x = 0, unsigned int y = 0)
      : mask(0) {
    mask = (mask & (~7u)) | x;
    mask = (mask & 7u) | (y << 3);
  }
  __host__ __device__ __forceinline__ bool is_boundary() const { return (mask & 7u) == 0u; }
  __host__ __device__ __forceinline__ unsigned int get_global_id() const { return mask >> 3; }
};

namespace fv {

template <typename T>
struct RiemannState {
  __host__ __device__ __forceinline__ RiemannState(const T& _L, const T& _R) : L(_L), R(_R) {}
  T L;
  T R;
};

using ScalarRiemannState = RiemannState<Scalar>;
using VectorRiemannState = RiemannState<Vector3>;

struct RiemannFluxSWEs {
  __host__ __device__ __forceinline__ RiemannFluxSWEs(const Scalar& _h, const Vector2& _q)
      : h(_h), q(_q) {}
  Scalar h;
  Vector2 q;
};

__device__ RiemannFluxSWEs cuHLLCRiemannSolverSWEs(
    const Scalar& g, const ScalarRiemannState& h, const VectorRiemannState& q) {
  Scalar h_L = h.L;
  Scalar h_R = h.R;
  Scalar qx_L = q.L.x;
  Scalar qy_L = q.L.y;
  Scalar qx_R = q.R.x;
  Scalar qy_R = q.R.y;
  Scalar u_L, u_R, v_L, v_R;
  Scalar h_small = 1.0e-10;

  if (h_L <= h_small && h_R <= h_small) {
    return RiemannFluxSWEs(0.0, Vector2(0.0, 0.0));
  }

  if (h_L <= h_small) {
    u_L = 0.0;
    v_L = 0.0;
  } else {
    u_L = qx_L / h_L;
    v_L = qy_L / h_L;
  }

  if (h_R <= h_small) {
    u_R = 0.0;
    v_R = 0.0;
  } else {
    u_R = qx_R / h_R;
    v_R = qy_R / h_R;
  }

  Scalar a_L = sqrt(g * h_L);
  Scalar a_R = sqrt(g * h_R);

  Scalar h_star = pow((a_L + a_R) / 2.0 + (u_L - u_R) / 4.0, 2.0) / g;
  Scalar u_star = (u_L + u_R) / 2.0 + a_L - a_R;
  Scalar a_star = sqrt(g * h_star);

  Scalar s_L, s_R;
  if (h_L <= h_small) {
    s_L = u_R - 2.0 * a_R;
  } else {
    s_L = fmin(u_L - a_L, u_star - a_star);
  }

  if (h_R <= h_small) {
    s_R = u_L + 2.0 * a_L;
  } else {
    s_R = fmax(u_R + a_R, u_star + a_star);
  }

  Scalar s_M = (s_L * h_R * (u_R - s_R) - s_R * h_L * (u_L - s_L)) /
               (h_R * (u_R - s_R) - h_L * (u_L - s_L));

  Scalar h_flux_L = qx_L;
  Scalar qx_flux_L = u_L * qx_L + 0.5 * g * h_L * h_L;
  Scalar qy_flux_L = u_L * qy_L;

  Scalar h_flux_R = qx_R;
  Scalar qx_flux_R = u_R * qx_R + 0.5 * g * h_R * h_R;
  Scalar qy_flux_R = u_R * qy_R;

  Scalar h_flux_M = (s_R * h_flux_L - s_L * h_flux_R + s_L * s_R * (h_R - h_L)) / (s_R - s_L);
  Scalar qx_flux_M = (s_R * qx_flux_L - s_L * qx_flux_R + s_L * s_R * (qx_R - qx_L)) / (s_R - s_L);

  Scalar h_flux, qx_flux, qy_flux;
  if (0.0 <= s_L) {
    h_flux = h_flux_L;
    qx_flux = qx_flux_L;
    qy_flux = qy_flux_L;
  } else if (s_L <= 0.0 && 0.0 <= s_M) {
    h_flux = h_flux_M;
    qx_flux = qx_flux_M;
    qy_flux = h_flux_M * v_L;
  } else if (s_M <= 0.0 && 0.0 <= s_R) {
    h_flux = h_flux_M;
    qx_flux = qx_flux_M;
    qy_flux = h_flux_M * v_R;
  } else {
    h_flux = h_flux_R;
    qx_flux = qx_flux_R;
    qy_flux = qy_flux_R;
  }
  return RiemannFluxSWEs(h_flux, Vector2(qx_flux, qy_flux));
}

extern "C" __global__ void hipims_nswes2nd_cartesian(
    Scalar* gravity, Scalar* _gravity_bound, Scalar* h, Scalar* _h_bound,
    Scalar* z, Scalar* _z_bound, Vector* u, Vector* _u_bound,
    Vector* h_gradient, Vector* eta_gradient, Tensor* u_gradient,
    unsigned int phi_size, ShortDualHandle* cell_neigbours,
    unsigned int cell_neighbours_length, Scalar* cell_volume,
    Scalar* h_advection, Vector* hU_advection) {
  unsigned int index = blockDim.x * blockIdx.x + threadIdx.x;
  while (index < phi_size) {
    Scalar g_this = gravity[index];
    Scalar h_this = h[index];
    Scalar z_this = z[index];
    Scalar eta_this = h_this + z_this;
    Vector2 u_this = u[index];
    Vector2 grad_h_this = h_gradient[index];
    Vector2 grad_eta_this = eta_gradient[index];
    Tensor2 grad_u_this = u_gradient[index];
    Scalar volume_this = cell_volume[index];
    Scalar area = sqrt(volume_this);
    Scalar cell_size = sqrt(volume_this);
    Vector2 face_normal[4];
    face_normal[0] = Vector2(0.0, -1.0);
    face_normal[1] = Vector2(1.0, 0.0);
    face_normal[2] = Vector2(0.0, 1.0);
    face_normal[3] = Vector2(-1.0, 0.0);
    Scalar _h_advection(0.0);
    Vector2 _hU_advection(0.0, 0.0);
    for (Flag i = 0; i < 4; ++i) {
      Vector2 normal = face_normal[i];
      Vector2 shear = uni(perpend(normal));
      Vector2 direction_this = 0.5 * normal * cell_size;
      Scalar _h_this = h_this + dot(grad_h_this, direction_this);
      Scalar _eta_this = eta_this + dot(grad_eta_this, direction_this);
      Scalar _z_this = _eta_this - _h_this;
      Vector2 _u_this = u_this + dot(grad_u_this, direction_this);
      ShortDualHandle neib = cell_neigbours[i * cell_neighbours_length + index];
      if (!neib.is_boundary()) {
        Flag id_neib = neib.get_global_id();
        Scalar g_neib = gravity[id_neib];
        Scalar h_neib = h[id_neib];
        Scalar z_neib = z[id_neib];
        Scalar eta_neib = h_neib + z_neib;
        Vector2 u_neib = u[id_neib];
        Vector2 grad_h_neib = h_gradient[id_neib];
        Vector2 grad_eta_neib = eta_gradient[id_neib];
        Tensor2 grad_u_neib = u_gradient[id_neib];
        Vector2 direction_neib = -0.5 * normal * cell_size;
        Scalar _h_neib = h_neib + dot(grad_h_neib, direction_neib);
        Scalar _eta_neib = eta_neib + dot(grad_eta_neib, direction_neib);
        Scalar _z_neib = _eta_neib - _h_neib;
        Vector2 _u_neib = u_neib + dot(grad_u_neib, direction_neib);
        Scalar grav = (g_this + g_neib) / 2.0;
        Scalar z_face = fmax(_z_this, _z_neib);
        Scalar h_L = fmax(_h_this + _z_this - z_face, 0.0);
        Scalar h_R = fmax(_h_neib + _z_neib - z_face, 0.0);
        Vector2 u_L(dot(_u_this, normal), dot(_u_this, shear));
        Vector2 u_R(dot(_u_neib, normal), dot(_u_neib, shear));
        auto flux = cuHLLCRiemannSolverSWEs(
            grav, ScalarRiemannState(h_L, h_R), VectorRiemannState(h_L * u_L, h_R * u_R));
        Vector2 _hU_flux = flux.q.x * normal + flux.q.y * shear;
        Vector2 _z_flux = -0.5 * grav * h_L * h_L * normal +
                          0.5 * g_this * (_eta_this - z_this) * (_eta_this - z_this) * normal;
        _h_advection += flux.h * area / volume_this;
        _hU_advection += (_hU_flux + _z_flux) * area / volume_this;
      } else {
        Flag id_boundary = neib.get_global_id();
        Scalar g_bound = _gravity_bound[id_boundary];
        Scalar h_bound = _h_bound[id_boundary];
        Scalar z_bound = _z_bound[id_boundary];
        Scalar grav = (g_this + g_bound) / 2.0;
        Scalar z_face = fmax(_z_this, z_bound);
        Scalar h_L = fmax(_h_this + _z_this - z_face, 0.0);
        Scalar h_R = fmax(h_bound + z_bound - z_face, 0.0);
        Vector2 u_bound = _u_bound[id_boundary];
        Vector2 u_L(dot(_u_this, normal), dot(_u_this, shear));
        Vector2 u_R(dot(u_bound, normal), dot(u_bound, shear));
        auto flux = cuHLLCRiemannSolverSWEs(
            grav, ScalarRiemannState(h_L, h_R), VectorRiemannState(h_L * u_L, h_R * u_R));
        Vector2 _hU_flux = flux.q.x * normal + flux.q.y * shear;
        Vector2 _z_flux = -0.5 * grav * h_L * h_L * normal +
                          0.5 * g_this * (_eta_this - z_this) * (_eta_this - z_this) * normal;
        _h_advection += flux.h * area / volume_this;
        _hU_advection += (_hU_flux + _z_flux) * area / volume_this;
      }
    }
    h_advection[index] = _h_advection;
    hU_advection[index] = _hU_advection;
    index += blockDim.x * gridDim.x;
  }
}

}  // namespace fv
}  // namespace GC
