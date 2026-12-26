!include crystal.i

[Variables/temperature]
  initial_condition = 2
[]

[Kernels/thermal]
  type = ADReaction
  variable = temperature
[]

[Materials]
  [crystal]
    eigenstrain_names = 'expansion voids'
  []
  [expansion]
    type = ADComputeCrystalPlasticityThermalEigenstrain
    temperature = temperature
    thermal_expansion_coefficients = '0.01 0.02 0.03'
    eigenstrain_name = expansion
    deformation_gradient_name = thermal_gradient
  []
  [voids]
    type = ADComputeCrystalPlasticityVolumetricEigenstrain
    eigenstrain_name = voids
    deformation_gradient_name = void_gradient
    mean_spherical_void_radius = radius
    spherical_void_number_density = density
  []
  [radius]
    type = ADGenericConstantMaterial
    prop_names = radius
    prop_values = 0.1
  []
  [density]
    type = ADParsedMaterial
    property_name = density
    coupled_variables = temperature
    expression = 'temperature + 1'
  []
[]
