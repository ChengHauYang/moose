//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ArrayIntegratedBC.h"

/**
 * Boundary source -s for an array variable u, with s a RealEigenVector material property in which
 * each component depends only on the same component of u. The Jacobian comes from ds/du and from
 * ds/dv for coupled standard variables v, all RealEigenVector material properties.
 */
class ArrayMaterialPropertyBC : public ArrayIntegratedBC
{
public:
  static InputParameters validParams();

  ArrayMaterialPropertyBC(const InputParameters & parameters);

protected:
  virtual void computeQpResidual(RealEigenVector & residual) override;
  virtual RealEigenVector computeQpJacobian() override;
  virtual RealEigenMatrix computeQpOffDiagJacobian(const MooseVariableFEBase & jvar) override;

  /// Error if \p v does not have one value per component
  void checkSize(const RealEigenVector & v, const std::string & what) const;

  /// The source and ds/du
  const MaterialProperty<RealEigenVector> & _source;
  const MaterialProperty<RealEigenVector> & _dsource_du;

  /// Coupled standard variable numbers and ds/dv for each
  std::vector<unsigned int> _v_vars;
  std::vector<const MaterialProperty<RealEigenVector> *> _dsource_dv;
};
