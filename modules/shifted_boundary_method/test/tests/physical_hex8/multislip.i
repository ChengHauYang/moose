[Tensors]
  # Mandel isotropic stiffness for SlipSystemElasticInteraction, from the SAME
  # (E, nu) as [Models/svk]. Keep the two in step: the coupling matrix is only
  # consistent with the residual if they agree.
  [C_cd_iso]
    type = Python
    expr = 'SSR4((lambda E, nu: (lambda lam, mu: 2.0 * mu * torch.eye(6, dtype=torch.float64) + torch.nn.functional.pad(torch.full((3, 3), lam, dtype=torch.float64), (0, 3, 0, 3)))(E * nu / ((1 + nu) * (1 - 2 * nu)), E / (2 * (1 + nu))))(1e5, 0.25))'
  []
  # Crystal geometry inputs
  [a]
    type = Python
    expr = 'Scalar(1.0)'
  []
  [sdirs]
    type = Python
    expr = 'MillerIndex(torch.tensor([1, 1, 0], dtype=torch.int64))'
  []
  [splanes]
    type = Python
    expr = 'MillerIndex(torch.tensor([1, 1, 1], dtype=torch.int64))'
  []
[]

[Data]
  [crystal_geometry]
    type = CubicCrystal
    lattice_parameter = 'a'
    slip_directions = 'sdirs'
    slip_planes = 'splanes'
  []
[]

[Models]
  # Orientation remains constant; convert modified Rodrigues to the rotation matrix R.
  [euler_rodrigues]
    type = RotationMatrix
    from = 'orientation'
    to = 'R'
  []
  # Hardening (very simple)
  [slip_strength]
    type = SingleSlipStrengthMap
    constant_strength = 50.0
    slip_hardening = 'tauc'
    slip_strengths = 'tauc_i'
  []
  [voce_hardening]
    type = VoceSingleSlipHardeningRule
    initial_slope = 500.0
    saturated_hardening = 50.0
    slip_hardening = 'tauc'
    sum_slip_rates = 'gamma_rate'
    # Native does not auto-derive output names from input renames; provide
    # ``tauc_rate`` explicitly so it matches the integrator's expectation.
    slip_hardening_rate = 'tauc_rate'
  []
  # Elasticity: St. Venant-Kirchhoff with Green-Lagrange strain
  [mult_decomp]
    type = R2Multiplication
    A = 'deformation_gradient'
    B = 'plastic_deformation_gradient'
    to = 'Fe'
    invert_B = true
  []
  [gl_strain]
    type = GreenLagrangeStrain
    deformation_gradient = 'Fe'
    strain = 'E'
  []
  [svk]
    type = LinearIsotropicElasticity
    coefficients = '1e5 0.25'
    coefficient_types = 'YOUNGS_MODULUS POISSONS_RATIO'
    strain = 'E'
    stress = 'S'
  []
  [elasticity]
    type = ComposedModel
    models = 'mult_decomp gl_strain svk'
  []
  # CP flow rule
  [resolved_shear]
    type = ResolvedShear
    resolved_shears = 'tau_i'
    stress = 'S'
    orientation_matrix = 'R'
  []
  [slip_rule]
    type = PowerLawSlipRule
    n = 8.0
    gamma0 = 2.0e-1
    slip_rates = 'gamma_rate_i'
    resolved_shears = 'tau_i'
    slip_strengths = 'tauc_i'
  []
  [sum_slip_rates]
    type = SumSlipRates
    slip_rates = 'gamma_rate_i'
    sum_slip_rates = 'gamma_rate'
  []
  [plastic_velgrad]
    type = PlasticSpatialVelocityGradient
    plastic_spatial_velocity_gradient = 'Lp'
    slip_rates = 'gamma_rate_i'
    orientation_matrix = 'R'
  []
  [plastic_defgrad_rate]
    type = R2Multiplication
    A = 'Lp'
    B = 'plastic_deformation_gradient'
    to = 'plastic_deformation_gradient_rate'
  []
  # Residuals
  [integrate_slip_hardening]
    type = ScalarBackwardEulerTimeIntegration
    variable = 'tauc'
  []
  [integrate_plastic_defgrad]
    type = R2BackwardEulerTimeIntegration
    variable = 'plastic_deformation_gradient'
  []
  [implicit_rate]
    type = ComposedModel
    models = 'euler_rodrigues slip_strength voce_hardening elasticity resolved_shear slip_rule
              sum_slip_rates plastic_velgrad plastic_defgrad_rate integrate_slip_hardening
              integrate_plastic_defgrad'
  []
[]

[EquationSystems]
  [eq_sys]
    type = NonlinearSystem
    model = 'implicit_rate'
    unknowns = 'tauc plastic_deformation_gradient'
    residuals = 'tauc_residual plastic_deformation_gradient_residual'
  []
[]

[Solvers]
  [newton]
    type = Newton
    linear_solver = 'lu'
  []
  [lu]
    type = DenseLU
  []
