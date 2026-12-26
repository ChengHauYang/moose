!include viscoplastic.i

[Materials]
  inactive = 'stress viscoplasticity'
  [creep]
    type = ADPowerLawCreepStressUpdate
    coefficient = 0.0005
    n_exponent = 2
    activation_energy = 0
  []
  [plasticity]
    type = ADIsotropicPlasticityStressUpdate
    yield_stress = 0.4
    hardening_constant = 5
  []
  [combined]
    type = ADComputeCreepPlasticityStress
    creep_model = creep
    plasticity_model = plasticity
    perform_finite_strain_rotations = false
    relative_tolerance = 1e-11
    absolute_tolerance = 1e-13
  []
[]
