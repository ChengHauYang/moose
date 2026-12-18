//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "AuxKernel.h"

/**
 * Copy a RealEigenVector material property into an array auxiliary variable, one component per
 * entry.
 */
class MaterialRealEigenVectorAux : public ArrayAuxKernel
{
public:
  static InputParameters validParams();

  MaterialRealEigenVectorAux(const InputParameters & parameters);

protected:
  virtual RealEigenVector computeValue() override;

  /// The material property
  const MaterialProperty<RealEigenVector> & _prop;
};
