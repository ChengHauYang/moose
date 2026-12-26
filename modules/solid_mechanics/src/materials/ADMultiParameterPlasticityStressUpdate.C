//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ADMultiParameterPlasticityStressUpdate.h"
#include "MultiParameterPlasticityStressUpdate.h"
#include "RankTwoTensor.h"

registerMooseObject("SolidMechanicsApp", ADMultiParameterPlasticityStressUpdate);

InputParameters
ADMultiParameterPlasticityStressUpdate::validParams()
{
  auto params = ADStressUpdateBase::validParams();
  params.addClassDescription("Apply the consistent tangent of a multi-parameter plasticity model "
                             "to AD strain increments.");
  params.addRequiredParam<MaterialName>("model", "Multi-parameter stress update to evaluate");
  params.addParam<MaterialPropertyName>("compliance_tensor",
                                        "Compliance for nonsymmetric Cosserat elasticity");
  return params;
}

ADMultiParameterPlasticityStressUpdate::ADMultiParameterPlasticityStressUpdate(
    const InputParameters & parameters)
  : ADStressUpdateBase(parameters),
    _model(nullptr),
    _compliance(isParamValid("compliance_tensor")
                    ? &getADMaterialProperty<RankFourTensor>("compliance_tensor")
                    : nullptr)
{
}

StressUpdateBase &
ADMultiParameterPlasticityStressUpdate::model()
{
  if (!_model)
  {
    _model = dynamic_cast<MultiParameterPlasticityStressUpdate *>(&getMaterial("model"));
    if (!_model)
      paramError("model", "Expected a MultiParameterPlasticityStressUpdate model.");
  }
  return *_model;
}

void
ADMultiParameterPlasticityStressUpdate::initialSetup()
{
  ADStressUpdateBase::initialSetup();
  model();
}

bool
ADMultiParameterPlasticityStressUpdate::requiresIsotropicTensor()
{
  return model().requiresIsotropicTensor();
}

void
ADMultiParameterPlasticityStressUpdate::propagateQpStatefulProperties()
{
  _model->setQp(_qp);
  _model->propagateQpStatefulProperties();
}

Real
ADMultiParameterPlasticityStressUpdate::computeTimeStepLimit()
{
  _model->setQp(_qp);
  return _model->computeTimeStepLimit();
}

void
ADMultiParameterPlasticityStressUpdate::updateState(ADRankTwoTensor & strain_increment,
                                                    ADRankTwoTensor & inelastic_strain_increment,
                                                    const ADRankTwoTensor & rotation_increment,
                                                    ADRankTwoTensor & stress_new,
                                                    const RankTwoTensor & stress_old,
                                                    const ADRankFourTensor & elasticity_tensor,
                                                    const RankTwoTensor & elastic_strain_old,
                                                    bool,
                                                    RankFourTensor &)
{
  const bool jacobian = _fe_problem.currentlyComputingJacobian() ||
                        _fe_problem.currentlyComputingResidualAndJacobian();
  if (jacobian)
    for (const auto i : make_range(Moose::dim))
      for (const auto j : make_range(Moose::dim))
      {
        if (rotation_increment(i, j).derivatives().size())
          paramError("model", "The return-map tangent requires a fixed rotation increment.");
        for (const auto k : make_range(Moose::dim))
          for (const auto l : make_range(Moose::dim))
            if (elasticity_tensor(i, j, k, l).derivatives().size())
              paramError("model",
                         "The return-map tangent requires solution-independent elasticity.");
      }

  const auto C = MetaPhysicL::raw_value(elasticity_tensor);
  RankTwoTensor elastic = MetaPhysicL::raw_value(strain_increment);
  RankTwoTensor stress = MetaPhysicL::raw_value(stress_new);
  RankTwoTensor plastic;
  RankFourTensor tangent;
  _model->setQp(_qp);
  _model->updateState(elastic,
                      plastic,
                      MetaPhysicL::raw_value(rotation_increment),
                      stress,
                      stress_old,
                      C,
                      elastic_strain_old,
                      jacobian,
                      tangent);

  // The local tangent is d(stress)/d(applied strain). Only the differential
  // of the AD argument enters the linearization, never its primal value.
  const auto de = strain_increment - MetaPhysicL::raw_value(strain_increment);
  stress_new = stress;
  strain_increment = elastic;
  inelastic_strain_increment = plastic;
  if (jacobian)
  {
    const auto ds = tangent * de;
    const auto dee = _compliance ? (*_compliance)[_qp] * ds : C.invSymm() * ds;
    stress_new += ds;
    strain_increment += dee;
    inelastic_strain_increment += de - dee;
  }
}
