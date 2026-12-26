!include viscoplastic.i

[UserObjects]
  [limit]
    type = SolidMechanicsHardeningConstant
    value = 1
  []
  [tensile]
    type = SolidMechanicsPlasticTensileMulti
    tensile_strength = limit
    yield_function_tolerance = 1e-10
    internal_constraint_tolerance = 1e-10
  []
[]

[Materials]
  inactive = 'viscoplasticity stress'
  [elasticity]
    type := ComputeIsotropicElasticityTensor
    base_name = local
  []
  [increments]
    type = RankTwoTensorMaterialADConverter
    ad_props_in = 'total_strain mechanical_strain strain_increment rotation_increment'
    reg_props_out = 'local_total_strain local_mechanical_strain local_strain_increment local_rotation_increment'
  []
  [local_model]
    type = ComputeMultiPlasticityStress
    base_name = local
    perform_finite_strain_rotations = false
    ep_plastic_tolerance = 1e-10
    plastic_models = tensile
  []
  [tangent]
    type = ADStressFromTangent
    model_base_name = local
  []
[]
