!include viscoplastic.i

[UserObjects]
  [limit]
    type = SolidMechanicsHardeningConstant
    value = 1
  []
  [ts]
    type = SolidMechanicsHardeningConstant
    value = 1000
  []
  [cs]
    type = SolidMechanicsHardeningConstant
    value = 1000
  []
  [mc_coh]
    type = SolidMechanicsHardeningConstant
    value = 0.4
  []
  [mc_phi]
    type = SolidMechanicsHardeningConstant
    value = 20
    convert_to_radians = true
  []
  [mc_psi]
    type = SolidMechanicsHardeningConstant
    value = 0.1
  []
  [dp]
    type = SolidMechanicsPlasticDruckerPrager
    mc_cohesion = mc_coh
    mc_friction_angle = mc_phi
    mc_dilation_angle = mc_psi
    mc_interpolation_scheme = native
    internal_constraint_tolerance = 1 # irrelevant here
    yield_function_tolerance = 1      # irrelevant here
  []
[]

[Materials]
  inactive = viscoplasticity
  [stress]
    inelastic_models := return_map
  []
  [return_map]
    type = ADMultiParameterPlasticityStressUpdate
    model = weak
  []
  [weak]
    type = CappedWeakPlaneStressUpdate
    cohesion = mc_coh
    tan_friction_angle = mc_psi
    tan_dilation_angle = mc_psi
    tensile_strength = limit
    compressive_strength = cs
    tip_smoother = 0
    smoothing_tol = 0
    yield_function_tol = 1e-10
  []
[]

[ICs/shear]
  function := '0.02*x + 0.3*y'
[]
