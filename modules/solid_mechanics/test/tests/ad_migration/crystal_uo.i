!include crystal.i

[UserObjects]
  [slip_rate_gss]
    type = ADCrystalPlasticitySlipRateGSS
    variable_size = 12
    slip_sys_file_name = ../crystal_plasticity/user_object_based/input_slip_sys.txt
    num_slip_sys_flowrate_props = 2
    flowprops = '1 4 0.001 0.5 5 8 0.001 0.5 9 12 0.001 0.5'
    uo_state_var_name = state_var_gss
  []
  [slip_resistance_gss]
    type = ADCrystalPlasticitySlipResistanceGSS
    variable_size = 12
    uo_state_var_name = state_var_gss
  []
  [state_var_gss]
    type = ADCrystalPlasticityStateVariable
    variable_size = 12
    groups = '0 4 8 12'
    group_values = '2.0 2.0 2.0'
    uo_state_var_evol_rate_comp_name = state_var_evol_rate_comp_gss
    scale_factor = 1.0
  []
  [state_var_evol_rate_comp_gss]
    type = ADCrystalPlasticityStateVarRateComponentGSS
    variable_size = 12
    hprops = '1.0 10.0 8.0 2.5'
    uo_slip_rate_name = slip_rate_gss
    uo_state_var_name = state_var_gss
  []
[]

[Materials]
  inactive := 'elasticity stress crystal slip angles'
  [crysp]
    type = ADFiniteStrainUObasedCP
    stol = 1e-10
    rtol = 1e-10
    abs_tol = 1e-12
    uo_slip_rates = 'slip_rate_gss'
    uo_slip_resistances = 'slip_resistance_gss'
    uo_state_vars = 'state_var_gss'
    uo_state_var_evol_rate_comps = 'state_var_evol_rate_comp_gss'
  []
[]

[Executioner]
  dt = 0.1
  dtmin = 0.1
[]
