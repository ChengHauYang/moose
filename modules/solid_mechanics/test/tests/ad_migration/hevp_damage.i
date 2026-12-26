!include hevp.i

[Variables/damage]
  initial_condition = 0.2
[]

[Kernels/damage]
  type = ADMaterialPropertyValue
  variable = damage
  prop_name = dE_el/ddamage
[]

[Materials]
  [viscop]
    type := ADHyperElasticPhaseFieldIsoDamage
    c = damage
    use_current_history_variable = true
  []
  [constants]
    type = ADGenericConstantMaterial
    prop_names = 'gc_prop l'
    prop_values = '1 0.1'
  []
[]
