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
 * FluxBasedStrainIncrement computes strain increment based on flux (vacancy)
 * Forest et. al. MSMSE 2015
 */
template <bool is_ad>
class FluxBasedStrainIncrementTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  FluxBasedStrainIncrementTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();

  virtual void computeFluxGradTensor();

  const GenericVariableGradient<is_ad> * const _grad_jx;
  bool _has_yflux;
  bool _has_zflux;
  const GenericVariableGradient<is_ad> * const _grad_jy;
  const GenericVariableGradient<is_ad> * const _grad_jz;

  const GenericVariableValue<is_ad> & _gb;

  GenericMaterialProperty<RankTwoTensor, is_ad> & _strain_increment;

  GenericRankTwoTensor<is_ad> _flux_grad_tensor;
};

using FluxBasedStrainIncrement = FluxBasedStrainIncrementTempl<false>;
using ADFluxBasedStrainIncrement = FluxBasedStrainIncrementTempl<true>;
