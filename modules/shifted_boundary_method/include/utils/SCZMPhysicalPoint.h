//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#ifdef MOOSE_KOKKOS_SCOPE
#include "KokkosHeader.h"
#define SCZM_PHYSICAL_FN KOKKOS_INLINE_FUNCTION
#else
#define SCZM_PHYSICAL_FN inline
#endif

#include "MooseTypes.h"
#include <cmath>

namespace SCZM
{
#ifdef MOOSE_KOKKOS_SCOPE
namespace physical_math = ::Kokkos;
#else
namespace physical_math = std;
#endif
/// Values and physical gradients after applying the grainwise extension matrix.
struct PhysicalBasis
{
  Real value, g[3], mean[3];
};

SCZM_PHYSICAL_FN Real
dot3(const Real * a, const Real * b)
{
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/// P and dP/dPhi at fixed accepted history, where Phi is the constitutive input.
struct PhysicalConstitutiveResponse
{
  const Real * p = nullptr;
  const Real * a = nullptr;
};

struct PhysicalPointState
{
  Real f[3][3], m[3][3], invt[3][3], minvt[3][3], gap[3], n[3];
  Real mu, lambda, normal_stiffness, tangent_stiffness;
  bool finite, cohesive;
  PhysicalConstitutiveResponse cp;
  Real alpha, pf, af[3][3], fa[3][3], faf;
  Real jm, jf, alpha2mu, f2, pressure, area, area_gradient[3][3];
  // Rotated reference normal and its derivative with respect to the raw midplane F.
  Real axis[3], daxis[3][3][3];

  SCZM_PHYSICAL_FN void gather(const Real * u,
                               const unsigned * masters,
                               const PhysicalBasis * basis,
                               unsigned width,
                               unsigned components)
  {
    for (unsigned m = 0; m < width; ++m)
      for (unsigned i = 0; i < components; ++i)
      {
        const Real value = u[components * masters[m] + i];
        gap[i] += value * basis[m].value;
        for (unsigned d = 0; d < 3; ++d)
        {
          f[i][d] += value * basis[m].g[d];
          this->m[i][d] += value * basis[m].mean[d];
        }
      }
  }

  SCZM_PHYSICAL_FN Real inverseTranspose(const Real a[3][3], Real it[3][3]) const
  {
    for (unsigned i = 0; i < 3; ++i)
      for (unsigned j = 0; j < 3; ++j)
        it[i][j] = a[(i + 1) % 3][(j + 1) % 3] * a[(i + 2) % 3][(j + 2) % 3] -
                   a[(i + 1) % 3][(j + 2) % 3] * a[(i + 2) % 3][(j + 1) % 3];
    const Real det = dot3(a[0], it[0]);
    if (det > 0)
      for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
          it[i][j] /= det;
    return det;
  }

  /// Input tensors are displacement gradients. Physical finite strain uses F=I+H.
  SCZM_PHYSICAL_FN bool initialize()
  {
    area = 1;
    for (unsigned d = 0; d < 3; ++d)
      axis[d] = n[d];
    if (!finite)
      return true;
    for (unsigned d = 0; d < 3; ++d)
    {
      f[d][d] += 1;
      m[d][d] += 1;
    }
    jf = inverseTranspose(f, invt);
    if (!(jf > 0))
      return false;
    if (cohesive)
    {
      Real v[3];
      for (unsigned i = 0; i < 3; ++i)
        v[i] = dot3(invt[i], n);
      const Real norm = physical_math::sqrt(dot3(v, v));
      area = jf * norm;
      for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
        {
          Real proj = 0;
          for (unsigned k = 0; k < 3; ++k)
            proj += v[k] * invt[k][j];
          area_gradient[i][j] = area * invt[i][j] - jf * v[i] * proj / norm;
        }
      return true;
    }
    jm = inverseTranspose(m, minvt);
    if (!(jm > 0))
      return false;
    alpha = physical_math::cbrt(jm / jf);
    alpha2mu = mu * alpha * alpha;
    f2 = dot3(f[0], f[0]) + dot3(f[1], f[1]) + dot3(f[2], f[2]);
    pressure = lambda * physical_math::log(jm) - mu;
    return true;
  }
  /// Contractions with the raw F are shared by all basis variations of Phi=alpha F.
  SCZM_PHYSICAL_FN void setResponse(PhysicalConstitutiveResponse response, std::size_t point)
  {
    cp.p = response.p + 9 * point;
    cp.a = response.a ? response.a + 81 * point : nullptr;
    for (unsigned i = 0; i < 3; ++i)
      for (unsigned d = 0; d < 3; ++d)
      {
        pf += cp.p[3 * i + d] * f[i][d];
        if (cp.a)
          for (unsigned j = 0; j < 3; ++j)
            for (unsigned e = 0; e < 3; ++e)
            {
              const auto a = cp.a[((3 * i + d) * 3 + j) * 3 + e];
              af[i][d] += a * f[j][e];
              fa[j][e] += f[i][d] * a;
              faf += f[i][d] * a * f[j][e];
            }
      }
  }

  SCZM_PHYSICAL_FN Real traction(unsigned i) const
  {
    return tangent_stiffness * gap[i] +
           (normal_stiffness - tangent_stiffness) * dot3(axis, gap) * axis[i];
  }
  SCZM_PHYSICAL_FN Real residual(unsigned i, const PhysicalBasis & w) const
  {
    if (cohesive)
      return w.value * area * traction(i);
    if (!finite)
    {
      Real trans = 0;
      for (unsigned d = 0; d < 3; ++d)
        trans += f[d][i] * w.g[d];
      return mu * (dot3(f[i], w.g) + trans) - 2 * mu / 3 * (f[0][0] + f[1][1] + f[2][2]) * w.g[i] +
             (lambda + 2 * mu / 3) * (m[0][0] + m[1][1] + m[2][2]) * w.mean[i];
    }
    const auto mw = dot3(minvt[i], w.mean);
    if (cp.p)
      return alpha * (dot3(cp.p + 3 * i, w.g) + pf * (mw - dot3(invt[i], w.g)) / 3);
    return alpha2mu * (dot3(f[i], w.g) + f2 * (mw - dot3(invt[i], w.g)) / 3) + pressure * mw;
  }

  SCZM_PHYSICAL_FN Real tangent(unsigned i,
                                const PhysicalBasis & w,
                                unsigned j,
                                const PhysicalBasis & v) const
  {
    if (cohesive)
    {
      Real da[3];
      for (unsigned k = 0; k < 3; ++k)
        da[k] = dot3(daxis[k][j], v.g);
      const Real dk = normal_stiffness - tangent_stiffness;
      const Real dt =
          tangent_stiffness * (i == j) * v.value +
          dk * ((dot3(da, gap) + axis[j] * v.value) * axis[i] + dot3(axis, gap) * da[i]);
      return w.value * (area * dt + traction(i) * dot3(area_gradient[j], v.g));
    }
    const Real mixed = (i == j) * dot3(w.g, v.g);
    if (!finite)
      return mu * (mixed + w.g[j] * v.g[i]) - 2 * mu / 3 * w.g[i] * v.g[j] +
             (lambda + 2 * mu / 3) * w.mean[i] * v.mean[j];
    const Real mw = dot3(minvt[i], w.mean), mv = dot3(minvt[j], v.mean);
    const Real lw = (mw - dot3(invt[i], w.g)) / 3, lv = (mv - dot3(invt[j], v.g)) / 3;
    const Real d2m = -dot3(minvt[j], w.mean) * dot3(minvt[i], v.mean);
    const Real d2f = -dot3(invt[j], w.g) * dot3(invt[i], v.g);
    if (cp.p)
    {
      Real local = 0;
      for (unsigned d = 0; d < 3; ++d)
        local += w.g[d] * dot3(cp.a + ((3 * i + d) * 3 + j) * 3, v.g);
      return alpha * alpha *
                 (local + lw * dot3(fa[j], v.g) + lv * dot3(af[i], w.g) + lw * lv * faf) +
             alpha * (lv * dot3(cp.p + 3 * i, w.g) + lw * dot3(cp.p + 3 * j, v.g) +
                      (lw * lv + (d2m - d2f) / 3) * pf);
    }
    return alpha2mu * (mixed + 2 * lv * dot3(f[i], w.g) + 2 * lw * dot3(f[j], v.g) +
                       f2 * (2 * lv * lw + (d2m - d2f) / 3)) +
           lambda * mw * mv + pressure * d2m;
  }
};
}
#undef SCZM_PHYSICAL_FN
