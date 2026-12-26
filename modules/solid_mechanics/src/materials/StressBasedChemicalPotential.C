//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "StressBasedChemicalPotential.h"

registerMooseObject("SolidMechanicsApp", StressBasedChemicalPotential);
registerMooseObject("SolidMechanicsApp", ADStressBasedChemicalPotential);

template <bool is_ad>
InputParameters
StressBasedChemicalPotentialTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Chemical potential from stress");
  params.addRequiredParam<MaterialPropertyName>("property_name",
                                                "Name of stress based chemical potential");
  params.addRequiredParam<MaterialPropertyName>("stress_name", "Name of stress property variable");
  params.addRequiredParam<MaterialPropertyName>("direction_tensor_name",
                                                "Name of direction tensor variable");
  params.addRequiredParam<MaterialPropertyName>("prefactor_name", "Name of prefactor variable");
  params.addCoupledVar("c", "Concentration variable");
  return params;
}

template <bool is_ad>
StressBasedChemicalPotentialTempl<is_ad>::StressBasedChemicalPotentialTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _chemical_potential(this->template declareGenericProperty<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("property_name"))),
    _stress_old(this->template getMaterialPropertyOld<RankTwoTensor>("stress_name")),
    _direction_tensor(
        this->template getGenericMaterialProperty<Direction, is_ad>("direction_tensor_name")),
    _prefactor(this->template getGenericMaterialProperty<Real, is_ad>("prefactor_name")),
    _has_coupled_c(this->isCoupled("c") && !isCoupledConstant("c"))
{
  if (_has_coupled_c)
  {
    _dchemical_potential = &this->template declarePropertyDerivative<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("property_name"), this->coupledName("c", 0));
    _dprefactor_dc = &this->template getMaterialPropertyDerivative<Real, is_ad>(
        "prefactor_name", this->coupledName("c", 0));
  }
}

template <bool is_ad>
void
StressBasedChemicalPotentialTempl<is_ad>::initQpStatefulProperties()
{
  _chemical_potential[_qp] = 0.0;

  if (_has_coupled_c)
    (*_dchemical_potential)[_qp] = 0.0;
}

template <bool is_ad>
void
StressBasedChemicalPotentialTempl<is_ad>::computeQpProperties()
{
  GenericRankTwoTensor<is_ad> direction_tensor_rank_two = _direction_tensor[_qp];
  _chemical_potential[_qp] =
      -direction_tensor_rank_two.doubleContraction(_stress_old[_qp]) * _prefactor[_qp];

  if (_has_coupled_c)
    (*_dchemical_potential)[_qp] =
        -direction_tensor_rank_two.doubleContraction(_stress_old[_qp]) * (*_dprefactor_dc)[_qp];
}

template class StressBasedChemicalPotentialTempl<false>;
template class StressBasedChemicalPotentialTempl<true>;
