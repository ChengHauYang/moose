# ADComputeLagrangianCauchyCustomStress

!syntax description /Materials/ADComputeLagrangianCauchyCustomStress

Set `custom_cauchy_stress` to the AD rank-two tensor containing the Cauchy stress.
The updated Lagrangian kernel uses this stress directly. For total Lagrangian balance,
the material converts it to the first Piola-Kirchhoff stress using the AD deformation gradient.

!syntax parameters /Materials/ADComputeLagrangianCauchyCustomStress

!syntax inputs /Materials/ADComputeLagrangianCauchyCustomStress

!syntax children /Materials/ADComputeLagrangianCauchyCustomStress