[]

[Models]
  # Blocks whose variable names carry the same value in both graphs are the
  # residual's OWN, listed here rather than duplicated: `euler_rodrigues`,
  # `plastic_velgrad`, `slip_rule`, `sum_slip_rates`.
  # The orientation is a given here rather than an unknown, so the rotation matrix
  # is the same value in both graphs and is reused outright. The twins that remain
  # are the ones
  # that genuinely differ -- the trial chain (same leaves, trial values), the
  # lagged strength/hardening leaves (they read `~1`), and the forward-Euler
  # integrators (the residual integrates backward, which is a different model
  # rather than a rename).
  # --- trial state: plastic_deformation_gradient frozen at its old value, so Fe_trial = F * plastic_deformation_gradient~1^-1 ---
  [pred_trial_Fe]
    type = R2Multiplication
    A = 'deformation_gradient'
    B = 'plastic_deformation_gradient~1'
    to = 'Fe_trial'
    invert_B = true
  []
  [pred_trial_E]
    type = GreenLagrangeStrain
    deformation_gradient = 'Fe_trial'
    strain = 'E_trial'
  []
  [pred_trial_S]
    type = LinearIsotropicElasticity
    coefficients = '1e5 0.25'
    coefficient_types = 'YOUNGS_MODULUS POISSONS_RATIO'
    strain = 'E_trial'
    stress = 'S_trial'
  []
  [pred_trial_rss]
    type = ResolvedShear
    stress = 'S_trial'
    orientation_matrix = 'R'
    resolved_shears = 'tau_i_trial'
  []
  [pred_coupling]
    type = SlipSystemElasticInteraction
    orientation = 'orientation'
    elastic_stiffness_tensor = 'C_cd_iso'
    coupling = 'slip_coupling'
  []
  # Slip strengths are LAGGED at the old hardening: the condensed system treats
  # them as frozen over the step.
  [pred_slip_strength]
    type = SingleSlipStrengthMap
    constant_strength = 50.0
    slip_hardening = 'tauc~1'
    slip_strengths = 'tauc_i'
  []

  # --- coordinate descent on phi(gdot) + A gdot = b ---
  [pred_cd]
    type = CoordinateDescentPredictor
    rate_law = 'slip_rule'
    driving_force_input = 'tau_i'
    coupling = 'slip_coupling'
    trial_driving_force = 'tau_i_trial'
    rate = 'gamma_rate_i'
    sweeps = 16
  []

  # --- push the predicted rates back onto plastic_deformation_gradient and tauc ---
  [pred_plastic_deformation_gradient_rate]
    type = R2Multiplication
    A = 'Lp'
    B = 'plastic_deformation_gradient~1'
    to = 'plastic_deformation_gradient_pred_rate'
  []
  [pred_plastic_deformation_gradient]
    type = R2ForwardEulerTimeIntegration
    variable = 'plastic_deformation_gradient_cd'
    old_variable = 'plastic_deformation_gradient~1'
    rate = 'plastic_deformation_gradient_pred_rate'
  []
  [pred_tauc_rate]
    type = VoceSingleSlipHardeningRule
    initial_slope = 500.0
    saturated_hardening = 50.0
    slip_hardening = 'tauc~1'
    sum_slip_rates = 'gamma_rate'
    slip_hardening_rate = 'tauc_pred_rate'
  []
  [pred_tauc]
    type = ScalarForwardEulerTimeIntegration
    variable = 'tauc_cd'
    old_variable = 'tauc~1'
    rate = 'tauc_pred_rate'
  []
  # Cold step -> the coordinate-descent guess; every later step -> linear
  # extrapolation, which is what the parent uses and what this scenario needs
  # (a mixed-stiffness batch stalls on a frozen guess). One model, one
  # first-step test -- the extrapolator already had it.
  [pred_extrapolate]
    type = LinearExtrapolationPredictor
    unknowns_Scalar = 'tauc'
    unknowns_R2 = 'plastic_deformation_gradient'
    cold = 'tauc:tauc_cd plastic_deformation_gradient:plastic_deformation_gradient_cd'
  []
  [predictor]
    type = ComposedModel
    models = 'pred_trial_Fe pred_trial_E pred_trial_S euler_rodrigues pred_trial_rss pred_coupling
              pred_slip_strength pred_cd plastic_velgrad pred_plastic_deformation_gradient_rate pred_plastic_deformation_gradient sum_slip_rates
              pred_tauc_rate pred_tauc pred_extrapolate'
  []
  [model]
    type = ImplicitUpdate
    equation_system = 'eq_sys'
    solver = 'newton'
    predictor = 'predictor'
  []
  # Convert PK2 stress to a full second order tensor
  [full_stress]
    type = SR2ToR2
    input = 'S'
    output = 'neml2_stress'
  []
  [model_with_pk2_stress]
    type = ComposedModel
    models = 'model elasticity full_stress'
    additional_outputs = 'plastic_deformation_gradient'
  []
[]
