!include lagrangian.i

[Materials]
  [source]
    type = ADComputeFiniteStrainElasticStress
  []
  [convert]
    type = ADRankTwoTensorToSymmetricRankTwoTensor
    from = stress
    to = symmetric_stress
  []
  [stress]
    type := ADComputeLagrangianObjectiveCustomSymmetricStress
    custom_small_stress = symmetric_stress
  []
[]
