//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "ADComputeMultipleInelasticStress.h"

#include "ComputeMultipleInelasticStressBase.h"
#include "IsotropicPlasticityStressUpdate.h"
#include "PowerLawCreepStressUpdate.h"

/**
 * ComputeCreepPlasticityStress computes the stress, the consistent tangent
 * operator (or an approximation to it), and a decomposition of the strain
 * into elastic and inelastic parts.  By default finite strains are assumed.
 *
 * The elastic strain is calculated by subtracting the computed inelastic strain
 * increment tensor from the mechanical strain tensor.  Mechanical strain is
 * considered as the sum of the elastic and inelastic (plastic, creep, ect) strains.
 *
 * This material is used specifically to combine creep and plasticity.  The solve
 * happens for both materials simultaneously rather than with a staggered approach.
 */

template <bool is_ad>
class ComputeCreepPlasticityStressTempl
  : public std::
        conditional_t<is_ad, ADComputeMultipleInelasticStress, ComputeMultipleInelasticStressBase>
{
  using Base = std::
      conditional_t<is_ad, ADComputeMultipleInelasticStress, ComputeMultipleInelasticStressBase>;

public:
  static InputParameters validParams();

  ComputeCreepPlasticityStressTempl(const InputParameters & parameters);

  virtual void initialSetup() override;

protected:
  virtual std::vector<MaterialName> getInelasticModelNames() override;

  /**
   * Given the _strain_increment[_qp], iterate over all of the user-specified
   * recompute materials in order to find an admissible stress (which is placed
   * into _stress[_qp]) and set of inelastic strains, as well as the tangent operator
   * (which is placed into _Jacobian_mult[_qp]).
   * @param elastic_strain_increment The elastic part of _strain_increment[_qp] after the iterative
   * process has converged
   * @param combined_inelastic_strain_increment The inelastic part of _strain_increment[_qp] after
   * the iterative process has converged.
   */
  virtual void
  updateQpState(GenericRankTwoTensor<is_ad> & elastic_strain_increment,
                GenericRankTwoTensor<is_ad> & combined_inelastic_strain_increment) override;

  void updateModel(unsigned int i, GenericRankTwoTensor<is_ad> & strain);
  void computeStress(const GenericRankTwoTensor<is_ad> & elastic_strain_increment,
                     GenericRankTwoTensor<is_ad> & stress);
  void computeTangentOperators();
  void
  computeInelasticStrainIncrements(GenericReal<is_ad> effective_trial_stress,
                                   const GenericRankTwoTensor<is_ad> & deviatoric_trial_stress);
  void finalizeConstitutiveModels();

  PowerLawCreepStressUpdateTempl<is_ad> * _creep_model;
  IsotropicPlasticityStressUpdateTempl<is_ad> * _plasticity_model;

  GenericReal<is_ad> _effective_creep_strain_increment;
  GenericReal<is_ad> _effective_plastic_strain_increment;

  std::array<GenericRankTwoTensor<is_ad>, 2> _inelastic_strain_increment;

  using Base::_absolute_tolerance;
  using Base::_console;
  using Base::_damage_model;
  using Base::_elastic_strain_old;
  using Base::_elasticity_tensor;
  using Base::_internal_solve_full_iteration_history;
  using Base::_is_elasticity_tensor_guaranteed_isotropic;
  using Base::_material_timestep_limit;
  using Base::_max_iterations;
  using Base::_models;
  using Base::_name;
  using Base::_num_models;
  using Base::_perform_finite_strain_rotations;
  using Base::_qp;
  using Base::_relative_tolerance;
  using Base::_strain_increment;
  using Base::_stress;
  using Base::_stress_old;
  using Base::_t;
  using Base::_undamaged_stress_old;
};

using ComputeCreepPlasticityStress = ComputeCreepPlasticityStressTempl<false>;
using ADComputeCreepPlasticityStress = ComputeCreepPlasticityStressTempl<true>;
