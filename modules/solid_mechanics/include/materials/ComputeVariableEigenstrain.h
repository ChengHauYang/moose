//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ComputeEigenstrain.h"
#include "DerivativeMaterialInterface.h"

/**
 * ComputeVariableEigenstrain computes an Eigenstrain that is a function of
 * variables defined by a base tensor and a scalar function defined in a Derivative Material.
 */
template <bool is_ad>
class ComputeVariableEigenstrainTempl
  : public DerivativeMaterialInterface<ComputeEigenstrainTempl<is_ad>>
{
  using Base = DerivativeMaterialInterface<ComputeEigenstrainTempl<is_ad>>;

public:
  static InputParameters validParams();

  ComputeVariableEigenstrainTempl(const InputParameters & parameters);

protected:
  virtual void computeQpEigenstrain();

  /// number of variables the prefactor depends on
  const unsigned int _num_args;

  /// first derivatives of the prefactor w.r.t. to the args
  std::vector<const GenericMaterialProperty<Real, is_ad> *> _dprefactor;
  /// second derivatives of the prefactor w.r.t. to the args
  std::vector<std::vector<const GenericMaterialProperty<Real, is_ad> *>> _d2prefactor;

  /// first derivatives of the elastic strain w.r.t. to the args
  std::vector<GenericMaterialProperty<RankTwoTensor, is_ad> *> _delastic_strain;
  /// second derivatives of the elastic strain w.r.t. to the args
  std::vector<std::vector<GenericMaterialProperty<RankTwoTensor, is_ad> *>> _d2elastic_strain;

  /// Named temperature or field derivatives consumed by fracture integrals.
  std::vector<ADMaterialProperty<RankTwoTensor> *> _deigenstrain;

  using Base::_base_name;
  using Base::_eigen_base_tensor;
  using Base::_qp;
};

using ComputeVariableEigenstrain = ComputeVariableEigenstrainTempl<false>;
using ADComputeVariableEigenstrain = ComputeVariableEigenstrainTempl<true>;
