//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TrussMaterial.h"

// MOOSE includes
#include "Material.h"
#include "MooseMesh.h"
#include "MooseVariable.h"
#include "NonlinearSystem.h"

#include "libmesh/quadrature.h"

template <bool is_ad>
InputParameters
TrussMaterialTempl<is_ad>::validParams()
{
  InputParameters params = Material::validParams();
  params.addParam<std::string>("base_name",
                               "Optional parameter that allows the user to define "
                               "multiple mechanics material systems on the same "
                               "block, i.e. for multiple phases");
  params.addRequiredCoupledVar(
      "displacements",
      "The displacements appropriate for the simulation geometry and coordinate system");
  params.addCoupledVar("youngs_modulus", "Variable containing Young's modulus");
  return params;
}

template <bool is_ad>
TrussMaterialTempl<is_ad>::TrussMaterialTempl(const InputParameters & parameters)
  : Material(parameters),
    _base_name(isParamValid("base_name") ? getParam<std::string>("base_name") + "_" : ""),
    _youngs_modulus(coupledGenericValue<is_ad>("youngs_modulus")),
    _total_stretch(declareGenericProperty<Real, is_ad>(_base_name + "total_stretch")),
    _elastic_stretch(declareGenericProperty<Real, is_ad>(_base_name + "elastic_stretch")),
    _axial_stress(declareGenericProperty<Real, is_ad>(_base_name + "axial_stress")),
    _e_over_l(declareGenericProperty<Real, is_ad>(_base_name + "e_over_l")),
    _current_direction(declareGenericProperty<RealVectorValue, is_ad>(_base_name + "current_direction"))
{
  const std::vector<VariableName> & nl_vnames(getParam<std::vector<VariableName>>("displacements"));
  _ndisp = nl_vnames.size();

  // Fetch nonlinear variables.
  for (unsigned int i = 0; i < _ndisp; ++i)
    _disp_var.push_back(&_fe_problem.getStandardVariable(_tid, nl_vnames[i]));

  if constexpr (is_ad)
  {
    _ad_disp_dof_values.resize(_ndisp);
    for (const auto i : make_range(_ndisp))
      _ad_disp_dof_values[i] = &adCoupledDofValues("displacements", i);
  }
}

template <bool is_ad>
void
TrussMaterialTempl<is_ad>::initQpStatefulProperties()
{
  _axial_stress[_qp] = 0.0;
  _total_stretch[_qp] = 0.0;
  _elastic_stretch[_qp] = 0.0;
}

template <bool is_ad>
void
TrussMaterialTempl<is_ad>::computeProperties()
{
  // Check for consistency of the number of element nodes.
  mooseAssert(_current_elem->n_nodes() == 2, "Truss element needs to have exactly two nodes.");

  // Fetch the two end nodes for _current_elem.
  const Node * const node0 = _current_elem->node_ptr(0);
  const Node * const node1 = _current_elem->node_ptr(1);

  // Calculate original length of a truss element.
  RealGradient dxyz;
  for (unsigned int i = 0; i < _ndisp; ++i)
    dxyz(i) = (*node1)(i) - (*node0)(i);
  _origin_length = dxyz.norm();

  // Fetch the solution for the two end nodes.
  GenericRealVectorValue<is_ad> current_dxyz(dxyz);
  if constexpr (is_ad)
    for (const auto i : make_range(_ndisp))
      current_dxyz(i) = dxyz(i) + (*_ad_disp_dof_values[i])[1] - (*_ad_disp_dof_values[i])[0];
  else
  {
    NonlinearSystemBase & nonlinear_sys = _fe_problem.getNonlinearSystemBase(/*nl_sys_num=*/0);
    const NumericVector<Number> & sol = *nonlinear_sys.currentSolution();
    for (const auto i : make_range(_ndisp))
      current_dxyz(i) += sol(node1->dof_number(nonlinear_sys.number(), _disp_var[i]->number(), 0)) -
                           sol(node0->dof_number(nonlinear_sys.number(), _disp_var[i]->number(), 0));
  }

  // Calculate current length of a truss element.
  _current_length = current_dxyz.norm();

  for (_qp = 0; _qp < _qrule->n_points(); ++_qp)
  {
    _current_direction[_qp] = current_dxyz / _current_length;
    _e_over_l[_qp] = _youngs_modulus[_qp] / _origin_length;
    computeQpStrain();
    computeQpStress();
  }
}

template class TrussMaterialTempl<false>;
template class TrussMaterialTempl<true>;
