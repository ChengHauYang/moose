!include mechanics_base.i

[Variables/eta1/InitialCondition]
  function := '0.2 + 0.1*x + 0.05*y'
[]

[Kernels/damage]
  type = ADMaterialPropertyValue
  variable = eta1
  prop_name = delastic_energy/deta1
[]

[Materials]
  [constants]
    type = ADGenericConstantMaterial
    prop_names = 'gc_prop l visco'
    prop_values = '1 0.1 1'
  []
  [degradation]
    type = ADDerivativeParsedMaterial
    property_name = degradation
    coupled_variables = eta1
    expression = '(1-eta1)^2'
    derivative_order = 2
  []
  [stress]
    type := ADComputeLinearElasticPFFractureStress
    c = eta1
    use_current_history_variable = true
  []
[]
