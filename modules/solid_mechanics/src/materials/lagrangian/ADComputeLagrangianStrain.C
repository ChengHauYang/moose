//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADComputeLagrangianStrain.h"
#include "LagrangianRotation.h"
#include "FactorizedRankTwoTensor.h"
#include "libmesh/quadrature.h"

registerMooseObject("SolidMechanicsApp", ADComputeLagrangianStrain);
registerMooseObject("SolidMechanicsApp", ADComputeLagrangianStrainAxisymmetricCylindrical);
registerMooseObject("SolidMechanicsApp", ADComputeLagrangianStrainCentrosymmetricSpherical);
registerMooseObject("SolidMechanicsApp", ADComputeLagrangianWPSStrain);

template <class G, bool plane_stress>
InputParameters
ADComputeLagrangianStrainBase<G, plane_stress>::validParams()
{
  auto params = ComputeLagrangianStrainBase<G>::baseParams();
  params.addClassDescription("Compute Lagrangian deformation and strain increments with AD.");
  if constexpr (plane_stress)
    params.addRequiredCoupledVar("out_of_plane_strain", "The out-of-plane strain");
  return params;
}

template <class G, bool plane_stress>
ADComputeLagrangianStrainBase<G, plane_stress>::ADComputeLagrangianStrainBase(
    const InputParameters & parameters)
  : Material(parameters),
    GuaranteeProvider(this),
    _ndisp(coupledComponents("displacements")),
    _disp(coupledGenericValues<true>("displacements")),
    _grad_disp(coupledGenericGradients<true>("displacements")),
    _base_name(isParamValid("base_name") ? getParam<std::string>("base_name") + "_" : ""),
    _large_kinematics(getParam<bool>("large_kinematics")),
    _stabilize_strain(getParam<bool>("stabilize_strain")),
    _F_bar_mode(getParam<MooseEnum>("F_bar_mode").template getEnum<FBarMode>()),
    _publish_rotation_increment(getParam<bool>("publish_rotation_increment")),
    _alpha(getParam<Real>("alpha")),
    _kinematic_approximation(
        getParam<MooseEnum>("kinematic_approximation").template getEnum<KinematicApproximation>()),
    _eigenstrain_names(getParam<std::vector<MaterialPropertyName>>("eigenstrain_names")),
    _eigenstrains(_eigenstrain_names.size()),
    _eigenstrains_old(_eigenstrain_names.size()),
    _total_strain(declareADProperty<RankTwoTensor>(_base_name + "total_strain")),
    _total_strain_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "total_strain")),
    _mechanical_strain(declareADProperty<RankTwoTensor>(_base_name + "mechanical_strain")),
    _mechanical_strain_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "mechanical_strain")),
    _rotated_mechanical_strain(
        declareADProperty<RankTwoTensor>(_base_name + "rotated_mechanical_strain")),
    _rotated_mechanical_strain_old(
        getMaterialPropertyOld<RankTwoTensor>(_base_name + "rotated_mechanical_strain")),
    _strain_increment(declareADProperty<RankTwoTensor>(_base_name + "strain_increment")),
    _deformation_gradient_increment(
        declareADProperty<RankTwoTensor>(_base_name + "spatial_deformation_gradient_increment")),
    _vorticity_increment(declareADProperty<RankTwoTensor>(_base_name + "vorticity_increment")),
    _F_ust(declareADProperty<RankTwoTensor>(_base_name + "unstabilized_deformation_gradient")),
    _F_ust_old(
        getMaterialPropertyOld<RankTwoTensor>(_base_name + "unstabilized_deformation_gradient")),
    _F_actual(declareADProperty<RankTwoTensor>(_base_name + "actual_deformation_gradient")),
    _F_avg(declareADProperty<RankTwoTensor>(_base_name + "average_deformation_gradient")),
    _F(declareADProperty<RankTwoTensor>(_base_name + "deformation_gradient")),
    _F_old(getMaterialPropertyOld<RankTwoTensor>(_base_name + "deformation_gradient")),
    _F_inv(declareADProperty<RankTwoTensor>(_base_name + "inverse_deformation_gradient")),
    _f_inv(
        declareADProperty<RankTwoTensor>(_base_name + "inverse_incremental_deformation_gradient")),
    _F_ust_inv(
        declareADProperty<RankTwoTensor>(_base_name + "inverse_unstabilized_deformation_gradient")),
    _F_ust_det(declareADProperty<Real>(_base_name + "det_unstabilized_deformation_gradient")),
    _rotation(declareADProperty<RankTwoTensor>(_base_name + "rotation")),
    _stretch(declareADProperty<RankTwoTensor>(_base_name + "stretch")),
    _homogenization_gradient_names(
        getParam<std::vector<MaterialPropertyName>>("homogenization_gradient_names")),
    _homogenization_contributions(_homogenization_gradient_names.size()),
    _rotation_increment(declareADProperty<RankTwoTensor>(_base_name + "rotation_increment")),
    _out_of_plane_strain(plane_stress ? &adCoupledValue("out_of_plane_strain") : nullptr)
{
  // Couple old displacements only when the simulation is transient. With a Steady executioner
  // there is no "previous step", and the generalized midpoint rule treats the old state as
  // the undeformed reference (u_n = 0, grad u_n = 0, so F_n = I). The (1 - alpha) contribution
  // is then identically zero and we skip it in computeQpUnstabilizedDeformationGradient.
  if (_fe_problem.isTransient())
  {
    _disp_old = coupledValuesOld("displacements");
    _grad_disp_old = coupledGradientsOld("displacements");
  }

  // Setup eigenstrains
  for (auto i : make_range(_eigenstrain_names.size()))
  {
    _eigenstrains[i] = &getADMaterialProperty<RankTwoTensor>(_eigenstrain_names[i]);
    _eigenstrains_old[i] = &getMaterialPropertyOld<RankTwoTensor>(_eigenstrain_names[i]);
  }

  // In the future maybe there is a reason to have more than one, but for now
  if (_homogenization_gradient_names.size() > 1)
    mooseError("ComputeLagrangianStrainBase cannot accommodate more than one "
               "homogenization gradient");

  // Setup homogenization contributions
  for (unsigned int i = 0; i < _homogenization_gradient_names.size(); i++)
    _homogenization_contributions[i] =
        &getADMaterialProperty<RankTwoTensor>(_homogenization_gradient_names[i]);

  // The strain calculator is the single source of truth for the kinematics regime. Publish a
  // LARGE_KINEMATICS guarantee on the deformation gradient (issued in the constructor so it is in
  // place before any consumer's initialSetup); the Lagrangian stress calculators and
  // stress-divergence kernels derive their own `large_kinematics` from it. Small kinematics leaves
  // the guarantee absent, which the consumers read as `large_kinematics = false`.
  if (_large_kinematics)
    issueGuarantee(_base_name + "deformation_gradient", Guarantee::LARGE_KINEMATICS);
  // Likewise for the F-bar settings, which the stress-divergence kernels must match
  if (_stabilize_strain)
    issueGuarantee(_base_name + "deformation_gradient", Guarantee::F_BAR);
  if (_stabilize_strain && _F_bar_mode == FBarMode::Incremental && !_large_kinematics)
    paramError("F_bar_mode", "Incremental F-bar requires large kinematics.");
  if (_stabilize_strain && _F_bar_mode == FBarMode::Incremental)
    issueGuarantee(_base_name + "deformation_gradient", Guarantee::F_BAR_INCREMENTAL);
}

