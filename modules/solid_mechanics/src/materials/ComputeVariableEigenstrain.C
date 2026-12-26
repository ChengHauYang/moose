//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeVariableEigenstrain.h"

registerMooseObject("SolidMechanicsApp", ComputeVariableEigenstrain);
registerMooseObject("SolidMechanicsApp", ADComputeVariableEigenstrain);

template <bool is_ad>
InputParameters
ComputeVariableEigenstrainTempl<is_ad>::validParams()
{
  InputParameters params = ComputeEigenstrainTempl<is_ad>::validParams();
  params.addClassDescription("Computes an Eigenstrain and its derivatives that is a function of "
                             "multiple variables, where the prefactor is defined in a derivative "
                             "material");
  params.addRequiredCoupledVar("args", "variable dependencies for the prefactor");
  return params;
}

template <bool is_ad>
ComputeVariableEigenstrainTempl<is_ad>::ComputeVariableEigenstrainTempl(
    const InputParameters & parameters)
  : Base(parameters),
    _num_args(this->coupledComponents("args")),
    _dprefactor(_num_args),
    _d2prefactor(_num_args),
    _delastic_strain(_num_args),
    _d2elastic_strain(_num_args)
{
  // fetch prerequisite derivatives and build elastic_strain derivatives and cross-derivatives
  for (unsigned int i = 0; i < _num_args; ++i)
  {
    const VariableName & iname = this->coupledName("args", i);
    _dprefactor[i] = &this->template getMaterialPropertyDerivative<Real, is_ad>("prefactor", iname);
    _delastic_strain[i] = &this->template declarePropertyDerivative<RankTwoTensor, is_ad>(
        _base_name + "elastic_strain", iname);

    if constexpr (is_ad)
      _deigenstrain.push_back(&this->template declarePropertyDerivative<RankTwoTensor, true>(
          this->_eigenstrain_name, iname));

    _d2prefactor[i].resize(_num_args);
    _d2elastic_strain[i].resize(_num_args);

    for (unsigned int j = i; j < _num_args; ++j)
    {
      const VariableName & jname = this->coupledName("args", j);
      _d2prefactor[i][j] =
          &this->template getMaterialPropertyDerivative<Real, is_ad>("prefactor", iname, jname);
      _d2elastic_strain[i][j] = &this->template declarePropertyDerivative<RankTwoTensor, is_ad>(
          _base_name + "elastic_strain", iname, jname);
    }
  }
}

template <bool is_ad>
void
ComputeVariableEigenstrainTempl<is_ad>::computeQpEigenstrain()
{
  ComputeEigenstrainTempl<is_ad>::computeQpEigenstrain();

  // Define derivatives of the elastic strain
  for (unsigned int i = 0; i < _num_args; ++i)
  {
    (*_delastic_strain[i])[_qp] = -_eigen_base_tensor * (*_dprefactor[i])[_qp];
    if constexpr (is_ad)
      (*_deigenstrain[i])[_qp] = -(*_delastic_strain[i])[_qp];
    for (unsigned int j = i; j < _num_args; ++j)
      (*_d2elastic_strain[i][j])[_qp] = -_eigen_base_tensor * (*_d2prefactor[i][j])[_qp];
  }
}

template class ComputeVariableEigenstrainTempl<false>;
template class ComputeVariableEigenstrainTempl<true>;
