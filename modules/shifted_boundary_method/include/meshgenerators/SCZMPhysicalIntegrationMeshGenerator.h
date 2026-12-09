//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MeshGenerator.h"

/**
 * Restrict grainwise aggregated Cartesian Q1 fields to a physical TRI6 integration mesh.
 * Each straight-sided triangle lies in one background cell and one grain. Grain interfaces
 * on the input must already have independent nodes on the two sides.
 */
class SCZMPhysicalIntegrationMeshGenerator : public MeshGenerator
{
public:
  static InputParameters validParams();
  SCZMPhysicalIntegrationMeshGenerator(const InputParameters & parameters);

protected:
  std::unique_ptr<MeshBase> generate() override;

private:
  std::unique_ptr<MeshBase> & _integration;
  std::unique_ptr<MeshBase> & _background;
};
