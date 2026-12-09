//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Kernel.h"
#include "SCZMPlaneStrainElasticity.h"

/// Bulk equilibrium on physical patches, with optional mean dilatation over the grain-cell.
class SCZMPhysicalElasticity : public Kernel
{
public:
  static InputParameters validParams();
  SCZMPhysicalElasticity(const InputParameters & params);

protected:
  Real computeQpResidual() override;
  Real computeQpJacobian() override;
  Real computeQpOffDiagJacobian(unsigned int jvar) override;

private:
  SCZM::PlaneStrainElasticity point() const;
  SCZM::ShapeGradient shapeGradient(unsigned int i, const RealGradient & local) const;
  Real tangent(unsigned int component) const;

  const unsigned int _component, _mean_index;
  const bool _finite, _project;
  const Real _mu, _lambda;
  std::array<unsigned int, 2> _vars;
  std::array<const VariableGradient *, 2> _grad;
  std::array<const VariableValue *, 2> _values;
};
