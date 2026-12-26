//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADComputeStressBase.h"

#include "ComputeStressBase.h"

/**
  ComputePFFractureStressBase is the base class for stress in phase field fracture model
 */
template <bool is_ad>
class ComputePFFractureStressBaseTempl
  : public std::
        conditional_t<is_ad, DerivativeMaterialInterface<ADComputeStressBase>, ComputeStressBase>
{
  using Base = std::
      conditional_t<is_ad, DerivativeMaterialInterface<ADComputeStressBase>, ComputeStressBase>;

public:
  static InputParameters validParams();

  ComputePFFractureStressBaseTempl(const InputParameters & parameters);

protected:
  virtual void initQpStatefulProperties() override;

  /// Name of the elasticity tensor material property
  const std::string _elasticity_tensor_name;
  /// Elasticity tensor material property
  const GenericMaterialProperty<RankFourTensor, is_ad> & _elasticity_tensor;

  /// Coupled order parameter defining the crack
  const GenericVariableValue<is_ad> & _c;

  /// Material property defining crack width, declared elsewhere
  const GenericMaterialProperty<Real, is_ad> & _l;

  /// Material property defining gc parameter, declared elsewhere
  const GenericMaterialProperty<Real, is_ad> & _gc;

  /// Material property defining pressure, declared elsewhere
  const GenericMaterialProperty<Real, is_ad> & _pressure;

  /// Use current value of history variable
  bool _use_current_hist;

  /// Use PETSc's VI (Reduced space active set solvers for variational inequalities based on Newton's method) solver
  bool _use_snes_vi_solver;

  /// History variable that prevents crack healing, declared in this material
  GenericMaterialProperty<Real, is_ad> & _H;

  /// Old value of history variable
  const MaterialProperty<Real> & _H_old;

  /// material property for fracture energy barrier
  const GenericMaterialProperty<Real, is_ad> & _barrier;

  /// Material property for elastic energy
  GenericMaterialProperty<Real, is_ad> & _E;

  /// Derivative of elastic energy w.r.t damage variable
  GenericMaterialProperty<Real, is_ad> & _dEdc;

  /// Second-order derivative of elastic energy w.r.t damage variable
  GenericMaterialProperty<Real, is_ad> & _d2Ed2c;

  /// Derivative of stress w.r.t damage variable
  GenericMaterialProperty<RankTwoTensor, is_ad> & _dstress_dc;

  /// Second-order derivative of elastic energy w.r.t damage variable and strain
  GenericMaterialProperty<RankTwoTensor, is_ad> & _d2Fdcdstrain;

  /// Material property for energetic degradation function
  const GenericMaterialProperty<Real, is_ad> & _D;

  /// Derivative of degradation function w.r.t damage variable
  const GenericMaterialProperty<Real, is_ad> & _dDdc;

  /// Second-order derivative of degradation w.r.t damage variable
  const GenericMaterialProperty<Real, is_ad> & _d2Dd2c;

  /// Material property for damage indicator function
  const GenericMaterialProperty<Real, is_ad> & _I;

  /// Derivative of damage indicator function w.r.t damage variable
  const GenericMaterialProperty<Real, is_ad> & _dIdc;

  /// Second-order derivative of damage indicator function w.r.t damage variable
  const GenericMaterialProperty<Real, is_ad> & _d2Id2c;

  using Base::_base_name;
  using Base::_qp;
};

using ComputePFFractureStressBase = ComputePFFractureStressBaseTempl<false>;
using ADComputePFFractureStressBase = ComputePFFractureStressBaseTempl<true>;
