//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Material.h"

/**
 * The gradient of an array variable as a RealEigenVector property: all three components of the
 * gradient of u_0, then of u_1, and so on.
 */
class ArrayGradientMaterial : public Material
{
public:
  static InputParameters validParams();

  ArrayGradientMaterial(const InputParameters & parameters);

protected:
  virtual void computeQpProperties() override;

  const ArrayVariableGradient & _grad_u;
  MaterialProperty<RealEigenVector> & _prop;
};