template <class G, bool plane_stress>
void
ADComputeLagrangianStrainBase<G, plane_stress>::initialSetup()
{
  const auto coord = std::is_same_v<G, GradientOperatorCartesian> ? Moose::COORD_XYZ
                     : std::is_same_v<G, GradientOperatorAxisymmetricCylindrical>
                         ? Moose::COORD_RZ
                         : Moose::COORD_RSPHERICAL;
  if (getBlockCoordSystem() != coord)
    mooseError("Lagrangian strain and block coordinate systems must agree.");
}

template <class G, bool plane_stress>
void
ADComputeLagrangianStrainBase<G, plane_stress>::initQpStatefulProperties()
{
  _total_strain[_qp].zero();
  _mechanical_strain[_qp].zero();
  _rotated_mechanical_strain[_qp].zero();
  _F[_qp].setToIdentity();
  _F_ust[_qp].setToIdentity();
  _rotation[_qp].setToIdentity();
}

template <class G, bool plane_stress>
void
ADComputeLagrangianStrainBase<G, plane_stress>::computeProperties()
{
  using std::pow;
  const bool incremental = _stabilize_strain && _F_bar_mode == FBarMode::Incremental;
  ADRankTwoTensor average;
  Real volume = 0;
  for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
  {
    auto & F = _F_ust[_qp];
    F.setToIdentity();
    for (const auto i : make_range(_ndisp))
      G::addGradOp(F, i, (*_grad_disp[i])[_qp], (*_disp[i])[_qp], _q_point[_qp]);
    _F_actual[_qp] = F;
    if (_alpha != 1)
    {
      RankTwoTensor old = RankTwoTensor::Identity();
      if (_fe_problem.isTransient())
        for (const auto i : make_range(_ndisp))
          G::addGradOp(old, i, (*_grad_disp_old[i])[_qp], (*_disp_old[i])[_qp], _q_point[_qp]);
      F = _alpha * F + (1.0 - _alpha) * old;
    }
    if (_stabilize_strain)
    {
      const Real dv = _JxW[_qp] * _coord[_qp];
      average += dv * (incremental ? F * _F_ust_old[_qp].inverse() : F);
      volume += dv;
    }
  }
  if (_stabilize_strain)
    average /= volume;

  for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
  {
    auto & F = _F[_qp];
    F = _F_ust[_qp];
    if (_stabilize_strain)
    {
      _F_avg[_qp] = average;
      if (_large_kinematics)
      {
        const auto local_det = incremental ? F.det() / _F_ust_old[_qp].det() : F.det();
        F *= pow(average.det() / local_det, 1.0 / 3.0);
      }
      else
        F.addIa((average.trace() - F.trace()) / 3.0);
    }
    // Weak plane stress and the macroscopic gradient both bypass F-bar.
    if constexpr (plane_stress)
    {
      F(2, 2) += (*_out_of_plane_strain)[_qp];
      _F_ust[_qp](2, 2) += (*_out_of_plane_strain)[_qp];
    }
    for (const auto contribution : _homogenization_contributions)
    {
      F += (*contribution)[_qp];
      _F_ust[_qp] += (*contribution)[_qp];
    }
    computeQpProperties();
  }
}

