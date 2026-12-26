//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "HEVPFlowRatePowerLawJ2.h"

registerMooseObject("SolidMechanicsApp", HEVPFlowRatePowerLawJ2);
registerMooseObject("SolidMechanicsApp", ADHEVPFlowRatePowerLawJ2);

template <bool is_ad>
InputParameters
HEVPFlowRatePowerLawJ2Templ<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<Real>(
      "reference_flow_rate", 0.001, "Reference flow rate for rate dependent flow");
  params.addParam<Real>("flow_rate_exponent", 10.0, "Power law exponent in flow rate equation");
  params.addParam<Real>("flow_rate_tol", 1e3, "Tolerance for flow rate");
  params.addClassDescription(
      "User object to evaluate power law flow rate and flow direction based on J2");

  return params;
}

template <bool is_ad>
HEVPFlowRatePowerLawJ2Templ<is_ad>::HEVPFlowRatePowerLawJ2Templ(const InputParameters & parameters)
  : Base(parameters),
    _ref_flow_rate(this->template getParam<Real>("reference_flow_rate")),
    _flow_rate_exponent(this->template getParam<Real>("flow_rate_exponent")),
    _flow_rate_tol(this->template getParam<Real>("flow_rate_tol"))
{
}

template <bool is_ad>
bool
HEVPFlowRatePowerLawJ2Templ<is_ad>::computeValue(unsigned int qp, GenericReal<is_ad> & val) const
{
  using std::pow;
  GenericRankTwoTensor<is_ad> pk2_dev = computePK2Deviatoric(_pk2[qp], _ce[qp]);
  GenericReal<is_ad> eqv_stress = computeEqvStress(pk2_dev, _ce[qp]);
  val = pow(eqv_stress / _strength[qp], _flow_rate_exponent) * _ref_flow_rate;

  if (val > _flow_rate_tol)
  {
#ifdef DEBUG
    mooseWarning(
        "Flow rate greater than ", _flow_rate_tol, " ", val, " ", eqv_stress, " ", _strength[qp]);
#endif
    return false;
  }
  return true;
}

template <bool is_ad>
bool
HEVPFlowRatePowerLawJ2Templ<is_ad>::computeDirection(unsigned int qp,
                                                     GenericRankTwoTensor<is_ad> & val) const
{
  GenericRankTwoTensor<is_ad> pk2_dev = computePK2Deviatoric(_pk2[qp], _ce[qp]);
  GenericReal<is_ad> eqv_stress = computeEqvStress(pk2_dev, _ce[qp]);

  val.zero();
  if (eqv_stress > 0.0)
    val = 1.5 / eqv_stress * _ce[qp] * pk2_dev * _ce[qp];

  return true;
}

template <bool is_ad>
bool
HEVPFlowRatePowerLawJ2Templ<is_ad>::computeDerivative(unsigned int qp,
                                                      const std::string & coupled_var_name,
                                                      GenericReal<is_ad> & val) const
{
  using std::pow;
  val = 0.0;

  if (_strength_prop_name == coupled_var_name)
  {
    GenericRankTwoTensor<is_ad> pk2_dev = computePK2Deviatoric(_pk2[qp], _ce[qp]);
    GenericReal<is_ad> eqv_stress = computeEqvStress(pk2_dev, _ce[qp]);
    val = -_ref_flow_rate * _flow_rate_exponent *
          pow(eqv_stress / _strength[qp], _flow_rate_exponent) / _strength[qp];
  }

  return true;
}

template <bool is_ad>
bool
HEVPFlowRatePowerLawJ2Templ<is_ad>::computeTensorDerivative(unsigned int qp,
                                                            const std::string & coupled_var_name,
                                                            GenericRankTwoTensor<is_ad> & val) const
{
  using std::pow;
  val.zero();

  if (_pk2_prop_name == coupled_var_name)
  {
    GenericRankTwoTensor<is_ad> pk2_dev = computePK2Deviatoric(_pk2[qp], _ce[qp]);
    GenericReal<is_ad> eqv_stress = computeEqvStress(pk2_dev, _ce[qp]);
    GenericReal<is_ad> dflowrate_dseqv =
        _ref_flow_rate * _flow_rate_exponent *
        pow(eqv_stress / _strength[qp], _flow_rate_exponent - 1.0) / _strength[qp];

    GenericRankTwoTensor<is_ad> tau = pk2_dev * _ce[qp];
    GenericRankTwoTensor<is_ad> dseqv_dpk2dev;

    dseqv_dpk2dev.zero();
    if (eqv_stress > 0.0)
      dseqv_dpk2dev = 1.5 / eqv_stress * tau * _ce[qp];

    GenericRankTwoTensor<is_ad> ce_inv = _ce[qp].inverse();

    GenericRankFourTensor<is_ad> dpk2dev_dpk2;
    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
        for (const auto k : make_range(Moose::dim))
          for (const auto l : make_range(Moose::dim))
          {
            dpk2dev_dpk2(i, j, k, l) = 0.0;
            if (i == k && j == l)
              dpk2dev_dpk2(i, j, k, l) = 1.0;
            dpk2dev_dpk2(i, j, k, l) -= ce_inv(i, j) * _ce[qp](k, l) / 3.0;
          }
    val = dflowrate_dseqv * dpk2dev_dpk2.transposeMajor() * dseqv_dpk2dev;
  }
  return true;
}

template <bool is_ad>
GenericRankTwoTensor<is_ad>
HEVPFlowRatePowerLawJ2Templ<is_ad>::computePK2Deviatoric(
    const GenericRankTwoTensor<is_ad> & pk2, const GenericRankTwoTensor<is_ad> & ce) const
{
  return pk2 - (pk2.doubleContraction(ce) * ce.inverse()) / 3.0;
}

template <bool is_ad>
GenericReal<is_ad>
HEVPFlowRatePowerLawJ2Templ<is_ad>::computeEqvStress(const GenericRankTwoTensor<is_ad> & pk2_dev,
                                                     const GenericRankTwoTensor<is_ad> & ce) const
{
  using std::sqrt;
  GenericRankTwoTensor<is_ad> sdev = pk2_dev * ce;
  GenericReal<is_ad> val = sdev.doubleContraction(sdev.transpose());
  return val > 0 ? sqrt(1.5 * val) : GenericReal<is_ad>(0);
}

template class HEVPFlowRatePowerLawJ2Templ<false>;
template class HEVPFlowRatePowerLawJ2Templ<true>;
