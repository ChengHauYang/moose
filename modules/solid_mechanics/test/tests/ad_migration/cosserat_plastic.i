!include cosserat_incremental.i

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
  inactive := 'strain stress elasticity_tensor mohr capped'
  [update]
    inelastic_models := return_map
  []
  [return_map]
    type = ADMultiParameterPlasticityStressUpdate
    model = weak
    compliance_tensor = compliance_tensor
  []
  [weak]
    type = CappedWeakPlaneCosseratStressUpdate
    cohesion = mc_coh
    tan_friction_angle = mc_psi
    tan_dilation_angle = mc_psi
    tensile_strength = ts
    compressive_strength = cs
    tip_smoother = 0
    smoothing_tol = 0
    yield_function_tol = 1e-10
  []
  [mohr]
    type = CappedMohrCoulombCosseratStressUpdate
    host_youngs_modulus = 12
    host_poissons_ratio = 0.25
    tensile_strength = ts
    compressive_strength = cs
    cohesion = mc_coh
    friction_angle = mc_phi
    dilation_angle = mc_psi
    smoothing_tol = 0
    yield_function_tol = 1e-10
  []
  [capped]
    type = CappedDruckerPragerCosseratStressUpdate
    host_youngs_modulus = 12
    host_poissons_ratio = 0.25
    DP_model = dp
    tensile_strength = ts
    compressive_strength = cs
    yield_function_tol = 1e-10
    tip_smoother = 0.01
    smoothing_tol = 1e-5
  []
[]
