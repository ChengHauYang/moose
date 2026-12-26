!include crystal.i

[Materials]
  [crystal]
    crystal_plasticity_models := 'twin slip'
  []
  [slip]
    total_twin_volume_fraction = twin_total_volume_fraction_twins
  []
  [twin]
    type = ADCrystalPlasticityTwinningKalidindiUpdate
    base_name = twin
    number_slip_systems = 12
    slip_sys_file_name = ../crystal_plasticity/twinning/fcc_input_twinning_systems.txt
    initial_twin_lattice_friction = 2
    twin_strain_rate_sensitivity_exponent = 0.5
    twin_reference_strain_rate = 0.0001
    stol = 1e-10
  []
[]
