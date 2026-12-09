//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosKernel.h"
#include "SCZMPlaneStrainElasticity.h"

#include <limits>

/// Device assembly of the same physical virtual work as SCZMPhysicalElasticity.
class KokkosSCZMPhysicalElasticity : public Moose::Kokkos::Kernel
{
public:
  static InputParameters validParams();
  KokkosSCZMPhysicalElasticity(const InputParameters & params);
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpResidual(unsigned int i,
                                         unsigned int qp,
                                         AssemblyDatum & datum) const
  {
    auto state = point(qp, datum);
    // A nonfinite residual lets the nonlinear solver reject an inverted trial state.
    if (!state.init())
      return std::numeric_limits<Real>::quiet_NaN();
    return state.residual(_component, shape(i, _grad_test(datum, i, qp), datum));
  }
  template <typename Derived>
  KOKKOS_FUNCTION Real
  computeQpJacobian(unsigned int i, unsigned int j, unsigned int qp, AssemblyDatum & datum) const
  {
    return tangent(i, j, _component, qp, datum);
  }
  template <typename Derived>
  KOKKOS_FUNCTION Real computeQpOffDiagJacobian(unsigned int i,
                                                unsigned int j,
                                                unsigned int jvar,
                                                unsigned int qp,
                                                AssemblyDatum & datum) const
  {
    return jvar == _other_var ? tangent(i, j, 1 - _component, qp, datum) : 0;
  }

private:
  KOKKOS_FUNCTION Real tangent(unsigned int i,
                               unsigned int j,
                               unsigned int comp,
                               unsigned int qp,
                               AssemblyDatum & datum) const
  {
    auto state = point(qp, datum);
    if (!state.init())
      return std::numeric_limits<Real>::quiet_NaN();
    return state.jacobian(_component,
                          shape(i, _grad_test(datum, i, qp), datum),
                          comp,
                          shape(j, _grad_phi(datum, j, qp), datum));
  }
  KOKKOS_FUNCTION SCZM::ShapeGradient
  shape(unsigned int i, Moose::Kokkos::Real3 local, AssemblyDatum & datum) const
  {
    SCZM::Gradient g = {{local(0), local(1)}};
    return {g, _project ? SCZM::Gradient{{mean(2 * i, datum), mean(2 * i + 1, datum)}} : g};
  }
  KOKKOS_FUNCTION Real mean(unsigned int k, AssemblyDatum & datum) const
  {
    // Read libMesh's packed extra datum using the native ID width and byte order.
    static_assert(sizeof(Real) % sizeof(dof_id_type) == 0);
    constexpr auto words = sizeof(Real) / sizeof(dof_id_type);
    Real result;
    auto * bytes = reinterpret_cast<unsigned char *>(&result);
    for (unsigned int w = 0; w < words; ++w)
    {
      const auto word = datum.extraElemID(_mean_index + k * words + w);
      const auto * source = reinterpret_cast<const unsigned char *>(&word);
      for (unsigned int b = 0; b < sizeof(word); ++b)
        bytes[w * sizeof(word) + b] = source[b];
    }
    return result;
  }
  KOKKOS_FUNCTION SCZM::PlaneStrainElasticity point(unsigned int qp, AssemblyDatum & datum) const
  {
    SCZM::PlaneStrainElasticity state{};
    state.mu = _mu;
    state.lambda = _lambda;
    state.finite = _finite;
    for (unsigned int i = 0; i < 2; ++i)
    {
      const auto grad = _grad(datum, qp, i);
      state.grad[i] = {{grad(0), grad(1)}};
      if (_project)
        for (unsigned int a = 0; a < 6; ++a)
        {
          const Real value = _values(datum, a, i);
          for (unsigned int j = 0; j < 2; ++j)
            state.mean_grad[i].x[j] += value * mean(2 * a + j, datum);
        }
      else
        state.mean_grad[i] = state.grad[i];
    }
    return state;
  }
  unsigned int _component, _other_var, _mean_index;
  bool _finite, _project;
  Real _mu, _lambda;
  Moose::Kokkos::VariableGradient _grad;
  Moose::Kokkos::VariableValue _values;
};
