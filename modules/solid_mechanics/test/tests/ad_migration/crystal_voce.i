!include crystal_uo.i

[UserObjects]
  inactive = state_var_evol_rate_comp_gss
  [state_var_gss]
    uo_state_var_evol_rate_comp_name := voce
  []
  [voce]
    type = ADCrystalPlasticityStateVarRateComponentVoce
    variable_size = 12
    crystal_lattice_type = FCC
    groups = '0 12'
    h0_group_values = 10
    tau0_group_values = 2
    tauSat_group_values = 8
    hardeningExponent_group_values = 2
    selfHardening_group_values = 1
    coplanarHardening_group_values = 1
    GroupGroup_Hardening_group_values = 1.4
    uo_slip_rate_name = slip_rate_gss
    uo_state_var_name = state_var_gss
  []
[]

[Materials/crysp]
  uo_state_var_evol_rate_comps := voce
[]
