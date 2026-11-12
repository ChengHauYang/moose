//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MaterialRealEigenVectorAux.h"

registerMooseObject("MooseApp", MaterialRealEigenVectorAux);

InputParameters
MaterialRealEigenVectorAux::validParams()
{
  InputParameters params = ArrayAuxKernel::validParams();
  params.addClassDescription(
      "Copy a RealEigenVector material property into an array auxiliary variable.");
  params.addRequiredParam<MaterialPropertyName>("property", "The material property name.");
  return params;
}

MaterialRealEigenVectorAux::MaterialRealEigenVectorAux(const InputParameters & parameters)
  : ArrayAuxKernel(parameters), _prop(getMaterialProperty<RealEigenVector>("property"))
{
}

RealEigenVector
MaterialRealEigenVectorAux::computeValue()
{
  const auto & value = _prop[_qp];
  if (value.size() != _var.count())
    mooseError("The material property '",
               getParam<MaterialPropertyName>("property"),
               "' has ",
               value.size(),
               " entries, but the variable '",
               _var.name(),
               "' has ",
               _var.count(),
               " components.");
  return value;
}
