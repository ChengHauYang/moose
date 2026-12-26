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
#include "EulerAngles.h"

template <bool is_ad>
class ComputeUpdatedEulerAngleTempl : public Material
{
public:
  static InputParameters validParams();

  ComputeUpdatedEulerAngleTempl(const InputParameters & parameters);

  void initQpStatefulProperties() override;
  void computeQpProperties() override;

private:
  void computeEulerAngleFromRotationMatrix(const RankTwoTensor & rot,
                                           RealVectorValue & euler_angle);

  // updated rotation tensor
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _updated_rotation;
  // updated euler angle that is computed in thie class
  GenericMaterialProperty<RealVectorValue, is_ad> & _updated_euler_angle;

  // flag to convert the Euler angles from degrees into radians
  bool _degree_to_radian;
};

using ComputeUpdatedEulerAngle = ComputeUpdatedEulerAngleTempl<false>;
using ADComputeUpdatedEulerAngle = ComputeUpdatedEulerAngleTempl<true>;
