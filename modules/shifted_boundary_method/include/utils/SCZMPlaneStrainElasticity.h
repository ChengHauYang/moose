//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseTypes.h"

#ifdef MOOSE_KOKKOS_SCOPE
#include "KokkosHeader.h"
#define SCZM_POINT_FUNCTION KOKKOS_INLINE_FUNCTION
#else
#define SCZM_POINT_FUNCTION inline
#endif

#include <cmath>

class InputParameters;

namespace SCZM
{
/// Common input for the host and Kokkos physical elasticity kernels.
void addElasticityParams(InputParameters & params);
/// Two components in fixed reference Cartesian coordinates.
struct Gradient
{
  Real x[2];
  SCZM_POINT_FUNCTION Real dot(const Gradient & other) const
  {
    return x[0] * other.x[0] + x[1] * other.x[1];
  }
};

/// Physical and grain-cell mean gradients for one scalar trial or test shape.
struct ShapeGradient
{
  Gradient local, mean;
};

/// Plane-strain specialization of the elastic bulk work, with F33 = M33 = 1.
/// Supply the local gradient as its own mean for the unprojected formulation.
struct PlaneStrainElasticity
{
  Gradient grad[2], mean_grad[2];
  Real mu, lambda;
  bool finite;
  Gradient f[2], inv_t[2], mean_inv_t[2];
  Real alpha2_mu, squared_f, log_pressure;

  /// Initialize the neo-Hookean factors. An inverted trial state is inadmissible.
  SCZM_POINT_FUNCTION bool init()
  {
    if (!finite)
      return true;
    Gradient mean_f[2];
    for (unsigned int i = 0; i < 2; ++i)
    {
      f[i] = grad[i];
      mean_f[i] = mean_grad[i];
      f[i].x[i] += 1;
      mean_f[i].x[i] += 1;
    }
    const auto jf = f[0].x[0] * f[1].x[1] - f[0].x[1] * f[1].x[0];
    const auto jm = mean_f[0].x[0] * mean_f[1].x[1] - mean_f[0].x[1] * mean_f[1].x[0];
    if (!(jf > 0 && jm > 0))
      return false;
    inv_t[0] = {{f[1].x[1] / jf, -f[1].x[0] / jf}};
    inv_t[1] = {{-f[0].x[1] / jf, f[0].x[0] / jf}};
    mean_inv_t[0] = {{mean_f[1].x[1] / jm, -mean_f[1].x[0] / jm}};
    mean_inv_t[1] = {{-mean_f[0].x[1] / jm, mean_f[0].x[0] / jm}};
    const auto alpha = std::cbrt(jm / jf);
    alpha2_mu = mu * alpha * alpha;
    squared_f = 1 + f[0].dot(f[0]) + f[1].dot(f[1]);
    log_pressure = lambda * std::log(jm) - mu;
    return true;
  }

  SCZM_POINT_FUNCTION Real residual(unsigned int i, const ShapeGradient & w) const
  {
    if (!finite)
    {
      const auto div = grad[0].x[0] + grad[1].x[1];
      const auto mean_div = mean_grad[0].x[0] + mean_grad[1].x[1];
      const Gradient transpose = {{grad[0].x[i], grad[1].x[i]}};
      return mu * (grad[i].dot(w.local) + transpose.dot(w.local)) -
             2 * mu / 3 * div * w.local.x[i] + (lambda + 2 * mu / 3) * mean_div * w.mean.x[i];
    }
    const auto dlog_jm = mean_inv_t[i].dot(w.mean);
    const auto dlog_alpha = (dlog_jm - inv_t[i].dot(w.local)) / 3;
    return alpha2_mu * (f[i].dot(w.local) + squared_f * dlog_alpha) + log_pressure * dlog_jm;
  }

  SCZM_POINT_FUNCTION Real jacobian(unsigned int i,
                                    const ShapeGradient & w,
                                    unsigned int j,
                                    const ShapeGradient & v) const
  {
    const auto mixed = i == j ? w.local.dot(v.local) : 0;
    if (!finite)
      return mu * (mixed + w.local.x[j] * v.local.x[i]) - 2 * mu / 3 * w.local.x[i] * v.local.x[j] +
             (lambda + 2 * mu / 3) * w.mean.x[i] * v.mean.x[j];
    const auto mw = mean_inv_t[i].dot(w.mean);
    const auto mv = mean_inv_t[j].dot(v.mean);
    const auto lw = (mw - inv_t[i].dot(w.local)) / 3;
    const auto lv = (mv - inv_t[j].dot(v.local)) / 3;
    // D^2 log det F[v,w] = -tr(F^-1 H_v F^-1 H_w).
    const auto d2m = -mean_inv_t[j].dot(w.mean) * mean_inv_t[i].dot(v.mean);
    const auto d2f = -inv_t[j].dot(w.local) * inv_t[i].dot(v.local);
    return alpha2_mu * (mixed + 2 * lv * f[i].dot(w.local) + 2 * lw * f[j].dot(v.local) +
                        squared_f * (2 * lv * lw + (d2m - d2f) / 3)) +
           lambda * mw * mv + log_pressure * d2m;
  }
};
}
#undef SCZM_POINT_FUNCTION
