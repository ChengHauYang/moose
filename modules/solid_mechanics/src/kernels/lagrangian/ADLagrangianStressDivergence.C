//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADLagrangianStressDivergence.h"
#include "Function.h"
#include "libmesh/quadrature.h"

registerMooseObject("SolidMechanicsApp", ADTotalLagrangianStressDivergence);
registerMooseObject("SolidMechanicsApp", ADTotalLagrangianStressDivergenceAxisymmetricCylindrical);
registerMooseObject("SolidMechanicsApp", ADTotalLagrangianStressDivergenceCentrosymmetricSpherical);
registerMooseObject("SolidMechanicsApp", ADUpdatedLagrangianStressDivergence);
registerMooseObject("SolidMechanicsApp", ADTotalLagrangianWeakPlaneStress);
registerMooseObject("SolidMechanicsApp", ADHomogenizedTotalLagrangianStressDivergence);

template <class G, bool updated, bool plane_stress>
InputParameters
ADLagrangianStressDivergence<G, updated, plane_stress>::validParams()
{
  auto params = ADKernelScalarBase::validParams();
  params.addClassDescription("Assemble Lagrangian force balance with AD.");
  if constexpr (plane_stress)
    params.addParam<unsigned int>("component", 2, "Normal direction");
  else
    params.addRequiredRangeCheckedParam<unsigned int>(
        "component", "component<3", "Displacement component");
  params.addRequiredCoupledVar("displacements", "Displacement components");
  params.addCoupledVar("temperature", "Temperature driving eigenstrain");
  params.addCoupledVar("out_of_plane_strain", "Weak plane stress variable");
  params.addParam<std::vector<MaterialPropertyName>>(
      "eigenstrain_names", {}, "Eigenstrains used by the strain material");
  params.addParam<std::string>("base_name", "Material property prefix");
  params.addParam<bool>("stabilize_strain", false, "Apply F-bar stabilization");
  params.addParam<MooseEnum>(
      "F_bar_mode", MooseEnum("total incremental", "total"), "F-bar averaging scheme");
  params.set<bool>("use_displaced_mesh") = updated;
  return params;
}

template <class G, bool updated, bool plane_stress>
ADLagrangianStressDivergence<G, updated, plane_stress>::ADLagrangianStressDivergence(
    const InputParameters & parameters)
  : ADKernelScalarBase(parameters),
    GuaranteeConsumer(this),
    _base_name(isParamValid("base_name") ? getParam<std::string>("base_name") + "_" : ""),
    _component(getParam<unsigned int>("component")),
    _stress(getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                       (updated ? "cauchy_stress" : "pk1_stress"))),
    _large_kinematics(false),
    _F(getParam<bool>("stabilize_strain") && getParam<MooseEnum>("F_bar_mode") == "incremental"
           ? &getADMaterialPropertyByName<RankTwoTensor>(_base_name +
                                                         "unstabilized_deformation_gradient")
           : nullptr)
{
  if (updated && _F)
    paramError("F_bar_mode", "Use total Lagrangian kernels for incremental F-bar.");
}

template <class G, bool updated, bool plane_stress>
void
ADLagrangianStressDivergence<G, updated, plane_stress>::initialSetup()
{
  ADKernelScalarBase::initialSetup();
  const auto name = _base_name + "deformation_gradient";
  _large_kinematics = hasGuaranteedMaterialProperty(name, Guarantee::LARGE_KINEMATICS);
  if (_use_displaced_mesh != (updated && _large_kinematics))
    paramError("use_displaced_mesh",
               "Only finite-strain updated Lagrangian kernels use the displaced mesh.");
  if (getParam<bool>("stabilize_strain") != hasGuaranteedMaterialProperty(name, Guarantee::F_BAR) ||
      bool(_F) != hasGuaranteedMaterialProperty(name, Guarantee::F_BAR_INCREMENTAL))
    paramError("stabilize_strain",
               "The kernel and strain calculator must use the same F-bar settings.");
}

