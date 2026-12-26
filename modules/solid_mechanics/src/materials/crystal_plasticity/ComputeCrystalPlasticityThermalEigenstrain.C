//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCrystalPlasticityThermalEigenstrain.h"

registerMooseObject("SolidMechanicsApp", ComputeCrystalPlasticityThermalEigenstrain);
registerMooseObject("SolidMechanicsApp", ADComputeCrystalPlasticityThermalEigenstrain);

template <bool is_ad>
InputParameters
ComputeCrystalPlasticityThermalEigenstrainTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("Computes the deformation gradient associated with the linear thermal "
                             "expansion in a crystal plasticity simulation");
  params.addCoupledVar("temperature", "Coupled temperature variable");

  // Let's check the range of the parameter here
  params.addRequiredRangeCheckedParam<std::vector<Real>>(
      "thermal_expansion_coefficients",
      "thermal_expansion_coefficients_size=1 | thermal_expansion_coefficients_size=3 | "
      "thermal_expansion_coefficients_size=6 | thermal_expansion_coefficients_size=9",
      "Vector of values defining the constant second order thermal expansion coefficients, "
      "depending on the degree of anisotropy, this should be of size 1, 3, 6 or 9");

  return params;
}

template <bool is_ad>
ComputeCrystalPlasticityThermalEigenstrainTempl<
    is_ad>::ComputeCrystalPlasticityThermalEigenstrainTempl(const InputParameters & parameters)
  : Base(parameters),
    _temperature(this->template coupledGenericValue<is_ad>("temperature")),
    _temperature_old(this->coupledValueOld("temperature")),
    _ddeformation_gradient_dT(
        this->isCoupledConstant("temperature") || is_ad
            ? nullptr
            : &this->template declarePropertyDerivative<RankTwoTensor>(
                  _deformation_gradient_name, this->coupledName("temperature", 0))),
    _thermal_expansion_coefficients(
        this->template getParam<std::vector<Real>>("thermal_expansion_coefficients")),
    _lattice_thermal_expansion_coefficients(
        this->template declareGenericProperty<RankTwoTensor, is_ad>(
            _eigenstrain_name +
            "_lattice_thermal_expansion_coefficients")) // avoid duplicated material name by
                                                        // including the eigenstrain name this coeff
                                                        // corresponds to
{
}

template <bool is_ad>
void
ComputeCrystalPlasticityThermalEigenstrainTempl<is_ad>::computeQpDeformationGradient()
{
  // rotate the thermal deformation gradient for crystals based on Euler angles
  _lattice_thermal_expansion_coefficients[_qp] =
      _thermal_expansion_coefficients.rotated(_crysrot[_qp]);

  // compute the deformation gradient due to thermal expansion
  GenericReal<is_ad> dtheta = (_temperature[_qp] - _temperature_old[_qp]) * _substep_dt / _dt;
  GenericRankTwoTensor<is_ad> residual_equivalent_thermal_expansion_increment =
      GenericRankTwoTensor<is_ad>::Identity() -
      dtheta * _lattice_thermal_expansion_coefficients[_qp];
  _deformation_gradient[_qp] =
      residual_equivalent_thermal_expansion_increment.inverse() * _deformation_gradient_old[_qp];

  // compute the derivative of deformation gradient w.r.t temperature
  if constexpr (!is_ad)
    if (_ddeformation_gradient_dT)
      (*_ddeformation_gradient_dT)[_qp] =
          _lattice_thermal_expansion_coefficients[_qp] * _deformation_gradient[_qp];
}

template class ComputeCrystalPlasticityThermalEigenstrainTempl<false>;
template class ComputeCrystalPlasticityThermalEigenstrainTempl<true>;
