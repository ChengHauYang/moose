!include lagrangian.i

[Materials]
  [source]
    type = ADComputeFiniteStrainElasticStress
  []
  [stress]
    type := ADComputeLagrangianWrappedStress
  []
[]
