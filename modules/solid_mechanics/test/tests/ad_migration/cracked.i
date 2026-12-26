!include mechanics_base.i

[Variables/eta1/InitialCondition]
  function := '0.2 + 0.1*x + 0.05*y'
[]

[Kernels]
  [x]
    base_name := damaged
  []
  [y]
    base_name := damaged
  []
  [z]
    base_name := damaged
  []
  [damage]
    type = ADMaterialPropertyValue
    variable = eta1
    prop_name = dE_el/deta1
  []
[]

[Materials]
  [constants]
    type = ADGenericConstantMaterial
    prop_names = 'gc_prop l visco'
    prop_values = '1 0.1 1'
  []
  [damage]
    type = ADComputeCrackedStress
    c = eta1
    uncracked_base_name = elastic
    base_name = damaged
    use_current_history_variable = true
  []
[]
