# LinearViscoelasticStressUpdate / ADLinearViscoelasticStressUpdate

!syntax description /Materials/ADLinearViscoelasticStressUpdate

## Description

`ADLinearViscoelasticStressUpdate` is the AD variant of
[LinearViscoelasticStressUpdate](LinearViscoelasticStressUpdate.md). It computes the inelastic creep
strain increment for an AD linear viscoelastic material such as
[ADGeneralizedKelvinVoigtModel](ADGeneralizedKelvinVoigtModel.md) or
[ADGeneralizedMaxwellModel](ADGeneralizedMaxwellModel.md), and is used with
[ADComputeMultipleInelasticStress](ADComputeMultipleInelasticStress.md) and an incremental
small-strain material such as [ADComputeIncrementalStrain](ADComputeIncrementalStrain.md).

The apparent properties are computed at `TIMESTEP_BEGIN` and are non-AD, while the current creep
strain increment and the stress update are AD. Derivatives of the residual therefore follow the
current strain increment, and the converged creep strain enters only through the old state.

The incremental small-strain configuration is verified by the focused AD migration tests. Finite
strain is not yet verified on the AD path.

## Example Input File Syntax

!listing modules/solid_mechanics/test/tests/ad_migration/linear_viscoelasticity/ad_kelvin_voigt_incremental_jacobian.i block=Materials

!syntax parameters /Materials/ADLinearViscoelasticStressUpdate

!syntax inputs /Materials/ADLinearViscoelasticStressUpdate

!syntax children /Materials/ADLinearViscoelasticStressUpdate
