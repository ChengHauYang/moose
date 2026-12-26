!include sum_tensor_increments.i

[Materials]
  inactive = eigenstrain2
  [flux]
    type = ADFluxBasedStrainIncrement
    xflux = eta1
    yflux = eta2
    zflux = disp_x
    gb = disp_y
    property_name = flux_increment
  []
  [relaxation]
    type = ADGBRelaxationStrainIncrement
    prefactor_name = prefactor2
    gb_normal_name = increment1
    property_name = relaxation_increment
  []
  [sum_tensor]
    coupled_tensor_increment_names := 'flux_increment relaxation_increment'
  []
[]
