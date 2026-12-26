//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "RankTwoTensor.h"
#include "FactorizedRankTwoTensor.h"

namespace LagrangianKinematics
{
/// Incremental rotation from the inverse increment and spin, with the optional Rashid approximation.
template <typename T>
RankTwoTensorTempl<T>
rotationIncrement(const RankTwoTensorTempl<T> & f_inv,
                  const RankTwoTensorTempl<T> & dw,
                  bool approximate)
{
  using std::cos, std::sin, std::sqrt;
  // For `rashid_approximate` port OLD `ComputeFiniteStrain`'s C1/C2/C3 polynomial form
  // exactly (Rashid 1993). Pairing this rotation with the wrapped material's FSR (via
  // `_rotation_increment`) lets the constitutive's `_stress` evolution match OLD's bit-
  // for-bit at the same converged displacement state.
  if (approximate)
  {
    const T a[3] = {
        f_inv(1, 2) - f_inv(2, 1), f_inv(2, 0) - f_inv(0, 2), f_inv(0, 1) - f_inv(1, 0)};
    const T q = (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) / 4.0;
    const T trFhatinv_1 = f_inv.trace() - 1.0;
    const T p = trFhatinv_1 * trFhatinv_1 / 4.0;
    const T C1_squared = p + 3.0 * Utility::pow<2>(p) * (1.0 - (p + q)) / Utility::pow<2>(p + q) -
                         2.0 * Utility::pow<3>(p) * (1.0 - (p + q)) / Utility::pow<3>(p + q);
    if (C1_squared <= 0.0)
      mooseException(
          "Cannot take square root of a number less than or equal to zero in the calculation of "
          "C1 for the Rashid approximation for the rotation tensor.");
    const T C1 = sqrt(C1_squared);
    T C2;
    if (q > 0.01)
      C2 = (1.0 - C1) / (4.0 * q);
    else
      C2 = 0.125 + q * 0.03125 * (Utility::pow<2>(p) - 12.0 * (p - 1.0)) / Utility::pow<2>(p) +
           Utility::pow<2>(q) * (p - 2.0) * (Utility::pow<2>(p) - 10.0 * p + 32.0) /
               Utility::pow<3>(p) +
           Utility::pow<3>(q) *
               (1104.0 - 992.0 * p + 376.0 * Utility::pow<2>(p) - 72.0 * Utility::pow<3>(p) +
                5.0 * Utility::pow<4>(p)) /
               (512.0 * Utility::pow<4>(p));
    const T C3_test =
        (p * q * (3.0 - q) + Utility::pow<3>(p) + Utility::pow<2>(q)) / Utility::pow<3>(p + q);
    if (C3_test <= 0.0)
      mooseException(
          "Cannot take square root of a number less than or equal to zero in the calculation of "
          "C3_test for the Rashid approximation for the rotation tensor.");
    const T C3 = 0.5 * sqrt(C3_test);
    RankTwoTensorTempl<T> R_incr;
    R_incr.addIa(C1);
    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
        R_incr(i, j) += C2 * a[i] * a[j];
    R_incr(0, 1) += C3 * a[2];
    R_incr(0, 2) -= C3 * a[1];
    R_incr(1, 0) -= C3 * a[2];
    R_incr(1, 2) += C3 * a[0];
    R_incr(2, 0) += C3 * a[1];
    R_incr(2, 1) -= C3 * a[0];
    return R_incr.transpose();
  }

  // For `rashid_eigen`, `linear`, `quadratic`: r_hat = exp(dw) via Rodrigues. For RashidEigen,
  // dw is the matrix log of the polar-decomposition R, so exp(dw) recovers that R bit-for-bit
  // -- equivalent to OLD `ComputeFiniteStrain`'s EigenSolution rotation.
  const T theta2 = 0.5 * dw.doubleContraction(dw);

  T f, g;
  constexpr Real small_theta = 1.0e-7;
  if (theta2 < small_theta * small_theta)
  {
    f = 1.0 - theta2 / 6.0;
    g = 0.5 - theta2 / 24.0;
  }
  else
  {
    const T theta = sqrt(theta2);
    f = sin(theta) / theta;
    g = (1.0 - cos(theta)) / theta2;
  }
  return RankTwoTensorTempl<T>::Identity() + f * dw + g * dw * dw;
}

/// Differentiate the polar rotation using the right stretch.
inline ADRankTwoTensor
polarRotation(const ADRankTwoTensor & F)
{
  // The polar derivative stays finite at repeated principal stretches.
  const auto value = MetaPhysicL::raw_value(F);
  const RankTwoTensor U = MathUtils::sqrt(FactorizedRankTwoTensor(value.transpose() * value)).get();
  const auto R = value * U.inverse();
  const auto Y = U.trace() * RankTwoTensor::Identity() - U;
  const auto Z = R * Y;
  const auto O = Z * R.transpose();
  usingTensorIndices(i_, j_, k_, l_);
  const auto dR =
      (O.template times<i_, k_, l_, j_>(Y) - Z.template times<i_, l_, k_, j_>(Z)) / Y.det();
  return R + dR * (F - value);
}
}
