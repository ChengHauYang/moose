# Weighted traction shifted cohesive zone of common.i with equal side weights. The objects that
# action.i adds are written out one by one so that the prepass data object can be the test-only
# KokkosSCZMArithmeticStabilizationData, which replaces the automatic side weights and beta by
# w = 1/2 and beta = gamma (a_p + a_n) / 2. Its side_weights and beta_mean parameters restore one
# of the two automatic choices at a time.

[InterfaceKernels]
  [sczm_x]
    type = KokkosSCZMInterfaceKernelTotalLagrangian
    variable = disp_x
    neighbor_var = disp_x
    component = 0
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
    directional_correction = true
    stabilization = weighted_traction
    stabilization_data = stabilization_data
    stress_recovery = ${stress_recovery}
    stress = pk1_stress
    tangent = dpk1_d_grad_u
    volume_tangent = dpk1_d_grad_u
    tangent_definition = pk1_wrt_deformation_gradient
  []
  [sczm_y]
    type = KokkosSCZMInterfaceKernelTotalLagrangian
    variable = disp_y
    neighbor_var = disp_y
    component = 1
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
    directional_correction = true
    stabilization = weighted_traction
    stabilization_data = stabilization_data
    stress_recovery = ${stress_recovery}
    stress = pk1_stress
    tangent = dpk1_d_grad_u
    volume_tangent = dpk1_d_grad_u
    tangent_definition = pk1_wrt_deformation_gradient
  []
[]

[UserObjects]
  [stabilization_data]
    type = KokkosSCZMArithmeticStabilizationData
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
    strain = FINITE
    stabilization = weighted_traction
    stress_recovery = ${stress_recovery}
    stress = pk1_stress
    tangent = dpk1_d_grad_u
    volume_tangent = dpk1_d_grad_u
  []
[]

[Materials]
  [displacement_jump]
    type = KokkosSCZMComputeDisplacementJumpTotalLagrangian
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
  []
  [global_traction]
    type = KokkosSCZMComputeGlobalTractionTotalLagrangian
    boundary = 'Block1_Block2'
    sbm_distance_uo = distance
  []
[]
