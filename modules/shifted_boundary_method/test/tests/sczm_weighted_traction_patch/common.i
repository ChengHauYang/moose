# Patch test of the weighted traction stabilization on a total-Lagrangian shifted cohesive zone.
#
# A unit square is split by a straight interface through (0.5, 0.5) inclined 60 degrees to the x
# axis. The Cartesian mesh does not fit it: the blocks follow the zigzag surrogate interface, and
# block 2 is `contrast` times stiffer than block 1. Uniform tractions sigma . n on the outer edges
# load the square with one constant stress sigma, written in the interface frame (N, T) as
#
#   sigma = s_n N N + tau (N T + T N) + s_t T T,  s_t = nu / (1 - nu) s_n.
#
# This s_t gives zero plane-strain stretch along T on both sides for any Young's modulus, so the two
# blocks, whose strains differ by their moduli, still deform compatibly along the interface up to a
# rigid rotation. The exact solution is then affine on each block with the same stress sigma
# everywhere, and the interface carries the constant traction sigma N at a constant displacement
# jump. A consistent discretization reproduces it exactly whatever the side weights and beta,
# because the two bulk tractions agree and the Robin auxiliary jump equals the jump. The
# postprocessors therefore report the extremes of the PK1 stress over all elements, which must all
# equal sigma.
#
# The exact solution above is that of linear kinematics. Under finite strain the pinned corners
# resist the small rotation that dead loads require, which perturbs the stress by about 10 s / E
# relative to s. The load is therefore small, s / E = 1e-7 on the soft block. It cannot be much
# smaller: on the stiff block of a 1000 times contrast the strain is then 1e-10, and the
# Green-Lagrange strain (F^T F - I) / 2 keeps only about eps / 1e-10 = 2e-6 of its relative digits.
#
# Combined with action.i, which adds the cohesive zone through the ShiftedCohesiveZone action, or
# with arithmetic.i, which adds the same objects one by one with equal side weights.

contrast = 1
E = 1e3
nu = 0.3
s = 1e-4
s_n = ${s}
tau = '${fparse 0.25 * s}'
s_t = '${fparse nu / (1 - nu) * s}'
theta = '${fparse 60 * pi / 180}'
# Unit normal (sin, -cos) is the gradient of the level set below, and T = (cos, sin)
nx = '${fparse sin(theta)}'
ny = '${fparse -cos(theta)}'
tx = '${fparse cos(theta)}'
ty = '${fparse sin(theta)}'
sxx = '${fparse s_n * nx * nx + 2 * tau * nx * tx + s_t * tx * tx}'
syy = '${fparse s_n * ny * ny + 2 * tau * ny * ty + s_t * ty * ty}'
sxy = '${fparse s_n * nx * ny + tau * (nx * ty + ny * tx) + s_t * tx * ty}'
stress_recovery = none

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 8
    ny = 8
  []
  [subdomain_intercepted]
    type = SubdomainInterceptedGenerator
    input = gen
    subdomain_id_inside = 1
    subdomain_id_outside = 2
    lambda = 0.5
    is_domain_inside_surface = true
    signed_dist_function = '(x-0.5)*sin(${theta}) - (y-0.5)*cos(${theta})'
  []
  [break]
    type = BreakMeshByBlockGenerator
    input = subdomain_intercepted
    split_interface = true
  []
  # Two corners of the soft block remove the rigid-body modes of the pure traction problem
  [pin_origin]
    type = ExtraNodesetGenerator
    input = break
    coord = '0 0 0'
    new_boundary = pin_origin
  []
  [pin_top]
    type = ExtraNodesetGenerator
    input = pin_origin
    coord = '0 1 0'
    new_boundary = pin_top
  []
[]

[Variables]
  [disp_x]
  []
  [disp_y]
  []
[]

[Kernels]
  [stress_x]
    type = KokkosTotalLagrangianStressDivergence
    variable = disp_x
    component = 0
    displacements = 'disp_x disp_y'
    large_kinematics = true
  []
  [stress_y]
    type = KokkosTotalLagrangianStressDivergence
    variable = disp_y
    component = 1
    displacements = 'disp_x disp_y'
    large_kinematics = true
  []
