!include mechanics_base.i

[Materials]
  [prefactor]
    type = ADDerivativeParsedMaterial
    property_name = multiplier
    coupled_variables = 'eta1 eta2'
    expression = 'eta1 * eta2 + eta1^2'
    derivative_order = 2
  []
  [variable]
    type = ADComputeVariableEigenstrain
    args = 'eta1 eta2'
    base_name = elastic
    eigen_base = '0.1 0 0 0 0.2 0 0 0 0.1'
    prefactor = multiplier
    eigenstrain_name = expansion
  []
  [strain]
    eigenstrain_names = expansion
  []
[]
