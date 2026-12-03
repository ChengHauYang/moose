# Weighted traction shifted cohesive zone of common.i, added through the ShiftedCohesiveZone action

[Physics/SolidMechanics/ShiftedCohesiveZone]
  [sczm]
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
    strain = FINITE
    use_kokkos = true
    directional_correction = true
    stabilization = weighted_traction
    stress_recovery = ${stress_recovery}
    stress = pk1_stress
    tangent = dpk1_d_grad_u
    volume_tangent = dpk1_d_grad_u
    tangent_definition = pk1_wrt_deformation_gradient
  []
[]
