// This file is part of the MOOSE framework
// https://mooseframework.inl.gov
//
// All rights reserved, see COPYRIGHT for full restrictions
// https://github.com/idaholab/moose/blob/master/COPYRIGHT
//
// Licensed under LGPL 2.1, please see LICENSE for details
// https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosElementVectorPostprocessor.h"
#include "KokkosArray.h"

/**
 * For every local element and every face side/QP, compares the values returned by
 * computePhysicalMap() (which uses the uniform cache when the subdomain is certified)
 * against computePhysicalMapGeneral() (which always uses the shape-function path).
 * Reports the global maximum absolute differences in inverse Jacobian, JxW, outward normal
 * components, and physical QP coordinates. A non-zero result indicates a correctness defect.
 */
class KokkosFaceMapVerifier : public Moose::Kokkos::ElementVectorPostprocessor
{
public:
  static InputParameters validParams();

  KokkosFaceMapVerifier(const InputParameters & parameters);

  virtual void initialSetup() override;
  virtual void initialize() override;
  virtual void finalize() override;

  template <typename Derived>
  KOKKOS_FUNCTION void execute(Datum & datum) const;

private:
  VectorPostprocessorValue & _max_jacobian_err;
  VectorPostprocessorValue & _max_jxw_err;
  VectorPostprocessorValue & _max_normal_err;
  VectorPostprocessorValue & _max_qp_err;

  /// One accumulator per subdomain to avoid write conflicts across subdomains.
  Moose::Kokkos::Array<Real> _jacobian_acc;
  Moose::Kokkos::Array<Real> _jxw_acc;
  Moose::Kokkos::Array<Real> _normal_acc;
  Moose::Kokkos::Array<Real> _qp_acc;
};

template <typename Derived>
KOKKOS_FUNCTION void
KokkosFaceMapVerifier::execute(Datum & datum) const
{
  using Moose::Kokkos::Real3;
  using Moose::Kokkos::Real33;

  const auto & assembly = datum.assembly();
  const auto info = datum.elem();
  const unsigned int n_sides = assembly.kokkosMesh().getNumSides(info.type);

  for (unsigned int side = 0; side < n_sides; ++side)
  {
    const unsigned int nqp = assembly.getNumFaceQps(info, side);
    for (unsigned int qp = 0; qp < nqp; ++qp)
    {
      Real33 cached_jacobian, general_jacobian;
      Real cached_jxw, general_jxw;
      Real3 cached_pt, general_pt;
      Real3 cached_n, general_n;

      assembly.computePhysicalMap(
          info, side, qp, &cached_jacobian, &cached_jxw, &cached_pt, &cached_n);
      assembly.computePhysicalMapGeneral(
          info, side, qp, &general_jacobian, &general_jxw, &general_pt, &general_n);

      const auto sid = info.subdomain;

      Kokkos::atomic_fetch_max(&_jxw_acc[sid],
                               static_cast<Real>(::Kokkos::fabs(cached_jxw - general_jxw)));
      for (unsigned int i = 0; i < 3; ++i)
        for (unsigned int j = 0; j < 3; ++j)
          Kokkos::atomic_fetch_max(
              &_jacobian_acc[sid],
              static_cast<Real>(::Kokkos::fabs(cached_jacobian(i, j) - general_jacobian(i, j))));
      for (unsigned int d = 0; d < 3; ++d)
      {
        Kokkos::atomic_fetch_max(&_normal_acc[sid],
                                 static_cast<Real>(::Kokkos::fabs(cached_n(d) - general_n(d))));
        Kokkos::atomic_fetch_max(&_qp_acc[sid],
                                 static_cast<Real>(::Kokkos::fabs(cached_pt(d) - general_pt(d))));
      }
    }
  }
}
