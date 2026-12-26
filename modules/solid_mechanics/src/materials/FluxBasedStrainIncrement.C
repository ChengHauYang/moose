//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "FluxBasedStrainIncrement.h"
#include "libmesh/quadrature.h"

registerMooseObject("SolidMechanicsApp", FluxBasedStrainIncrement);
registerMooseObject("SolidMechanicsApp", ADFluxBasedStrainIncrement);

template <bool is_ad>
InputParameters
FluxBasedStrainIncrementTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Compute strain increment based on flux");
  params.addRequiredCoupledVar("xflux", "x or 0-direction component of flux");
  params.addCoupledVar("yflux", "y or 1-direction component of flux");
  params.addCoupledVar("zflux", "z or 2-direction component of flux");
  params.addCoupledVar("gb", "Grain boundary order parameter");
  params.addRequiredParam<MaterialPropertyName>("property_name",
                                                "Name of diffusive strain increment property");
  return params;
}

template <bool is_ad>
FluxBasedStrainIncrementTempl<is_ad>::FluxBasedStrainIncrementTempl(
    const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _grad_jx(&this->template coupledGenericGradient<is_ad>("xflux")),
    _has_yflux(this->isCoupled("yflux")),
    _has_zflux(this->isCoupled("zflux")),
    _grad_jy(_has_yflux ? &this->template coupledGenericGradient<is_ad>("yflux") : nullptr),
    _grad_jz(_has_zflux ? &this->template coupledGenericGradient<is_ad>("zflux") : nullptr),
    _gb(this->isCoupled("gb") ? this->template coupledGenericValue<is_ad>("gb")
                              : this->template genericZeroValue<is_ad>()),
    _strain_increment(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        this->template getParam<MaterialPropertyName>("property_name")))
{
}

template <bool is_ad>
void
FluxBasedStrainIncrementTempl<is_ad>::initQpStatefulProperties()
{
  _strain_increment[_qp].zero();
}

template <bool is_ad>
void
FluxBasedStrainIncrementTempl<is_ad>::computeQpProperties()
{
  computeFluxGradTensor();

  _strain_increment[_qp] = -0.5 * (_flux_grad_tensor + _flux_grad_tensor.transpose());
  _strain_increment[_qp] *= (1.0 - _gb[_qp]) * _dt;
}

template <bool is_ad>
void
FluxBasedStrainIncrementTempl<is_ad>::computeFluxGradTensor()
{
  _flux_grad_tensor.zero();

  _flux_grad_tensor.fillRow(0, (*_grad_jx)[_qp]);

  if (_has_yflux)
    _flux_grad_tensor.fillRow(1, (*_grad_jy)[_qp]);

  if (_has_zflux)
    _flux_grad_tensor.fillRow(2, (*_grad_jz)[_qp]);
}

template class FluxBasedStrainIncrementTempl<false>;
template class FluxBasedStrainIncrementTempl<true>;
