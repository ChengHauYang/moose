//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputeElasticityTensorBase.h"

/**
 * ComputeElasticityTensor defines an elasticity tensor material for isi.
 */
template <bool is_ad>
class ComputeCosseratElasticityTensorTempl : public ComputeElasticityTensorBaseTempl<is_ad>
{
  using Base = ComputeElasticityTensorBaseTempl<is_ad>;

public:
  static InputParameters validParams();

  ComputeCosseratElasticityTensorTempl(const InputParameters & parameters);

protected:
  virtual void computeQpElasticityTensor() override;

  /// Conventional elasticity tensor
  RankFourTensor _Eijkl;

  /// Flexural rigidity tensor
  RankFourTensor _Bijkl;

  /// Flexural rigidity tensor at the qps
  GenericMaterialProperty<RankFourTensor, is_ad> & _elastic_flexural_rigidity_tensor;

  using Base::_elasticity_tensor;
  using Base::_elasticity_tensor_name;
  using Base::_qp;
};

using ComputeCosseratElasticityTensor = ComputeCosseratElasticityTensorTempl<false>;
using ADComputeCosseratElasticityTensor = ComputeCosseratElasticityTensorTempl<true>;
