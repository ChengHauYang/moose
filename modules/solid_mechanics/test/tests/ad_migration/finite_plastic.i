!include viscoplastic.i

[Materials]
  inactive = 'viscoplasticity stress'
  [plastic]
    type = ADFiniteStrainPlasticMaterial
    yield_stress = '0 0.4 1 0.4'
    ftol = 1e-10
    rtol = 1e-10
  []
[]
