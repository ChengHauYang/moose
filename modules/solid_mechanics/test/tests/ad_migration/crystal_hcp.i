!include crystal.i

# Use kK so the temperature and displacement perturbations are on comparable scales.
[Variables/temperature]
  initial_condition = 0.3
[]

[Kernels/thermal]
  type = ADReaction
  variable = temperature
[]

[ICs]
  [stretch]
    function := '0.001*x + 0.0002*x*y'
  []
  [shear]
    function := '0.0002*x - 0.0005*y'
  []
[]

[Materials]
  inactive := 'elasticity stress slip'
  [crystal_elasticity]
    C_ijkl := '1.622e5 9.18e4 6.88e4 1.622e5 6.88e4 1.805e5 4.67e4 4.67e4 4.67e4'
    euler_angle_1 = 120
    euler_angle_2 = 125.264
    euler_angle_3 = 45
  []
  [crystal]
    crystal_plasticity_models := trial_xtalpl
  []
  [trial_xtalpl]
    type = ADCrystalPlasticityHCPDislocationSlipBeyerleinUpdate
    number_slip_systems = 3
    slip_sys_file_name = ../crystal_plasticity/hcp_single_crystal/hcp_basal_slip_sys.txt
    unit_cell_dimension = '2.934e-7 2.934e-7 4.657e-7'
    temperature = temperature
    Boltzman_constant = 1.38065e-17
    initial_forest_dislocation_density = 15.0e5
    initial_substructure_density = 1.0e3
    slip_system_modes = 1
    number_slip_systems_per_mode = '3'
    lattice_friction_per_mode = '98'
    effective_shear_modulus_per_mode = '4.7e4'
    burgers_vector_per_mode = '2.934e-7'
    slip_generation_coefficient_per_mode = '5.7e6'
    normalized_slip_activiation_energy_per_mode = '0.002'
    slip_energy_proportionality_factor_per_mode = '700'
    substructure_rate_coefficient_per_mode = '355'
    applied_strain_rate = 0.001
    gamma_o = 1.0e-3
    Hall_Petch_like_constant_per_mode = '0.2'
    grain_size = 20.0e-3
    strain_rate_sensitivity_exponent = 0.5
    stol = 1e-8
  []
[]

[Kernels/reference]
  type = ADBodyForce
  variable = temperature
  value = 0.3
[]

[BCs]
  [left]
    type = ADDirichletBC
    variable = ux
    boundary = left
    value = 0
  []
  [bottom]
    type = ADDirichletBC
    variable = uy
    boundary = bottom
    value = 0
  []
  [top]
    type = ADDirichletBC
    variable = uy
    boundary = top
    value = -0.0005
  []
[]

[Executioner]
  dt = 0.0001
  dtmin = 0.0001
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