template <class G, bool plane_stress>
void
ADComputeLagrangianStrainBase<G, plane_stress>::computeQpProperties()
{
  const auto & F = _F[_qp];
  const auto I = ADRankTwoTensor::Identity();
  auto & inv = _f_inv[_qp];
  _F_ust_inv[_qp] = _large_kinematics ? _F_ust[_qp].inverse() : I;
  _F_ust_det[_qp] = _large_kinematics ? _F_ust[_qp].det() : ADReal(1);
  _F_inv[_qp] = _large_kinematics ? F.inverse() : I;
  inv = _large_kinematics
            ? (_stabilize_strain && _F_bar_mode == FBarMode::Incremental ? _F_ust_old[_qp]
                                                                         : _F_old[_qp]) *
                  _F_inv[_qp]
            : I;
  auto & dL = _deformation_gradient_increment[_qp];
  auto & dw = _vorticity_increment[_qp];
  if (!_large_kinematics || _kinematic_approximation == KinematicApproximation::Linear ||
      _kinematic_approximation == KinematicApproximation::Quadratic)
  {
    dL = _large_kinematics ? I - inv : F - _F_old[_qp];
    if (_large_kinematics && _kinematic_approximation == KinematicApproximation::Quadratic)
      dL += 0.5 * dL * dL;
    dw = 0.5 * (dL - dL.transpose());
  }
  else
  {
    // Lift the existing spectral or approximate Rashid map with its local derivatives.
    const auto raw = MetaPhysicL::raw_value(inv);
    RankTwoTensor dd_value, dw_value;
    RankFourTensor dL_df, dw_df;
    const auto update = _kinematic_approximation == KinematicApproximation::RashidEigen
                            ? ComputeLagrangianStrainBase<G>::computeRashidEigenIncrement
                            : ComputeLagrangianStrainBase<G>::computeRashidApproximateIncrement;
    update(raw, dd_value, dw_value, dL_df, dw_df, true);
    dL = dd_value + dw_value + dL_df * (inv - raw);
    dw = dw_value + dw_df * (inv - raw);
  }
  _strain_increment[_qp] = dL - dw;
  _total_strain[_qp] = _total_strain_old[_qp] + _strain_increment[_qp];
  for (const auto i : index_range(_eigenstrains))
    _strain_increment[_qp] -= (*_eigenstrains[i])[_qp] - (*_eigenstrains_old[i])[_qp];
  _mechanical_strain[_qp] = _mechanical_strain_old[_qp] + _strain_increment[_qp];
  const auto r = _large_kinematics ? LagrangianKinematics::rotationIncrement(inv, dw, false) : I;
  _rotated_mechanical_strain[_qp] =
      r * (_rotated_mechanical_strain_old[_qp] + _strain_increment[_qp]) * r.transpose();
  _rotation_increment[_qp] =
      _publish_rotation_increment && _large_kinematics
          ? LagrangianKinematics::rotationIncrement(
                inv, dw, _kinematic_approximation == KinematicApproximation::RashidApproximate)
          : I;

  if (isPropertyActive(_rotation.id()) || isPropertyActive(_stretch.id()))
  {
    _rotation[_qp] = I;
    _stretch[_qp] = I;
    if (_large_kinematics)
    {
      // The polar derivative stays finite at repeated principal stretches.
      const auto value = MetaPhysicL::raw_value(F);
      const RankTwoTensor U =
          MathUtils::sqrt(FactorizedRankTwoTensor(value.transpose() * value)).get();
      const auto R = value * U.inverse();
      const auto Y = U.trace() * RankTwoTensor::Identity() - U;
      const auto Z = R * Y;
      const auto O = Z * R.transpose();
      usingTensorIndices(i_, j_, k_, l_);
      const auto dR =
          (O.template times<i_, k_, l_, j_>(Y) - Z.template times<i_, l_, k_, j_>(Z)) / Y.det();
      _rotation[_qp] = R + dR * (F - value);
      _stretch[_qp] = _rotation[_qp].transpose() * F;
    }
  }
}

template class ADComputeLagrangianStrainBase<GradientOperatorCartesian>;
template class ADComputeLagrangianStrainBase<GradientOperatorAxisymmetricCylindrical>;
template class ADComputeLagrangianStrainBase<GradientOperatorCentrosymmetricSpherical>;
template class ADComputeLagrangianStrainBase<GradientOperatorCartesian, true>;
