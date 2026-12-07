# Merged after sczm_tl_fbar_host.i or sczm_tl_fbar_kokkos.i, this input adds a shifted cohesive-zone
# interface kernel directly, bypassing the action, so that its volumetric_locking_correction keeps
# its default of false on the F-bar bulk.

direct_type = SCZMInterfaceKernelTotalLagrangian

[InterfaceKernels]
  [direct_x]
    type = ${direct_type}
    variable = ux
    neighbor_var = ux
    component = 0
    boundary = 'Block0_Block1'
    displacements = 'ux uy uz'
    sbm_distance_uo = distance
    directional_correction = true
    stress = interface_pk1
    tangent = interface_pk1_dU
    tangent_definition = pk1_wrt_deformation_gradient
  []
[]