[]

[UserObjects]
  [distance]
    type = BoundaryShortestDistanceToSurface
    surfaces = true_interface
    boundary = 'Block1_Block2'
    execute_on = INITIAL
    execution_order_group = -1
  []
[]

[Functions]
  [true_interface]
    type = ParsedFunction
    expression = '(x-0.5)*sin(${theta}) - (y-0.5)*cos(${theta})'
  []
[]

[Materials]
  [def_grad]
    type = KokkosComputeDeformationGradient
    displacements = 'disp_x disp_y'
  []
  [pk2_soft]
    type = KokkosComputeStVenantKirchhoffStress
    youngs_modulus = ${E}
    poissons_ratio = ${nu}
    block = 1
  []
  [pk2_stiff]
    type = KokkosComputeStVenantKirchhoffStress
    youngs_modulus = '${fparse contrast * E}'
    poissons_ratio = ${nu}
    block = 2
  []
  [pk1]
    type = KokkosComputeLagrangianStressCustomPK2
    displacements = 'disp_x disp_y'
    custom_pk2_stress = pk2_stress
    custom_pk2_jacobian = dpk2_dF
  []
  [local_traction]
    type = KokkosPureElasticTractionSeparation
    boundary = 'Block1_Block2'
    # Ten times the soft modulus per unit length, so the jump is about s / (10 E) = 1e-8
    normal_stiffness = 1e4
    tangent_stiffness = 8e3
  []
  [pxx]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk1_stress
    property_name = pxx
    index_i = 0
    index_j = 0
  []
  [pyy]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk1_stress
    property_name = pyy
    index_i = 1
    index_j = 1
  []
  [pxy]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk1_stress
    property_name = pxy
    index_i = 0
    index_j = 1
  []
  [pyx]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk1_stress
    property_name = pyx
    index_i = 1
    index_j = 0
  []
[]

[BCs]
  [pin_x]
    type = DirichletBC
    variable = disp_x
    boundary = 'pin_origin pin_top'
    value = 0
  []
  [pin_y]
    type = DirichletBC
    variable = disp_y
    boundary = pin_origin
    value = 0
  []
  # sigma . n on each edge of the square
  [left_x]
    type = NeumannBC
    variable = disp_x
    boundary = left
    value = '${fparse -sxx}'
  []
  [left_y]
    type = NeumannBC
    variable = disp_y
    boundary = left
    value = '${fparse -sxy}'
  []
  [right_x]
    type = NeumannBC
    variable = disp_x
    boundary = right
    value = ${sxx}
  []
  [right_y]
    type = NeumannBC
    variable = disp_y
    boundary = right
    value = ${sxy}
  []
  [bottom_x]
    type = NeumannBC
    variable = disp_x
    boundary = bottom
    value = '${fparse -sxy}'
  []
  [bottom_y]
    type = NeumannBC
    variable = disp_y
    boundary = bottom
    value = '${fparse -syy}'
  []
  [top_x]
    type = NeumannBC
    variable = disp_x
    boundary = top
    value = ${sxy}
  []
  [top_y]
    type = NeumannBC
    variable = disp_y
    boundary = top
    value = ${syy}
  []
[]

[Postprocessors]
  [pxx_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pxx
    value_type = max
  []
  [pxx_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pxx
    value_type = min
  []
  [pyy_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pyy
    value_type = max
  []
  [pyy_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pyy
    value_type = min
  []
  [pxy_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pxy
    value_type = max
  []
  [pxy_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pxy
    value_type = min
  []
  [pyx_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pyx
    value_type = max
  []
  [pyx_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = pyx
    value_type = min
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  line_search = none
  # The initial residual is about 5e-5. Rounding sets a floor of about 1e-13 on one material and
  # 1e-10 with the 1e6 modulus of a 1000 times contrast, so the absolute tolerance sits above both
  # floors and Newton stops after one or two iterations
  nl_rel_tol = 1e-10
  nl_abs_tol = 1e-9
[]

[Outputs]
  csv = true
[]
