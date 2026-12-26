[Mesh]
  type = GeneratedMesh
  dim = 2
  xmin = 1
  xmax = 2
  displacements = 'ux uy'
[]

[GlobalParams]
  displacements = 'ux uy'
[]

[Variables]
  [strain_zz]
    initial_condition = 0.02
  []
  [ux]
  []
  [uy]
  []
[]

[ICs]
  [stretch]
    type = FunctionIC
    variable = ux
    function = '0.08*x + 0.03*x*y'
  []
  [shear]
    type = FunctionIC
    variable = uy
    function = '0.02*x - 0.05*y'
  []
[]

[Kernels]
  [x]
    type = ADTotalLagrangianStressDivergence
    component = 0
    variable = ux
  []
  [y]
    type = ADTotalLagrangianStressDivergence
    component = 1
    variable = uy
  []
  [normal]
    type = ADTotalLagrangianWeakPlaneStress
    variable = strain_zz
  []
[]

[Materials]
  [strain]
    type = ADComputeLagrangianWPSStrain
    large_kinematics = true
    out_of_plane_strain = strain_zz
  []
  [elasticity]
    type = ADComputeIsotropicElasticityTensor
    youngs_modulus = 20
    poissons_ratio = 0.25
  []
  [stress]
    type = ADComputeLagrangianLinearElasticStress
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  num_steps = 1
[]
