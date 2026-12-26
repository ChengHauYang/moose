//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CrystalPlasticityStateVarRateComponentGSS.h"
#include <cmath>

registerMooseObject("SolidMechanicsApp", CrystalPlasticityStateVarRateComponentGSS);
registerMooseObject("SolidMechanicsApp", ADCrystalPlasticityStateVarRateComponentGSS);

template <bool is_ad>
InputParameters
CrystalPlasticityStateVarRateComponentGSSTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<std::string>(
      "uo_slip_rate_name",
      "Name of slip rate property: Same as slip rate user object specified in input file.");
  params.addParam<std::string>("uo_state_var_name",
                               "Name of state variable property: Same as "
                               "state variable user object specified in input "
                               "file.");
  params.addParam<FileName>(
      "slip_sys_hard_prop_file_name",
      "",
      "Name of the file containing the values of hardness evolution parameters");
  params.addParam<std::vector<Real>>("hprops", "Hardening properties");
  params.addClassDescription("Phenomenological constitutive model state variable evolution rate "
                             "component base class.  Override the virtual functions in your class");
  return params;
}

template <bool is_ad>
CrystalPlasticityStateVarRateComponentGSSTempl<
    is_ad>::CrystalPlasticityStateVarRateComponentGSSTempl(const InputParameters & parameters)
  : Base(parameters),
    _mat_prop_slip_rate(this->template getGenericMaterialProperty<std::vector<Real>, is_ad>(
        parameters.get<std::string>("uo_slip_rate_name"))),
    _mat_prop_state_var(this->template getGenericMaterialProperty<std::vector<Real>, is_ad>(
        parameters.get<std::string>("uo_state_var_name"))),
    _slip_sys_hard_prop_file_name(
        this->template getParam<FileName>("slip_sys_hard_prop_file_name")),
    _hprops(this->template getParam<std::vector<Real>>("hprops"))
{
}

template <bool is_ad>
bool
CrystalPlasticityStateVarRateComponentGSSTempl<is_ad>::calcStateVariableEvolutionRateComponent(
    unsigned int qp, std::vector<GenericReal<is_ad>> & val) const
{
  using std::abs, std::pow;
  val.assign(_variable_size, 0.0);

  Real r = _hprops[0];
  Real h0 = _hprops[1];
  Real tau_sat = _hprops[2];

  DenseVector<GenericReal<is_ad>> hb(_variable_size);
  Real qab;
  Real a = _hprops[3]; // Kalidindi

  for (unsigned int i = 0; i < _variable_size; ++i)
    hb(i) = h0 * pow(abs(1.0 - _mat_prop_state_var[qp][i] / tau_sat), a) *
            std::copysign(1.0, MetaPhysicL::raw_value(1.0 - _mat_prop_state_var[qp][i] / tau_sat));

  for (unsigned int i = 0; i < _variable_size; ++i)
  {
    for (unsigned int j = 0; j < _variable_size; ++j)
    {
      unsigned int iplane, jplane;
      iplane = i / 3;
      jplane = j / 3;

      if (iplane == jplane) // Kalidindi
        qab = 1.0;
      else
        qab = r;

      val[i] += abs(_mat_prop_slip_rate[qp][j]) * qab * hb(j);
    }
  }

  return true;
}

template class CrystalPlasticityStateVarRateComponentGSSTempl<false>;
template class CrystalPlasticityStateVarRateComponentGSSTempl<true>;
