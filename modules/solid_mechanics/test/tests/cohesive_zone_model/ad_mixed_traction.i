!include bilinear_mixed_jacobian.i

[Physics/SolidMechanics/CohesiveZone/czm_ik]
  use_automatic_differentiation = true
[]

[Materials]
  inactive = exponential
  [czm]
    type := ADBiLinearMixedModeTraction
  []
  [exponential]
    type = ADSalehaniIrani3DCTraction
    boundary = Block1_Block2
    normal_gap_at_maximum_normal_traction = 0.01
    tangential_gap_at_maximum_shear_traction = 0.01
    maximum_normal_traction = 10000
    maximum_shear_traction = 5000
  []
[]

[Preconditioning]
  [full]
    type = SMP
    full = true
  []
[]
