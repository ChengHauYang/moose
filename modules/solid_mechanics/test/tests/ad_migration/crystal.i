!include lagrangian.i

[Materials]
  inactive = 'elasticity stress'
  [crystal_elasticity]
    type = ADComputeElasticityTensorCP
    C_ijkl = '24 8 8 24 8 24 8 8 8'
    fill_method = symmetric9
  []
  [crystal]
    type = ADComputeMultipleCrystalPlasticityStress
    crystal_plasticity_models = slip
    rtol = 1e-10
    abs_tol = 1e-12
  []
  [slip]
    type = ADCrystalPlasticityKalidindiUpdate
    number_slip_systems = 12
    slip_sys_file_name = ../crystal_plasticity/stress_update_material_based/input_slip_sys.txt
    xm = 0.5
    gss_initial = 2
    h = 10
    t_sat = 8
    stol = 1e-10
  []
  [angles]
    type = ADComputeUpdatedEulerAngle
  []
  [wrapped]
    type = ADComputeLagrangianWrappedStress
    rotate_old_stress = true
  []
[]
