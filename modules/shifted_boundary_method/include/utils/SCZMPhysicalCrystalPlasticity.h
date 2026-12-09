//* This file is part of the MOOSE framework
//* https://www.mooseframework.org
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SCZMPhysicalBatch.h"

namespace SCZM
{
/// Physical-point history of the multiplicative NEML2 crystal model:
/// nine components of Fp and the scalar slip hardening, per point and accepted time.
class PhysicalCrystalPlasticity
{
public:
  virtual ~PhysicalCrystalPlasticity() = default;
  virtual void evaluate(Real * phi,
                        const std::string & memory_device,
                        const std::vector<Real> & old,
                        const std::vector<Real> & older,
                        Real t,
                        Real t_old,
                        Real t_older,
                        bool jacobian,
                        PhysicalConstitutiveResponse * response,
                        std::vector<Real> * next_history) = 0;
};
std::unique_ptr<PhysicalCrystalPlasticity>
makePhysicalCrystalPlasticity(const std::string & file,
                              bool eager,
                              const std::string & device,
                              const std::vector<Real> & orientation);
}
