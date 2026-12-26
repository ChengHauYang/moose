# ADComputeLagrangianWrappedStress

!syntax description /Materials/ADComputeLagrangianWrappedStress

Set `input_stress` to the AD stress property from the constitutive model (default `stress`).
If the model already rotates the old stress, set `rotate_old_stress = true` to avoid applying
a second rotation.

!listing modules/solid_mechanics/test/tests/ad_migration/lagrangian_custom.i block=Materials

!syntax parameters /Materials/ADComputeLagrangianWrappedStress

!syntax inputs /Materials/ADComputeLagrangianWrappedStress

!syntax children /Materials/ADComputeLagrangianWrappedStress
