!include sum_tensor_increments.i

[Materials]
  inactive = 'prefactor2 eigenstrain2'
  [prefactor1]
    type := ADDerivativeParsedMaterial
    derivative_order = 2
  []
  [eigenstrain1]
    type := ADComputeVariableEigenstrain
    args = eta1
  []
  [thermal]
    type = ADThermalFractureIntegral
    temperature = eta1
    eigenstrain_names = increment1
  []
  [sum_tensor]
    coupled_tensor_increment_names := total_deigenstrain_dT
  []
[]
