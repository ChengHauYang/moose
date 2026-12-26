!include mechanics_base.i

[Kernels/potential]
  type = ADMaterialPropertyValue
  variable = eta2
  prop_name = potential
[]

[Materials]
  [reference]
    type = ADGenericConstantRankTwoTensor
    tensor_name = reference_stress
    tensor_values = '2 1 3'
  []
  [direction]
    type = ADComputeEigenstrain
    eigen_base = '1 0 0 0 0 0 0 0 0'
    prefactor = scale
    eigenstrain_name = direction
  []
  [prefactor]
    type = ADDerivativeParsedMaterial
    property_name = scale
    coupled_variables = eta1
    expression = 'eta1^2'
    derivative_order = 1
  []
  [chemical_potential]
    type = ADStressBasedChemicalPotential
    property_name = potential
    stress_name = reference_stress
    direction_tensor_name = direction
    prefactor_name = scale
    c = eta1
  []
[]
