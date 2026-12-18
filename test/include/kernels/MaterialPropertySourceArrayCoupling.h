//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Kernel.h"

/**
 * Source term -s for a standard variable v, with s a Real material property that also depends on a
 * coupled array variable u. The Jacobian comes from ds/dv (Real) and ds/du (RealEigenVector).
 */
class MaterialPropertySourceArrayCoupling : public Kernel
{
public:
  static InputParameters validParams();

  MaterialPropertySourceArrayCoupling(const InputParameters & parameters);

protected:
  virtual void initialSetup() override;
  virtual Real computeQpResidual() override;
  virtual Real computeQpJacobian() override;
  virtual RealEigenVector computeQpOffDiagJacobianArray(const ArrayMooseVariable & jvar) override;

  /// The source and its derivatives
  const MaterialProperty<Real> & _source;
  const MaterialProperty<Real> & _dsource_dv;
  const MaterialProperty<RealEigenVector> & _dsource_du;

  /// The coupled array variable number
  const unsigned int _u_var;

  /// Its number of components
  const unsigned int _u_count;
};
