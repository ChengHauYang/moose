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
#include "RankTwoTensor.h"
#include "DerivativeMaterialInterface.h"

/**
 * GBRelaxationStrainIncrement computes strain increment due to lattice relaxation at GB
 * Forest et. al. MSMSE 2015
 */
template <bool is_ad>
class GBRelaxationStrainIncrementTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  GBRelaxationStrainIncrementTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();

  const GenericMaterialProperty<Real, is_ad> & _prefactor;
  const GenericMaterialProperty<RankTwoTensor, is_ad> & _gb_normal_tensor;
  GenericMaterialProperty<RankTwoTensor, is_ad> & _strain_increment;
};

using GBRelaxationStrainIncrement = GBRelaxationStrainIncrementTempl<false>;
using ADGBRelaxationStrainIncrement = GBRelaxationStrainIncrementTempl<true>;
