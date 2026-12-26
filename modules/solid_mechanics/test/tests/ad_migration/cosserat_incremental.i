!include cosserat_moment_balancing.i

[Materials]
  inactive = 'strain stress elasticity_tensor'
  [elasticity_tensor]
    type := ADComputeCosseratElasticityTensor
  []
  [layered]
    type = ADComputeLayeredCosseratElasticityTensor
    young = 12
    poisson = 0.25
    layer_thickness = 0.5
    joint_normal_stiffness = 4
    joint_shear_stiffness = 2
  []
  [incremental]
    type = ADComputeCosseratIncrementalSmallStrain
  []
  [update]
    type = ADComputeMultipleInelasticCosseratStress
    perform_finite_strain_rotations = false
    inelastic_models = ''
  []
[]

[Kernels]
  [couple_x]
    type = ADStressDivergenceTensors
    variable = wc_x
    component = 0
    base_name = couple
  []
  [couple_y]
    type = ADStressDivergenceTensors
    variable = wc_y
    component = 1
    base_name = couple
  []
  [couple_z]
    type = ADStressDivergenceTensors
    variable = wc_z
    component = 2
    base_name = couple
  []
[]
