#
# Truss in two dimensional space
#
# The truss is made of five equilateral triangles supported at each end.
# The truss starts at (0,0).  At (1,0), there is a point load of 25.
# The reactions are therefore
#  Ryleft  = 2/3 * 25 = 16.7
#  Ryright = 1/3 * 25 = 8.33
# The area of each member is 0.8.
# Statics gives the stress in each member.  For example, for element 6 (from
#   (0,0) to (1/2,sqrt(3)/2)), the force is
#   f = 2/3 * 25 * 2/sqrt(3) = 100/3/sqrt(3) (compressive)
#   and the stress is
#   s = -100/3/sqrt(3)/0.8 = -24.06
#

[Mesh]
  type = FileMesh
  file = truss_2d.e
  displacements = 'disp_x disp_y'
[]

[Variables]
  [disp_x]
    order = FIRST
    family = LAGRANGE
  []
  [disp_y]
    order = FIRST
    family = LAGRANGE
  []
  [youngs_modulus]
    order = FIRST
    family = LAGRANGE
    initial_condition = 100
  []
  [temperature]
    order = FIRST
    family = LAGRANGE
    initial_condition = 300
  []
  [area]
    order = FIRST
    family = LAGRANGE
    initial_condition = 0.8
  []
[]

[AuxVariables]
  [axial_stress]
    order = CONSTANT
    family = MONOMIAL
  []
  [e_over_l]
    order = CONSTANT
    family = MONOMIAL
  []
  [react_x]
    order = FIRST
    family = LAGRANGE
  []
  [react_y]
    order = FIRST
    family = LAGRANGE
  []
  [react_z]
    order = FIRST
    family = LAGRANGE
  []
[]

[Functions]
  [x2]
    type = PiecewiseLinear
    x = '0  1 2 3'
    y = '0 .5 1 1'
  []
  [y2]
    type = PiecewiseLinear
    x = '0 1  2 3'
    y = '0 0 .5 1'
  []
[]

[BCs]
  [fixx1]
    type = DirichletBC
    variable = disp_x
    boundary = 1
    value = 0
  []
  [fixy1]
    type = DirichletBC
    variable = disp_y
    boundary = 1
    value = 0
  []

  [fixy4]
    type = DirichletBC
    variable = disp_y
    boundary = 4
    value = 0
  []
[]

[DiracKernels]
  [pull]
    type = ConstantPointSource
    value = -25
    point = '1 0 0'
    variable = disp_y
  []
[]

[Preconditioning]
  [SMP]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient

  solve_type = NEWTON


  nl_max_its = 15
  nl_rel_tol = 1e-8
  nl_abs_tol = 1e-10

  dt = 1
  num_steps = 1
  end_time = 1
[]

[Kernels]
  [youngs_modulus]
    type = TimeDerivative
    variable = youngs_modulus
  []
  [temperature]
    type = TimeDerivative
    variable = temperature
  []
  [area]
    type = TimeDerivative
    variable = area
  []
  [solid_x]
    type = ADStressDivergenceTensorsTruss
    block = 1
    displacements = 'disp_x disp_y'
    component = 0
    variable = disp_x
    area = area
  []
  [solid_y]
    type = ADStressDivergenceTensorsTruss
    block = 1
    displacements = 'disp_x disp_y'
    component = 1
    variable = disp_y
    area = area
  []
[]

[Materials]
  [linelast]
    type = ADLinearElasticTruss
    block = 1
    youngs_modulus = youngs_modulus
    temperature = temperature
    thermal_expansion_coeff = 1e-5
    temperature_ref = 273
    displacements = 'disp_x disp_y'
  []
[]

[Outputs]
  exodus = true
[]
