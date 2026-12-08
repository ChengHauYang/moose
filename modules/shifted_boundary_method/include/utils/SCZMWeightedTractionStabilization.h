//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details

#pragma once

#include "MooseObject.h"
#include "MooseEnum.h"

/** Configuration shared by the shifted cohesive-zone weighted-traction kernels. */
namespace SCZMWeightedTractionStabilization
{
/// Adds the stabilization selector, the only stabilization parameter of the host interface kernels
inline void
addModeParam(InputParameters & params)
{
  params.addParam<MooseEnum>(
      "stabilization",
      MooseEnum("none weighted_traction", "none"),
      "Interface flux stabilization. 'weighted_traction' solves a local Robin equation using the "
      "cohesive law and average bulk stress traction.");
}

inline void
addParams(InputParameters & params)
{
  addModeParam(params);
  params.addRangeCheckedParam<Real>(
      "stabilization_gamma",
      5.0,
      "stabilization_gamma > 0",
      "Dimensionless multiplier of the Robin parameter beta, which is derived per paired "
      "interface quadrature point from the normal bulk stiffness over the element normal length on "
      "each side.");
  params.addParam<MooseEnum>(
      "stabilization_update",
      MooseEnum("initial timestep", "initial"),
      "When the Robin parameter beta and the side traction weights are derived from the bulk "
      "tangent. 'initial' derives them once, from the first evaluation, and keeps them for the "
      "whole simulation. 'timestep' re-derives them at the start of every time step from the bulk "
      "tangent of the last converged solve, so that they follow an evolving (e.g. elastoplastic) "
      "algorithmic tangent, and keeps them fixed during the step's nonlinear solve.");
}

struct Settings
{
  bool enabled = false;
  Real gamma = 5.0;
  /// Whether beta and the side weights are re-derived at the start of every time step
  bool timestep_update = false;
};

inline Settings
settings(const MooseObject & object)
{
  Settings result;
  result.enabled = object.getParam<MooseEnum>("stabilization") == "weighted_traction";
  if (!result.enabled)
  {
    for (const auto & name : {"stabilization_gamma", "stabilization_update"})
      if (object.isParamSetByUser(name))
        object.paramError(name, "This parameter requires 'stabilization = weighted_traction'.");
    return result;
  }

  result.gamma = object.getParam<Real>("stabilization_gamma");
  result.timestep_update = object.getParam<MooseEnum>("stabilization_update") == "timestep";
  return result;
}
} // namespace SCZMWeightedTractionStabilization
