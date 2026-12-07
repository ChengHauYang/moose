//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosInterfaceUserObject.h"
#include "KokkosMaterialPropertyValue.h"
#include "KokkosVectorPostprocessor.h"

/**
 * Test-only sampler of an interface traction property, the PK1 traction by default, at every
 * interface quadrature point: the point on the surrogate face and the traction in global
 * components. Unlike KokkosSCZMStabilizationSampler it does not need the weighted traction data,
 * so it also samples the shifted cohesive zone without stabilization. The values are those of the
 * last material evaluation. Rows are ordered by primary element ID, face side, and quadrature
 * point. Serial only.
 */
class KokkosSCZMInterfaceTractionSampler : public Moose::Kokkos::InterfaceUserObject,
                                           public Moose::Kokkos::VectorPostprocessor
{
public:
  static InputParameters validParams();

  KokkosSCZMInterfaceTractionSampler(const InputParameters & parameters);

  // Disambiguation with FunctorBase::operator()
  using InterfaceUserObject::operator();

  void initialize() override;
  void finalize() override;

  template <typename Derived>
  KOKKOS_FUNCTION void executeInterface(Datum & primary,
                                        Datum & neighbor,
                                        const Moose::Kokkos::InterfaceFaceRecord & face) const;

private:
  const unsigned int _dim;
  /// The sampled traction property
  Moose::Kokkos::MaterialProperty<Real, 1> _traction_property;
  /// Quadrature points and tractions in interface-face/QP order (InterfaceFaceRecord::qp_map_offset)
  Moose::Kokkos::Array<Moose::Kokkos::Real3> _qp_points;
  Moose::Kokkos::Array<Moose::Kokkos::Real3> _qp_tractions;

  VectorPostprocessorValue & _x;
  VectorPostprocessorValue & _y;
  VectorPostprocessorValue & _z;
  std::vector<VectorPostprocessorValue *> _traction;
};

template <typename Derived>
KOKKOS_FUNCTION void
KokkosSCZMInterfaceTractionSampler::executeInterface(
    Datum & primary, Datum & /* neighbor */, const Moose::Kokkos::InterfaceFaceRecord & face) const
{
  for (unsigned int qp = 0; qp < face.n_qps; ++qp)
  {
    const auto index = face.qp_map_offset + qp;
    _qp_points[index] = primary.q_point(qp);
    const auto traction = _traction_property(primary, qp);
    for (unsigned int i = 0; i < _dim; ++i)
      _qp_tractions[index](i) = traction(i);
  }
}
