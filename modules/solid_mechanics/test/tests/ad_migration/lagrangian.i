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

[Physics/SolidMechanics/QuasiStatic/all]
  new_system = true
  formulation = TOTAL
  strain = FINITE
  use_automatic_differentiation = true
[]

[Materials]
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
