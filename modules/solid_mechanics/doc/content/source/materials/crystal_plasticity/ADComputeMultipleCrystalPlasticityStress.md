# ADComputeMultipleCrystalPlasticityStress

!syntax description /Materials/ADComputeMultipleCrystalPlasticityStress

List the slip and twinning updates in `crystal_plasticity_models`. The reference crystal
orientation is prescribed. The current deformation and evolving slip state carry derivatives
through the local iterations. With Lagrangian kernels, wrap the stress with
[ADComputeLagrangianWrappedStress](ADComputeLagrangianWrappedStress.md) and set
`rotate_old_stress = true` because the crystal model returns the Cauchy stress.

!listing modules/solid_mechanics/test/tests/ad_migration/crystal.i block=Materials

!syntax parameters /Materials/ADComputeMultipleCrystalPlasticityStress

!syntax inputs /Materials/ADComputeMultipleCrystalPlasticityStress

!syntax children /Materials/ADComputeMultipleCrystalPlasticityStress
