!include multiphase_stress.i

[Materials]
  inactive = 'mixed weight_a'
  [two_phase]
    type = ADTwoPhaseStressMaterial
    base_A = elastic
    base_B = phase_b
    base_name = mixed
    h = h_b
  []
[]
