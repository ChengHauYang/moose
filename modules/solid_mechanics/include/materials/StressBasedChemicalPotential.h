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
#include "DerivativeMaterialInterface.h"
#include "RankTwoTensor.h"

/**
 * StressBasedChemicalPotential computes chemical potential based on stress and
 * a direction tensor
 * Forest et. al. MSMSE 2015
 */
template <bool is_ad>
class StressBasedChemicalPotentialTempl : public DerivativeMaterialInterface<Material>
{
public:
  static InputParameters validParams();

  StressBasedChemicalPotentialTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties();
  virtual void computeQpProperties();

  GenericMaterialProperty<Real, is_ad> & _chemical_potential;
  GenericMaterialProperty<Real, is_ad> * _dchemical_potential;

  /// The old stress tensor
  const MaterialProperty<RankTwoTensor> & _stress_old;
  using Direction = std::conditional_t<is_ad, RankTwoTensor, RealTensorValue>;
  const GenericMaterialProperty<Direction, is_ad> & _direction_tensor;
  const GenericMaterialProperty<Real, is_ad> & _prefactor;
  const GenericMaterialProperty<Real, is_ad> * _dprefactor_dc;
  bool _has_coupled_c;
};

using StressBasedChemicalPotential = StressBasedChemicalPotentialTempl<false>;
using ADStressBasedChemicalPotential = StressBasedChemicalPotentialTempl<true>;
