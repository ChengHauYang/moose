# ADComputeLagrangianStrain

!syntax description /Materials/ADComputeLagrangianStrain

Use the same displacement variables and kinematics as [ComputeLagrangianStrain](ComputeLagrangianStrain.md).
Current deformation gradients, strain increments and eigenstrains carry derivatives. Old state
is fixed. The Rashid options use the local derivative of the existing increment calculation.

The QuasiStatic Physics selects the AD strain material and stress divergence kernels together.
Set `formulation = UPDATED` to switch from the total to the updated Lagrangian formulation.

!listing modules/solid_mechanics/test/tests/ad_migration/lagrangian.i block=Physics/SolidMechanics/QuasiStatic/all

!syntax parameters /Materials/ADComputeLagrangianStrain

!syntax inputs /Materials/ADComputeLagrangianStrain

!syntax children /Materials/ADComputeLagrangianStrain
