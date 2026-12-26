!include lagrangian.i

[Materials]
  [flow]
    type = ADDerivativeParsedMaterial
    property_name = flow_stress
    expression = '0.2 + 2 * effective_plastic_strain'
    material_property_names = effective_plastic_strain
    additional_derivative_symbols = effective_plastic_strain
    derivative_order = 1
    compute = false
  []
  [stress]
    type := ADComputeSimoHughesJ2PlasticityStress
    flow_stress_material = flow
  []
[]