template <class G, bool updated, bool plane_stress>
void
ADLagrangianStressDivergence<G, updated, plane_stress>::precalculateResidual()
{
  if (!_F || plane_stress)
    return;
  _mean_gradient.assign(_test.size(), 0);
  ADReal volume = 0;
  for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
  {
    const auto & F = (*_F)[_qp];
    const auto dv = _JxW[_qp] * _coord[_qp] * F.det();
    volume += dv;
    const auto inv = F.inverse();
    for (_i = 0; _i < _test.size(); ++_i)
      _mean_gradient[_i] +=
          dv *
          (G::gradOp(_component, _regular_grad_test[_i][_qp], _test[_i][_qp], _q_point[_qp]) * inv)
              .trace();
  }
  for (auto & gradient : _mean_gradient)
    gradient /= volume;
}

template <class G, bool updated, bool plane_stress>
ADReal
ADLagrangianStressDivergence<G, updated, plane_stress>::computeQpResidual()
{
  if constexpr (plane_stress)
    return _test[_i][_qp] * _stress[_qp](2, 2);
  if constexpr (updated)
    return _stress[_qp].row(_component) * _grad_test[_i][_qp];

  const auto grad =
      G::gradOp(_component, _regular_grad_test[_i][_qp], _test[_i][_qp], _q_point[_qp]);
  ADReal residual = _stress[_qp].doubleContraction(ADRankTwoTensor(grad));
  if (_F)
  {
    const auto & F = (*_F)[_qp];
    residual += _stress[_qp].doubleContraction(F) / 3.0 *
                (_mean_gradient[_i] - (grad * F.inverse()).trace());
  }
  return residual;
}

InputParameters
ADHomogenizedTotalLagrangianStressDivergence::validParams()
{
  auto params = HomogenizationInterface<ADTotalLagrangianStressDivergence>::validParams();
  params.renameCoupledVar("scalar_variable", "macro_var", "Macroscopic gradient variables");
  params.addParam<bool>(
      "off_diagonal_jacobian", true, "Include couplings to the macroscopic gradient");
  return params;
}

ADHomogenizedTotalLagrangianStressDivergence::ADHomogenizedTotalLagrangianStressDivergence(
    const InputParameters & parameters)
  : HomogenizationInterface<ADTotalLagrangianStressDivergence>(parameters),
    _gradient(getADMaterialPropertyByName<RankTwoTensor>(_base_name + "deformation_gradient"))
{
  if (!getParam<bool>("off_diagonal_jacobian"))
    paramError("off_diagonal_jacobian", "AD assembles the full homogenization Jacobian.");
  if (_k_order != cmap().size())
    paramError("macro_var", "The scalar variable order must equal the number of constraints.");
}

ADReal
ADHomogenizedTotalLagrangianStressDivergence::computeScalarQpResidual()
{
  if (_component != 0)
    return 0;
  const auto & [indices, constraint] = *std::next(cmap().begin(), _h);
  const auto [i, j] = indices;
  const auto [kind, target] = constraint;
  const auto & F = _gradient[_qp];
  const ADReal value =
      kind == Homogenization::ConstraintType::Stress
          ? _stress[_qp](i, j)
          : (_large_kinematics ? F(i, j) : 0.5 * (F(i, j) + F(j, i))) - Real(i == j);
  return value - target->value(_t, _q_point[_qp]);
}

template class ADLagrangianStressDivergence<GradientOperatorCartesian>;
template class ADLagrangianStressDivergence<GradientOperatorAxisymmetricCylindrical>;
template class ADLagrangianStressDivergence<GradientOperatorCentrosymmetricSpherical>;
template class ADLagrangianStressDivergence<GradientOperatorCartesian, true>;
template class ADLagrangianStressDivergence<GradientOperatorCartesian, false, true>;
