# GeneralizedKelvinVoigtModel / ADGeneralizedKelvinVoigtModel

!syntax description /Materials/ADGeneralizedKelvinVoigtModel

## Description

`ADGeneralizedKelvinVoigtModel` is the AD variant of
[GeneralizedKelvinVoigtModel](GeneralizedKelvinVoigtModel.md). It describes the same serial
assembly of generalized Kelvin-Voigt units with constant spring moduli and dashpot viscosities, and
it requires the same [ADLinearViscoelasticityManager](ADLinearViscoelasticityManager.md) object to
update the internal time-stepping scheme.

The verified AD configurations are a total small strain approximation with
[ADComputeLinearViscoelasticStress](ADComputeLinearViscoelasticStress.md), and an incremental small
strain approximation with
[ADLinearViscoelasticStressUpdate](ADLinearViscoelasticStressUpdate.md) and
[ADComputeMultipleInelasticStress](ADComputeMultipleInelasticStress.md). Finite strain is not yet
verified on the AD path. Current solution-dependent properties remain AD; the converged internal
strains enter only through the old state.

!alert warning title=Unsupported driving eigenstrain
The `driving_eigenstrain` parameter is not supported by the AD variant. A current driving strain
evaluated only at `TIMESTEP_BEGIN` would lose the derivative contribution to the Jacobian, so the
material reports an input error instead of silently producing an incorrect Jacobian. Use the
non-AD `GeneralizedKelvinVoigtModel` for that configuration.

## Example Input File Syntax

!listing modules/solid_mechanics/test/tests/ad_migration/linear_viscoelasticity/ad_kelvin_voigt_small_strain.i block=Materials

!syntax parameters /Materials/ADGeneralizedKelvinVoigtModel

!syntax inputs /Materials/ADGeneralizedKelvinVoigtModel

!syntax children /Materials/ADGeneralizedKelvinVoigtModel
