!include lagrangian.i

[UserObjects]
  [flowstress]
    type = ADHEVPRambergOsgoodHardening
    yield_stress = 2
    hardening_exponent = 0.1
    reference_plastic_strain = 0.02
    intvar_prop_name = ep_eqv
  []
  [flowrate]
    type = ADHEVPFlowRatePowerLawJ2
    reference_flow_rate = 0.001
    flow_rate_exponent = 2
    flow_rate_tol = 1
    strength_prop_name = flowstress
  []
  [ep_eqv]
    type = ADHEVPEqvPlasticStrain
    intvar_rate_prop_name = ep_eqv_rate
  []
  [ep_eqv_rate]
    type = ADHEVPEqvPlasticStrainRate
    flow_rate_prop_name = flowrate
  []
[]

[Materials]
  [viscop]
    type = ADFiniteStrainHyperElasticViscoPlastic
    resid_abs_tol = 1e-14
    resid_rel_tol = 1e-10
    maxiters = 50
    max_substep_iteration = 5
    flow_rate_user_objects = flowrate
    strength_user_objects = flowstress
    internal_var_user_objects = ep_eqv
    internal_var_rate_user_objects = ep_eqv_rate
  []
  [stress]
    type := ADComputeLagrangianWrappedStress
    rotate_old_stress = true
  []
[]
