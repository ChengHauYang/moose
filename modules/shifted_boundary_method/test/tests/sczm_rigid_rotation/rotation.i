# Frame indifference of the total-Lagrangian shifted cohesive zone under a large rigid rotation.
#
# A unit square is split by a straight interface through (0.5, 0.5) inclined 60 degrees to the x
# axis, which the Cartesian mesh does not fit; block 2 is `contrast` times stiffer than block 1.
# For t in [0, 1] the square is stretched by `load`: the left edge is held and the right edge pulled
# along x. For t in [1, 7] it is then rotated rigidly about the origin by 15 degrees per unit time,
# to 90 degrees, with both edges following x = R (X + u_0), where u_0 is the stretch at t = 1. The
# interior is free.
#
# A frame-indifferent formulation gives u = R (X + u_0) - X: the PK1 stress and the interface
# traction rotate with R, and the PK2 stress S = F^-1 P is unchanged. The postprocessors therefore
# report rotation invariants, the extremes of the PK2 components over all elements and the magnitude
# of the reaction on the right edge, which must stay at their values at t = 1. They do so to about
# 2e-11 relative, the level the nonlinear tolerance leaves. The interface is compliant, 10 E / h on
# the soft side with h = 0.1, and its normal and tangential stiffnesses differ, so an interface frame
# or a shift vector that did not rotate with the body would change the solution.

contrast = 100
E = 1e3
nu = 0.3
load = 1e-2
theta = '${fparse 60 * pi / 180}'

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 10
    ny = 10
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

[Physics/SolidMechanics/ShiftedCohesiveZone]
  [sczm]
    boundary = 'Block1_Block2'
    displacements = 'disp_x disp_y'
    sbm_distance_uo = distance
    strain = FINITE
    use_kokkos = true
    directional_correction = true
    stabilization = weighted_traction
    stress = pk1_stress
    tangent = dpk1_d_grad_u
    volume_tangent = dpk1_d_grad_u
    tangent_definition = pk1_wrt_deformation_gradient
  []
[]

[Functions]
  [true_interface]
    type = ParsedFunction
    expression = '(x-0.5)*sin(${theta}) - (y-0.5)*cos(${theta})'
  []
  [angle]
    type = ParsedFunction
    expression = 'if(t > 1, (t - 1) * pi / 12, 0)'
  []
  [stretch]
    type = ParsedFunction
    expression = 'min(t, 1) * ${load}'
  []
  # u = R (X + stretch x e_x) - X; on the left edge x = 0, so only the rotation is applied there
  [ux]
    type = ParsedFunction
    expression = 'cos(a) * (1 + s) * x - sin(a) * y - x'
    symbol_names = 'a s'
    symbol_values = 'angle stretch'
  []
  [uy]
    type = ParsedFunction
    expression = 'sin(a) * (1 + s) * x + cos(a) * y - y'
    symbol_names = 'a s'
    symbol_values = 'angle stretch'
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
    normal_stiffness = 1e5
    tangent_stiffness = 2e4
  []
  [sxx]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk2_stress
    property_name = sxx
    index_i = 0
    index_j = 0
  []
  [syy]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk2_stress
    property_name = syy
    index_i = 1
    index_j = 1
  []
  [sxy]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk2_stress
    property_name = sxy
    index_i = 0
    index_j = 1
  []
  [pxx]
    type = KokkosRankTwoCartesianComponent
    rank_two_tensor = pk1_stress
    property_name = pxx
    index_i = 0
    index_j = 0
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
  [edges_x]
    type = FunctionDirichletBC
    variable = disp_x
    boundary = 'left right'
    function = ux
  []
  [edges_y]
    type = FunctionDirichletBC
    variable = disp_y
    boundary = 'left right'
    function = uy
  []
[]

[Postprocessors]
  [sxx_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = sxx
    value_type = max
  []
  [sxx_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = sxx
    value_type = min
  []
  [syy_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = syy
    value_type = max
  []
  [syy_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = syy
    value_type = min
  []
  [sxy_max]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = sxy
    value_type = max
  []
  [sxy_min]
    type = KokkosElementExtremeMaterialProperty
    mat_prop = sxy
    value_type = min
  []
  # Reaction on the right edge, the integral of P N over the reference edge with N = e_x
  [reaction_x]
    type = KokkosSideIntegralMaterialProperty
    mat_prop = pxx
    boundary = right
    outputs = none
  []
  [reaction_y]
    type = KokkosSideIntegralMaterialProperty
    mat_prop = pyx
    boundary = right
    outputs = none
  []
  [reaction]
    type = ParsedPostprocessor
    expression = 'sqrt(reaction_x^2 + reaction_y^2)'
    pp_names = 'reaction_x reaction_y'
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
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  line_search = none
  # With the predictor the initial residual of a step is as small as 5e-3, while rounding with the
  # 1e5 modulus of the stiff block leaves a floor of about 1e-10, so the absolute tolerance, not the
  # relative one, ends most steps
  nl_rel_tol = 1e-12
  nl_abs_tol = 1e-9
  # 0.1 percent stretch steps, then 1.5 degree rotation steps. Prescribing a rotation step on the
  # edges alone would leave the interior at its previous position in the first Newton iterate and
  # distort the edge elements; extrapolating the previous step rotates the interior too. The first
  # rotation step extrapolates a stretch step instead, and Newton diverges there with 3 degree steps.
  dt = 0.1
  end_time = 7
  [Predictor]
    type = SimplePredictor
    scale = 1
  []
[]

[Outputs]
  # Every 15 degrees
  [csv]
    type = CSV
    time_step_interval = 10
  []
[]
