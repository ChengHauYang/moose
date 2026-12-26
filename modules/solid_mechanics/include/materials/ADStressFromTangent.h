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

/// Transfer the strain derivative of a constitutive model with a consistent tangent.
class ADStressFromTangent : public Material
{
public:
  static InputParameters validParams();
  ADStressFromTangent(const InputParameters & parameters);

protected:
  void computeQpProperties() override;
  const std::string _base_name;
  const MaterialProperty<RankTwoTensor> & _local_stress;
  const MaterialProperty<RankFourTensor> & _tangent;
  const MaterialProperty<RankTwoTensor> & _local_increment;
  const ADMaterialProperty<RankTwoTensor> & _increment;
  const ADMaterialProperty<RankTwoTensor> & _rotation;
  ADMaterialProperty<RankTwoTensor> & _stress;
};
