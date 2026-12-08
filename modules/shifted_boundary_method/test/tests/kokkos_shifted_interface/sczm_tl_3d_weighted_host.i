# Merged after sczm_tl_3d_weighted_native.i, this input replaces the Kokkos shifted cohesive zone by
# the host one on the same Kokkos bulk. The host interface kernels and stabilization read the same
# St. Venant-Kirchhoff law from host Lagrangian materials, and the same linear traction law.

[Physics/SolidMechanics/ShiftedCohesiveZone/sczm]
  use_kokkos = false
  use_automatic_differentiation = false
  stress = interface_pk1_stress
  tangent = interface_pk1_jacobian
[]

[Materials]
  [interface_strain]
    type = ComputeLagrangianStrain
    displacements = 'ux uy uz'
    large_kinematics = true
    base_name = interface
  []
  [interface_elasticity]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 200
    poissons_ratio = 0.3
  []
  [interface_pk2]
    type = ComputeStVenantKirchhoffStress
    large_kinematics = true
    base_name = interface
  []
  [local_traction]
    type = PureElasticTractionSeparation
    displacements = 'ux uy uz'
  []
[]
