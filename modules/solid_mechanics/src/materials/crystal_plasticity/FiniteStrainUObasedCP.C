//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "FiniteStrainUObasedCP.h"
#include "LagrangianRotation.h"
#include "petscblaslapack.h"
#include "MooseException.h"
#include "CrystalPlasticitySlipRate.h"
#include "CrystalPlasticitySlipResistance.h"
#include "CrystalPlasticityStateVariable.h"
#include "CrystalPlasticityStateVarRateComponent.h"

registerMooseObject("SolidMechanicsApp", FiniteStrainUObasedCP);
registerMooseObject("SolidMechanicsApp", ADFiniteStrainUObasedCP);

template <bool is_ad>
InputParameters
FiniteStrainUObasedCPTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addClassDescription("UserObject based Crystal Plasticity system.");
  params.addParam<Real>("rtol", 1e-6, "Constitutive stress residue relative tolerance");
  params.addParam<Real>("abs_tol", 1e-6, "Constitutive stress residue absolute tolerance");
  params.addParam<Real>(
      "stol", 1e-2, "Constitutive slip system resistance relative residual tolerance");
  params.addParam<Real>(
      "zero_tol", 1e-12, "Tolerance for residual check when variable value is zero");
  params.addParam<unsigned int>("maxiter", 100, "Maximum number of iterations for stress update");
  params.addParam<unsigned int>(
      "maxiter_state_variable", 100, "Maximum number of iterations for state variable update");
  MooseEnum tan_mod_options("exact none", "none"); // Type of read
  params.addParam<MooseEnum>("tan_mod_type",
                             tan_mod_options,
                             "Type of tangent moduli for preconditioner: default elastic");
  params.addParam<unsigned int>(
      "maximum_substep_iteration", 1, "Maximum number of substep iteration");
  params.addParam<bool>("use_line_search", false, "Use line search in constitutive update");
  params.addParam<Real>("min_line_search_step_size", 0.01, "Minimum line search step size");
  params.addParam<Real>("line_search_tol", 0.5, "Line search bisection method tolerance");
  params.addParam<unsigned int>(
      "line_search_maxiter", 20, "Line search bisection method maximum number of iteration");
  MooseEnum line_search_method("CUT_HALF BISECTION", "CUT_HALF");
  params.addParam<MooseEnum>(
      "line_search_method", line_search_method, "The method used in line search");
  params.addRequiredParam<std::vector<UserObjectName>>(
      "uo_slip_rates",
      "List of names of user objects that define the slip rates for this material.");
  params.addRequiredParam<std::vector<UserObjectName>>(
      "uo_slip_resistances",
      "List of names of user objects that define the slip resistances for this material.");
  params.addRequiredParam<std::vector<UserObjectName>>(
      "uo_state_vars",
      "List of names of user objects that define the state variable for this material.");
  params.addRequiredParam<std::vector<UserObjectName>>(
      "uo_state_var_evol_rate_comps",
      "List of names of user objects that define the state "
      "variable evolution rate components for this material.");
  return params;
}

