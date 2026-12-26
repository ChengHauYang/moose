//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "GBRelaxationStrainIncrement.h"
#include "libmesh/quadrature.h"

registerMooseObject("SolidMechanicsApp", GBRelaxationStrainIncrement);
registerMooseObject("SolidMechanicsApp", ADGBRelaxationStrainIncrement);

template <bool is_ad>
InputParameters
GBRelaxationStrainIncrementTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription(
      "Compute strain increment based on lattice relaxation at grain boundaries");
  params.addParam<MaterialPropertyName>("prefactor_name", "Name of prefactor property");
  params.addParam<MaterialPropertyName>("gb_normal_name", "Name of GB normal property");
  params.addParam<MaterialPropertyName>("property_name",
                                        "Name of GB relaxation strain increment property");
  return params;
}

template <bool is_ad>
GBRelaxationStrainIncrementTempl<is_ad>::GBRelaxationStrainIncrementTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _prefactor(this->template getGenericMaterialProperty<Real, is_ad>("prefactor_name")),
    _gb_normal_tensor(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("gb_normal_name")),
    _strain_increment(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("property_name")))
{
}

template <bool is_ad>
void
GBRelaxationStrainIncrementTempl<is_ad>::initQpStatefulProperties()
{
  _strain_increment[_qp].zero();
}

template <bool is_ad>
void
GBRelaxationStrainIncrementTempl<is_ad>::computeQpProperties()
{
  _strain_increment[_qp] = _prefactor[_qp] * _dt * _gb_normal_tensor[_qp];
}

template class GBRelaxationStrainIncrementTempl<false>;
template class GBRelaxationStrainIncrementTempl<true>;
