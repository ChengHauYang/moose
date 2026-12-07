//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "GeneralVectorPostprocessor.h"

class KokkosSCZMStabilizationData;

/**
 * Test-only sampler of the weighted traction data at every interface quadrature point: the point
 * on the surrogate face, the side weight w_p and beta, the weighted bulk traction
 * T_h = w_p P_p N + (1 - w_p) P_n N, the stabilized traction T = f(j), and the auxiliary jump j of
 * the Robin equation beta (j - J_d) + f(j) = T_h, all in global components. The Robin defect
 * j - J_d = (T_h - T) / beta follows from these. The values are those of the last residual
 * evaluation. Rows are ordered by primary element ID, face side, and quadrature point. Serial only.
 */
class KokkosSCZMStabilizationSampler : public GeneralVectorPostprocessor
{
public:
  static InputParameters validParams();

  KokkosSCZMStabilizationSampler(const InputParameters & parameters);

  void initialize() override;
  void execute() override;
  void finalize() override {}

protected:
  const KokkosSCZMStabilizationData & _data;
  const unsigned int _dim;

  VectorPostprocessorValue & _x;
  VectorPostprocessorValue & _y;
  VectorPostprocessorValue & _z;
  VectorPostprocessorValue & _beta;
  VectorPostprocessorValue & _primary_weight;
  /// Weighted bulk traction, stabilized traction, and auxiliary jump, by component
  std::vector<VectorPostprocessorValue *> _bulk_traction;
  std::vector<VectorPostprocessorValue *> _traction;
  std::vector<VectorPostprocessorValue *> _auxiliary_jump;
};