template <bool is_ad>
FiniteStrainUObasedCPTempl<is_ad>::FiniteStrainUObasedCPTempl(const InputParameters & parameters)
  : Base(parameters),
    _num_uo_slip_rates(parameters.get<std::vector<UserObjectName>>("uo_slip_rates").size()),
    _num_uo_slip_resistances(
        parameters.get<std::vector<UserObjectName>>("uo_slip_resistances").size()),
    _num_uo_state_vars(parameters.get<std::vector<UserObjectName>>("uo_state_vars").size()),
    _num_uo_state_var_evol_rate_comps(
        parameters.get<std::vector<UserObjectName>>("uo_state_var_evol_rate_comps").size()),
    _rtol(this->template getParam<Real>("rtol")),
    _abs_tol(this->template getParam<Real>("abs_tol")),
    _stol(this->template getParam<Real>("stol")),
    _zero_tol(this->template getParam<Real>("zero_tol")),
    _maxiter(this->template getParam<unsigned int>("maxiter")),
    _maxiterg(this->template getParam<unsigned int>("maxiter_state_variable")),
    _tan_mod_type(this->template getParam<MooseEnum>("tan_mod_type")),
    _max_substep_iter(this->template getParam<unsigned int>("maximum_substep_iteration")),
    _use_line_search(this->template getParam<bool>("use_line_search")),
    _min_lsrch_step(this->template getParam<Real>("min_line_search_step_size")),
    _lsrch_tol(this->template getParam<Real>("line_search_tol")),
    _lsrch_max_iter(this->template getParam<unsigned int>("line_search_maxiter")),
    _lsrch_method(this->template getParam<MooseEnum>("line_search_method")),
    _fp(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        "fp")), // Plastic deformation gradient
    _fp_old(this->template getMaterialPropertyOld<RankTwoTensor>(
        "fp")), // Plastic deformation gradient of previous increment
    _pk2(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        "pk2")), // 2nd Piola-Kirchoff Stress
    _pk2_old(this->template getMaterialPropertyOld<RankTwoTensor>(
        "pk2")), // 2nd Piola Kirchoff Stress of previous increment
    _lag_e(
        this->template declareGenericProperty<RankTwoTensor, is_ad>("lage")), // Lagrangian strain
    _update_rot(this->template declareGenericProperty<RankTwoTensor, is_ad>(
        "update_rot")), // Rotation tensor considering material rotation and crystal orientation
    _update_rot_old(this->template getMaterialPropertyOld<RankTwoTensor>("update_rot")),
    _elasticity_tensor_name(_base_name + "elasticity_tensor"),
    _elasticity_tensor(this->template getGenericMaterialPropertyByName<RankFourTensor, is_ad>(
        _elasticity_tensor_name)),
    _deformation_gradient(
        this->template getGenericMaterialProperty<RankTwoTensor, is_ad>("deformation_gradient")),
    _deformation_gradient_old(
        this->template getMaterialPropertyOld<RankTwoTensor>("deformation_gradient")),
    _crysrot(this->template getMaterialProperty<RankTwoTensor>("crysrot"))
{
  _err_tol = false;

  _delta_dfgrd.zero();

  // resize the material properties for each userobject
  _mat_prop_slip_rates.resize(_num_uo_slip_rates);
  _mat_prop_slip_resistances.resize(_num_uo_slip_resistances);
  _mat_prop_state_vars.resize(_num_uo_state_vars);
  _mat_prop_state_vars_old.resize(_num_uo_state_vars);
  _mat_prop_state_var_evol_rate_comps.resize(_num_uo_state_var_evol_rate_comps);

  // resize the flow direction
  _flow_direction.resize(_num_uo_slip_rates);

  // resize local state variables
  _state_vars_old.resize(_num_uo_state_vars);
  _state_vars_old_stored.resize(_num_uo_state_vars);
  _state_vars_prev.resize(_num_uo_state_vars);

  // resize user objects
  _uo_slip_rates.resize(_num_uo_slip_rates);
  _uo_slip_resistances.resize(_num_uo_slip_resistances);
  _uo_state_vars.resize(_num_uo_state_vars);
  _uo_state_var_evol_rate_comps.resize(_num_uo_state_var_evol_rate_comps);

  // assign the user objects
  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
  {
    _uo_slip_rates[i] = &this->template getUserObjectByName<CrystalPlasticitySlipRateTempl<is_ad>>(
        parameters.get<std::vector<UserObjectName>>("uo_slip_rates")[i]);
    _mat_prop_slip_rates[i] = &this->template declareGenericProperty<std::vector<Real>, is_ad>(
        parameters.get<std::vector<UserObjectName>>("uo_slip_rates")[i]);
    _flow_direction[i] = &this->template declareProperty<std::vector<RankTwoTensor>>(
        parameters.get<std::vector<UserObjectName>>("uo_slip_rates")[i] + "_flow_direction");
  }

  for (unsigned int i = 0; i < _num_uo_slip_resistances; ++i)
  {
    _uo_slip_resistances[i] =
        &this->template getUserObjectByName<CrystalPlasticitySlipResistanceTempl<is_ad>>(
            parameters.get<std::vector<UserObjectName>>("uo_slip_resistances")[i]);
    _mat_prop_slip_resistances[i] =
        &this->template declareGenericProperty<std::vector<Real>, is_ad>(
            parameters.get<std::vector<UserObjectName>>("uo_slip_resistances")[i]);
  }

  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  {
    _uo_state_vars[i] =
        &this->template getUserObjectByName<CrystalPlasticityStateVariableTempl<is_ad>>(
            parameters.get<std::vector<UserObjectName>>("uo_state_vars")[i]);
    _mat_prop_state_vars[i] = &this->template declareGenericProperty<std::vector<Real>, is_ad>(
        parameters.get<std::vector<UserObjectName>>("uo_state_vars")[i]);
    _mat_prop_state_vars_old[i] = &this->template getMaterialPropertyOld<std::vector<Real>>(
        parameters.get<std::vector<UserObjectName>>("uo_state_vars")[i]);
  }

  for (unsigned int i = 0; i < _num_uo_state_var_evol_rate_comps; ++i)
  {
    _uo_state_var_evol_rate_comps[i] =
        &this->template getUserObjectByName<CrystalPlasticityStateVarRateComponentTempl<is_ad>>(
            parameters.get<std::vector<UserObjectName>>("uo_state_var_evol_rate_comps")[i]);
    _mat_prop_state_var_evol_rate_comps[i] =
        &this->template declareGenericProperty<std::vector<Real>, is_ad>(
            parameters.get<std::vector<UserObjectName>>("uo_state_var_evol_rate_comps")[i]);
  }

  _substep_dt = 0.0;
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::initQpStatefulProperties()
{
  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
  {
    (*_mat_prop_slip_rates[i])[_qp].resize(_uo_slip_rates[i]->variableSize());
    (*_flow_direction[i])[_qp].resize(_uo_slip_rates[i]->variableSize());
  }

  for (unsigned int i = 0; i < _num_uo_slip_resistances; ++i)
    (*_mat_prop_slip_resistances[i])[_qp].resize(_uo_slip_resistances[i]->variableSize());

  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  {
    (*_mat_prop_state_vars[i])[_qp].resize(_uo_state_vars[i]->variableSize());
    _state_vars_old[i].resize(_uo_state_vars[i]->variableSize());
    _state_vars_old_stored[i].resize(_uo_state_vars[i]->variableSize());
    _state_vars_prev[i].resize(_uo_state_vars[i]->variableSize());
  }

  for (unsigned int i = 0; i < _num_uo_state_var_evol_rate_comps; ++i)
    (*_mat_prop_state_var_evol_rate_comps[i])[_qp].resize(
        _uo_state_var_evol_rate_comps[i]->variableSize());

  _stress[_qp].zero();
  _pk2[_qp].zero();
  _lag_e[_qp].zero();

  _fp[_qp].setToIdentity();
  _update_rot[_qp].setToIdentity();

  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  // Initializes slip system related properties
  {
    std::vector<Real> initial(_uo_state_vars[i]->variableSize());
    _uo_state_vars[i]->initSlipSysProps(initial, _q_point[_qp]);
    (*_mat_prop_state_vars[i])[_qp].assign(initial.begin(), initial.end());
  }
}

/**
 * Solves stress residual equation using NR.
 * Updates slip system resistances iteratively.
 */
template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::computeQpStress()
{
  // Userobject based crystal plasticity does not support face/boundary material property
  // calculation.
  if (this->isBoundaryMaterial())
    return;
  // Depth of substepping; Limited to maximum substep iteration
  unsigned int substep_iter = 1;
  // Calculated from substep_iter as 2^substep_iter
  unsigned int num_substep = 1;

  _dfgrd_tmp_old = _deformation_gradient_old[_qp];
  if (_dfgrd_tmp_old.det() == 0)
    _dfgrd_tmp_old.addIa(1.0);

  _delta_dfgrd = _deformation_gradient[_qp] - _dfgrd_tmp_old;

  // Saves the old stateful properties that are modified during sub stepping
  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  {
    const auto & old = (*_mat_prop_state_vars_old[i])[_qp];
    _state_vars_old[i].assign(old.begin(), old.end());
  }

  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
    _uo_slip_rates[i]->calcFlowDirection(_qp, (*_flow_direction[i])[_qp]);

  do
  {
    _err_tol = false;

    preSolveQp();

    _substep_dt = _dt / num_substep;

    for (unsigned int istep = 0; istep < num_substep; ++istep)
    {
      _dfgrd_tmp = (static_cast<Real>(istep) + 1) / num_substep * _delta_dfgrd + _dfgrd_tmp_old;

      solveQp();

      if (_err_tol)
      {
        substep_iter++;
        num_substep *= 2;
        break;
      }
    }

    if (substep_iter > _max_substep_iter && _err_tol)
      throw MooseException("FiniteStrainUObasedCP: Constitutive failure.");
  } while (_err_tol);

  postSolveQp();
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::preSolveQp()
{
  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
    (*_mat_prop_state_vars[i])[_qp] = _state_vars_old_stored[i] = _state_vars_old[i];

  _pk2[_qp] = _pk2_old[_qp];
  _fp_old_inv = _fp_old[_qp].inverse();
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::solveQp()
{
  preSolveStatevar();
  solveStatevar();
  if (_err_tol)
    return;

  postSolveStatevar();
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::postSolveQp()
{
  _stress[_qp] = _fe * _pk2[_qp] * _fe.transpose() / _fe.det();

  // Calculate jacobian for preconditioner
  if constexpr (!is_ad)
    calcTangentModuli();

  GenericRankTwoTensor<is_ad> iden(GenericRankTwoTensor<is_ad>::initIdentity);

  _lag_e[_qp] = _deformation_gradient[_qp].transpose() * _deformation_gradient[_qp] - iden;
  _lag_e[_qp] = _lag_e[_qp] * 0.5;

  GenericRankTwoTensor<is_ad> rot;
  // Calculate material rotation
  if constexpr (is_ad)
    rot = LagrangianKinematics::polarRotation(_deformation_gradient[_qp]);
  else
    _deformation_gradient[_qp].getRUDecompositionRotation(rot);
  _update_rot[_qp] = rot * _crysrot[_qp];
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::preSolveStatevar()
{
  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
    (*_mat_prop_state_vars[i])[_qp] = _state_vars_old_stored[i];

  for (unsigned int i = 0; i < _num_uo_slip_resistances; ++i)
    _uo_slip_resistances[i]->calcSlipResistance(_qp, (*_mat_prop_slip_resistances[i])[_qp]);

  _fp_inv = _fp_old_inv;
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::solveStatevar()
{
  unsigned int iterg;
  bool iter_flag = true;

  iterg = 0;
  // Check for slip system resistance update tolerance
  while (iter_flag && iterg < _maxiterg)
  {
    preSolveStress();
    solveStress();
    if (_err_tol)
      return;

    postSolveStress();

    // Update slip system resistance and state variable
    updateSlipSystemResistanceAndStateVariable();

    if (_err_tol)
      return;

    iter_flag = isStateVariablesConverged();
    iterg++;
  }

  if (iterg == _maxiterg)
  {
#ifdef DEBUG
    mooseWarning("FiniteStrainUObasedCP: Hardness Integration error\n");
#endif
    _err_tol = true;
  }
}

template <bool is_ad>
bool
FiniteStrainUObasedCPTempl<is_ad>::isStateVariablesConverged()
{
  using std::abs;
  GenericReal<is_ad> diff;

  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  {
    unsigned int n = (*_mat_prop_state_vars[i])[_qp].size();
    for (unsigned j = 0; j < n; j++)
    {
      diff = abs((*_mat_prop_state_vars[i])[_qp][j] - _state_vars_prev[i][j]);

      if (abs(_state_vars_old_stored[i][j]) < _zero_tol && diff > _zero_tol)
        return true;
      if (abs(_state_vars_old_stored[i][j]) > _zero_tol &&
          diff > _stol * abs(_state_vars_old_stored[i][j]))
        return true;
    }
  }
  return false;
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::postSolveStatevar()
{
  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
    _state_vars_old_stored[i] = (*_mat_prop_state_vars[i])[_qp];

  _fp_old_inv = _fp_inv;
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::preSolveStress()
{
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::solveStress()
{
  unsigned int iter = 0;
  GenericRankTwoTensor<is_ad> dpk2;
  Real rnorm, rnorm0, rnorm_prev;

  // Calculate stress residual
  calcResidJacob();
  if (_err_tol)
  {
#ifdef DEBUG
    mooseWarning("FiniteStrainUObasedCP: Slip increment exceeds tolerance - Element number ",
                 _current_elem->id(),
                 " Gauss point = ",
                 _qp);
#endif
    return;
  }

  rnorm = MetaPhysicL::raw_value(_resid.L2norm());
  rnorm0 = rnorm;

  // Check for stress residual tolerance
  while (((is_ad && !iter) || (rnorm > _rtol * rnorm0 && rnorm0 > _abs_tol)) && iter < _maxiter)
  {
    // Calculate stress increment
    dpk2 = -_jac.invSymm() * _resid;
    _pk2[_qp] = _pk2[_qp] + dpk2;

    calcResidJacob();

    if (_err_tol)
    {
#ifdef DEBUG
      mooseWarning("FiniteStrainUObasedCP: Slip increment exceeds tolerance - Element number ",
                   _current_elem->id(),
                   " Gauss point = ",
                   _qp);
#endif
      return;
    }

    rnorm_prev = rnorm;
    rnorm = MetaPhysicL::raw_value(_resid.L2norm());

    if (_use_line_search && rnorm > rnorm_prev && !lineSearchUpdate(rnorm_prev, dpk2))
    {
#ifdef DEBUG
      mooseWarning("FiniteStrainUObasedCP: Failed with line search");
#endif
      _err_tol = true;
      return;
    }

    if (_use_line_search)
      rnorm = MetaPhysicL::raw_value(_resid.L2norm());

    iter++;
  }

  if (iter >= _maxiter)
  {
#ifdef DEBUG
    mooseWarning("FiniteStrainUObasedCP: Stress Integration error rmax = ",
                 rnorm,
                 " and the tolerance is ",
                 _rtol * rnorm0,
                 " when the rnorm0 value is ",
                 rnorm0,
                 " for element ",
                 _current_elem->id(),
                 " and qp ",
                 _qp);
#endif
    _err_tol = true;
  }
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::postSolveStress()
{
  _fp[_qp] = _fp_inv.inverse();
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::updateSlipSystemResistanceAndStateVariable()
{
  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
    _state_vars_prev[i] = (*_mat_prop_state_vars[i])[_qp];

  for (unsigned int i = 0; i < _num_uo_state_var_evol_rate_comps; ++i)
    _uo_state_var_evol_rate_comps[i]->calcStateVariableEvolutionRateComponent(
        _qp, (*_mat_prop_state_var_evol_rate_comps[i])[_qp]);

  for (unsigned int i = 0; i < _num_uo_state_vars; ++i)
  {
    if (!_uo_state_vars[i]->updateStateVariable(
            _qp, _substep_dt, (*_mat_prop_state_vars[i])[_qp], _state_vars_old_stored[i]))
      _err_tol = true;
  }

  for (unsigned int i = 0; i < _num_uo_slip_resistances; ++i)
    _uo_slip_resistances[i]->calcSlipResistance(_qp, (*_mat_prop_slip_resistances[i])[_qp]);
}

// Calculates stress residual equation and jacobian
template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::calcResidJacob()
{
  calcResidual();
  if (_err_tol)
    return;
  calcJacobian();
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::getSlipRates()
{
  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
  {
    if (!_uo_slip_rates[i]->calcSlipRate(_qp, _substep_dt, (*_mat_prop_slip_rates[i])[_qp]))
    {
      _err_tol = true;
      return;
    }
  }
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::calcResidual()
{
  GenericRankTwoTensor<is_ad> iden(GenericRankTwoTensor<is_ad>::initIdentity), ce, ee, ce_pk2,
      eqv_slip_incr, pk2_new;

  getSlipRates();
  if (_err_tol)
    return;

  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
    for (unsigned int j = 0; j < _uo_slip_rates[i]->variableSize(); ++j)
      eqv_slip_incr +=
          (*_flow_direction[i])[_qp][j] * (*_mat_prop_slip_rates[i])[_qp][j] * _substep_dt;

  eqv_slip_incr = iden - eqv_slip_incr;
  _fp_inv = _fp_old_inv * eqv_slip_incr;
  _fe = _dfgrd_tmp * _fp_inv;

  ce = _fe.transpose() * _fe;
  ee = ce - iden;
  ee *= 0.5;

  pk2_new = _elasticity_tensor[_qp] * ee;

  _resid = _pk2[_qp] - pk2_new;
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::calcJacobian()
{
  GenericRankFourTensor<is_ad> dfedfpinv, deedfe, dfpinvdpk2;

  for (const auto i : make_range(Moose::dim))
    for (const auto j : make_range(Moose::dim))
      for (const auto k : make_range(Moose::dim))
        dfedfpinv(i, j, k, j) = _dfgrd_tmp(i, k);

  for (const auto i : make_range(Moose::dim))
    for (const auto j : make_range(Moose::dim))
      for (const auto k : make_range(Moose::dim))
      {
        deedfe(i, j, k, i) = deedfe(i, j, k, i) + _fe(k, j) * 0.5;
        deedfe(i, j, k, j) = deedfe(i, j, k, j) + _fe(k, i) * 0.5;
      }

  for (unsigned int i = 0; i < _num_uo_slip_rates; ++i)
  {
    unsigned int nss = _uo_slip_rates[i]->variableSize();
    std::vector<GenericRankTwoTensor<is_ad>> dtaudpk2(nss), dfpinvdslip(nss);
    std::vector<GenericReal<is_ad>> dslipdtau;
    dslipdtau.resize(nss);
    _uo_slip_rates[i]->calcSlipRateDerivative(_qp, _substep_dt, dslipdtau);
    for (unsigned int j = 0; j < nss; j++)
    {
      dtaudpk2[j] = (*_flow_direction[i])[_qp][j];
      dfpinvdslip[j] = -_fp_old_inv * (*_flow_direction[i])[_qp][j];
      dfpinvdpk2 += (dfpinvdslip[j] * dslipdtau[j] * _substep_dt).outerProduct(dtaudpk2[j]);
    }
  }
  _jac = GenericRankFourTensor<is_ad>::IdentityFour() -
         (_elasticity_tensor[_qp] * deedfe * dfedfpinv * dfpinvdpk2);
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::calcTangentModuli()
{
  switch (_tan_mod_type)
  {
    case 0:
      elastoPlasticTangentModuli();
      break;
    default:
      elasticTangentModuli();
  }
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::elastoPlasticTangentModuli()
{
  if constexpr (!is_ad)
  {
    GenericRankFourTensor<is_ad> tan_mod;
    GenericRankTwoTensor<is_ad> pk2fet, fepk2;
    GenericRankFourTensor<is_ad> deedfe, dsigdpk2dfe, dfedf;

    // Fill in the matrix stiffness material property
    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
        for (const auto k : make_range(Moose::dim))
        {
          deedfe(i, j, k, i) = deedfe(i, j, k, i) + _fe(k, j) * 0.5;
          deedfe(i, j, k, j) = deedfe(i, j, k, j) + _fe(k, i) * 0.5;
        }

    usingTensorIndices(i_, j_, k_, l_);
    dsigdpk2dfe = _fe.template times<i_, k_, j_, l_>(_fe) * _elasticity_tensor[_qp] * deedfe;

    pk2fet = _pk2[_qp] * _fe.transpose();
    fepk2 = _fe * _pk2[_qp];

    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
        for (const auto l : make_range(Moose::dim))
        {
          tan_mod(i, j, i, l) += pk2fet(l, j);
          tan_mod(i, j, j, l) += fepk2(i, l);
        }

    tan_mod += dsigdpk2dfe;

    const auto je = _fe.det();
    if (je > 0.0)
      tan_mod /= je;

    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
        for (const auto l : make_range(Moose::dim))
          dfedf(i, j, i, l) = _fp_inv(l, j);

    this->_Jacobian_mult[_qp] = tan_mod * dfedf;
  }
}

template <bool is_ad>
void
FiniteStrainUObasedCPTempl<is_ad>::elasticTangentModuli()
{
  if constexpr (!is_ad)
  {
    // update jacobian_mult
    this->_Jacobian_mult[_qp] = _elasticity_tensor[_qp];
  }
}

template <bool is_ad>
bool
FiniteStrainUObasedCPTempl<is_ad>::lineSearchUpdate(const Real rnorm_prev,
                                                    const GenericRankTwoTensor<is_ad> dpk2)
{
  switch (_lsrch_method)
  {
    case 0: // CUT_HALF
    {
      Real rnorm;
      Real step = 1.0;

      do
      {
        _pk2[_qp] = _pk2[_qp] - step * dpk2;
        step /= 2.0;
        _pk2[_qp] = _pk2[_qp] + step * dpk2;

        calcResidual();
        rnorm = MetaPhysicL::raw_value(_resid.L2norm());
      } while (rnorm > rnorm_prev && step > _min_lsrch_step);

      // has norm improved or is the step still above minumum search step size?
      return (rnorm <= rnorm_prev || step > _min_lsrch_step);
    }

    case 1: // BISECTION
    {
      unsigned int count = 0;
      Real step_a = 0.0;
      Real step_b = 1.0;
      Real step = 1.0;
      Real s_m = 1000.0;
      Real rnorm = 1000.0;

      calcResidual();
      Real s_b = MetaPhysicL::raw_value(_resid.doubleContraction(dpk2));
      Real rnorm1 = MetaPhysicL::raw_value(_resid.L2norm());
      _pk2[_qp] = _pk2[_qp] - dpk2;
      calcResidual();
      Real s_a = MetaPhysicL::raw_value(_resid.doubleContraction(dpk2));
      Real rnorm0 = MetaPhysicL::raw_value(_resid.L2norm());
      _pk2[_qp] = _pk2[_qp] + dpk2;

      if ((rnorm1 / rnorm0) < _lsrch_tol || s_a * s_b > 0)
      {
        calcResidual();
        return true;
      }

      while ((rnorm / rnorm0) > _lsrch_tol && count < _lsrch_max_iter)
      {
        _pk2[_qp] = _pk2[_qp] - step * dpk2;
        step = 0.5 * (step_b + step_a);
        _pk2[_qp] = _pk2[_qp] + step * dpk2;
        calcResidual();
        s_m = MetaPhysicL::raw_value(_resid.doubleContraction(dpk2));
        rnorm = MetaPhysicL::raw_value(_resid.L2norm());

        if (s_m * s_a < 0.0)
        {
          step_b = step;
          s_b = s_m;
        }
        if (s_m * s_b < 0.0)
        {
          step_a = step;
          s_a = s_m;
        }
        count++;
      }

      // below tolerance and max iterations?
      return ((rnorm / rnorm0) < _lsrch_tol && count < _lsrch_max_iter);
    }

    default:
      mooseError("Line search method is not provided.");
  }
}

template class FiniteStrainUObasedCPTempl<false>;
template class FiniteStrainUObasedCPTempl<true>;
