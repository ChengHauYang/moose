!include viscoplastic.i

[Materials]
  inactive = 'elasticity viscoplasticity stress'
  [local_strain]
    type = ComputeIncrementalStrain
    base_name = local
  []
  [umat]
    type = AbaqusUMATStress
    base_name = local
    constant_properties = '1000 0.3'
    plugin = '../../plugins/elastic'
    num_state_vars = 0
    use_one_based_indexing = true
  []
  [tangent]
    type = ADStressFromTangent
    model_base_name = local
  []
[]
