//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LinearElasticTruss.h"

registerMooseObject("SolidMechanicsApp", LinearElasticTruss);
registerMooseObject("SolidMechanicsApp", ADLinearElasticTruss);

template <bool is_ad>
InputParameters
LinearElasticTrussTempl<is_ad>::validParams()
{
  InputParameters params = TrussMaterialTempl<is_ad>::validParams();
  params.addClassDescription("Computes the linear elastic strain for a truss element");
  params.addParam<Real>("thermal_expansion_coeff", 0.0, "Thermal expansion coefficient in 1/K");
  params.addParam<Real>("temperature_ref", 273, "Reference temperature for thermal expansion in K");
  params.addCoupledVar("temperature", 273, "Temperature in Kelvin");
  return params;
}

template <bool is_ad>
LinearElasticTrussTempl<is_ad>::LinearElasticTrussTempl(const InputParameters & parameters)
  : TrussMaterialTempl<is_ad>(parameters),
    _T(this->template coupledGenericValue<is_ad>("temperature")),
    _T0(this->template getParam<Real>("temperature_ref")),
    _thermal_expansion_coeff(this->template getParam<Real>("thermal_expansion_coeff"))
{
}

template <bool is_ad>
void
LinearElasticTrussTempl<is_ad>::computeQpStrain()
{
  this->_total_stretch[this->_qp] = this->_current_length / this->_origin_length - 1.0;
  this->_elastic_stretch[this->_qp] =
      this->_total_stretch[this->_qp] - _thermal_expansion_coeff * (_T[this->_qp] - _T0);
}

template <bool is_ad>
void
LinearElasticTrussTempl<is_ad>::computeQpStress()
{
  this->_axial_stress[this->_qp] = this->_youngs_modulus[this->_qp] * this->_elastic_stretch[this->_qp];
}

template class LinearElasticTrussTempl<false>;
template class LinearElasticTrussTempl<true>;
