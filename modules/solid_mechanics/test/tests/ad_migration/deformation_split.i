!include lagrangian.i

[Materials]
  [split]
    type = ADComputeVolumetricDeformGrad
    pre_deform_grad_name = deformation_gradient
    volumetric_deform_grad_name = volumetric
    post_deform_grad_name = adjusted
  []
  [elastic]
    type = ADComputeDeformGradBasedStress
    deform_grad_name = adjusted
    elasticity_tensor_name = elasticity_tensor
    stress_name = uncorrected
    jacobian_name = local_tangent
  []
  [correct]
    type = ADVolumeDeformGradCorrectedStress
    pre_stress_name = uncorrected
    deform_grad_name = volumetric
    stress_name = corrected
  []
  [stress]
    type := ADComputeLagrangianCauchyCustomStress
    custom_cauchy_stress = corrected
  []
[]
