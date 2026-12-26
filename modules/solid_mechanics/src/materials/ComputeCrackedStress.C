//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ComputeCrackedStress.h"

registerMooseObject("SolidMechanicsApp", ComputeCrackedStress);
registerMooseObject("SolidMechanicsApp", ADComputeCrackedStress);

template <bool is_ad>
InputParameters
ComputeCrackedStressTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addClassDescription("Computes energy and modifies the stress for phase field fracture");
  params.addRequiredCoupledVar("c", "Order parameter for damage");
  params.addParam<Real>("kdamage", 1e-9, "Stiffness of damaged matrix");
  params.addParam<bool>("finite_strain_model", false, "The model is using finite strain");
  params.addParam<bool>(
      "use_current_history_variable", false, "Use the current value of the history variable.");
  params.addParam<MaterialPropertyName>(
      "F_name", "E_el", "Name of material property storing the elastic energy");
  params.addParam<MaterialPropertyName>(
      "kappa_name",
      "kappa_op",
      "Name of material property being created to store the interfacial parameter kappa");
  params.addParam<MaterialPropertyName>(
      "mobility_name", "L", "Name of material property being created to store the mobility L");
  params.addParam<std::string>("base_name", "The base name used to save the cracked stress");
  params.addRequiredParam<std::string>("uncracked_base_name",
                                       "The base name used to calculate the original stress");
  return params;
}

template <bool is_ad>
ComputeCrackedStressTempl<is_ad>::ComputeCrackedStressTempl(const InputParameters & parameters)
  : DerivativeMaterialInterface<Material>(parameters),
    _base_name(this->isParamValid("base_name")
                   ? this->template getParam<std::string>("base_name") + "_"
                   : ""),
    _uncracked_base_name(this->template getParam<std::string>("uncracked_base_name") + "_"),
    _finite_strain_model(this->template getParam<bool>("finite_strain_model")),
    _use_current_hist(this->template getParam<bool>("use_current_history_variable")),
    _strain(_finite_strain_model
                ? this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(
                      _uncracked_base_name + "elastic_strain")
                : this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(
                      _uncracked_base_name + "mechanical_strain")),
    _uncracked_stress(this->template getGenericMaterialPropertyByName<RankTwoTensor, is_ad>(
        _uncracked_base_name + "stress")),
    _uncracked_Jacobian_mult(is_ad ? nullptr
                                   : &this->template getMaterialPropertyByName<RankFourTensor>(
                                         _uncracked_base_name + "Jacobian_mult")),
    _c(this->template coupledGenericValue<is_ad>("c")),
    _gc_prop(this->template getGenericMaterialProperty<Real, is_ad>("gc_prop")),
    _l(this->template getGenericMaterialProperty<Real, is_ad>("l")),
    _visco(this->template getGenericMaterialProperty<Real, is_ad>("visco")),
    _kdamage(this->template getParam<Real>("kdamage")),
    _stress(this->template declareGenericProperty<RankTwoTensor, is_ad>(_base_name + "stress")),
    _F(this->template declareGenericProperty<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("F_name"))),
    _dFdc(this->template declarePropertyDerivative<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("F_name"), this->coupledName("c", 0))),
    _d2Fdc2(this->template declarePropertyDerivative<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("F_name"),
        this->coupledName("c", 0),
        this->coupledName("c", 0))),
    _d2Fdcdstrain(this->template declareGenericProperty<RankTwoTensor, is_ad>("d2Fdcdstrain")),
    _dstress_dc(this->template declarePropertyDerivative<RankTwoTensor, is_ad>(
        "stress", this->coupledName("c", 0))),
    _hist(this->template declareGenericProperty<Real, is_ad>("hist")),
    _hist_old(this->template getMaterialPropertyOld<Real>("hist")),
    _Jacobian_mult(
        is_ad ? nullptr
              : &this->template declareProperty<RankFourTensor>(_base_name + "Jacobian_mult")),
    _kappa(this->template declareGenericProperty<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("kappa_name"))),
    _L(this->template declareGenericProperty<Real, is_ad>(
        this->template getParam<MaterialPropertyName>("mobility_name")))
{
}

template <bool is_ad>
void
ComputeCrackedStressTempl<is_ad>::initQpStatefulProperties()
{
  _stress[_qp].zero();
  _hist[_qp] = 0.0;
}

template <bool is_ad>
void
ComputeCrackedStressTempl<is_ad>::computeQpProperties()
{
  const auto c = _c[_qp];

  // Zero out values when c > 1
  Real cfactor = 1.0;
  if (c > 1.0)
    cfactor = 0.0;

  // Create the positive and negative projection tensors
  RankFourTensor I4sym(RankFourTensor::initIdentitySymmetricFour);
  std::vector<Real> eigval;
  RankTwoTensor eigvec;
  RankFourTensor Ppos = MetaPhysicL::raw_value(_uncracked_stress[_qp])
                            .positiveProjectionEigenDecomposition(eigval, eigvec);
  RankFourTensor Pneg = I4sym - Ppos;

  // Project the positive and negative stresses
  auto stress0pos = Ppos * _uncracked_stress[_qp];
  auto stress0neg = Pneg * _uncracked_stress[_qp];

  // Compute the positive and negative elastic energies
  auto G0_pos = (stress0pos).doubleContraction(_strain[_qp]) / 2.0;
  auto G0_neg = (stress0neg).doubleContraction(_strain[_qp]) / 2.0;

  // Update the history variable
  if (G0_pos > _hist_old[_qp])
    _hist[_qp] = G0_pos;
  else
    _hist[_qp] = _hist_old[_qp];

  GenericReal<is_ad> hist_variable = _hist_old[_qp];
  if (_use_current_hist)
    hist_variable = _hist[_qp];

  // Compute degredation function and derivatives
  auto h = cfactor * (1.0 - c) * (1.0 - c) * (1.0 - _kdamage) + _kdamage;
  auto dhdc = -2.0 * cfactor * (1.0 - c) * (1.0 - _kdamage);
  Real d2hdc2 = 2.0 * cfactor * (1.0 - _kdamage);

  // Compute stress and its derivatives
  _stress[_qp] = stress0pos * h + stress0neg;
  _dstress_dc[_qp] = stress0pos * dhdc;
  if constexpr (!is_ad)
    (*_Jacobian_mult)[_qp] = (Ppos * h + Pneg) * (*_uncracked_Jacobian_mult)[_qp];

  // Compute energy and its derivatives
  _F[_qp] = hist_variable * h - G0_neg + _gc_prop[_qp] * c * c / (2 * _l[_qp]);
  _dFdc[_qp] = hist_variable * dhdc + _gc_prop[_qp] * c / _l[_qp];
  _d2Fdc2[_qp] = hist_variable * d2hdc2 + _gc_prop[_qp] / _l[_qp];

  // 2nd derivative wrt c and strain = 0.0 if we used the previous step's history varible
  if (_use_current_hist)
    _d2Fdcdstrain[_qp] = stress0pos * dhdc;

  // Assign L and kappa
  _kappa[_qp] = _gc_prop[_qp] * _l[_qp];
  _L[_qp] = 1.0 / (_gc_prop[_qp] * _visco[_qp]);
}

template class ComputeCrackedStressTempl<false>;
template class ComputeCrackedStressTempl<true>;
