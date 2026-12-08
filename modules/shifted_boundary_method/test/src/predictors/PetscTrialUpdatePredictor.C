//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "Predictor.h"
#include "libmesh/petsc_solver_exception.h"
#include "libmesh/petsc_vector.h"

/// Applies a saved increment to the trial solution while retaining the checkpointed history.
class PetscTrialUpdatePredictor : public Predictor
{
public:
  static InputParameters validParams();
  PetscTrialUpdatePredictor(const InputParameters & parameters);
  void apply(NumericVector<Number> & solution) override;

private:
  const FileName _increment_file;
};

registerMooseObject("ShiftedBoundaryMethodTestApp", PetscTrialUpdatePredictor);

InputParameters
PetscTrialUpdatePredictor::validParams()
{
  InputParameters params = Predictor::validParams();
  params.addClassDescription("Apply a PETSc binary solution increment to a checkpointed trial.");
  params.addRequiredParam<FileName>("increment_file", "PETSc binary vector in solution DOF order");
  return params;
}

PetscTrialUpdatePredictor::PetscTrialUpdatePredictor(const InputParameters & parameters)
  : Predictor(parameters), _increment_file(getParam<FileName>("increment_file"))
{
}

void
PetscTrialUpdatePredictor::apply(NumericVector<Number> & solution)
{
  auto increment = solution.zero_clone();
  auto & petsc_increment = cast_ref<libMesh::PetscVector<Number> &>(*increment);
  PetscViewer viewer;
  LibmeshPetscCall(PetscViewerBinaryOpen(
      solution.comm().get(), _increment_file.c_str(), FILE_MODE_READ, &viewer));
  LibmeshPetscCall(VecLoad(petsc_increment.vec(), viewer));
  LibmeshPetscCall(PetscViewerDestroy(&viewer));
  solution.add(_scale, *increment);
  solution.close();
}
