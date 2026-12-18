//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ArrayGradientMaterial.h"

registerMooseObject("MooseTestApp", ArrayGradientMaterial);

InputParameters
ArrayGradientMaterial::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("The gradient of an array variable as a RealEigenVector property.");
  params.addRequiredCoupledVar("variable", "The array variable");
  params.addRequiredParam<MaterialPropertyName>("property", "Name of the property");
  return params;
}

ArrayGradientMaterial::ArrayGradientMaterial(const InputParameters & parameters)
  : Material(parameters),
    _grad_u(coupledArrayGradient("variable")),
    _prop(declareProperty<RealEigenVector>("property"))
{
}

void
ArrayGradientMaterial::computeQpProperties()
{
  const auto & grad = _grad_u[_qp];
  _prop[_qp].resize(Moose::dim * grad.rows());
  for (const auto i : make_range(grad.rows()))
    for (const auto d : make_range(Moose::dim))
      _prop[_qp](Moose::dim * i + d) = grad(i, d);
}
