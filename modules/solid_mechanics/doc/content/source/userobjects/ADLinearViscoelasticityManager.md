# LinearViscoelasticityManager / ADLinearViscoelasticityManager

!syntax description /UserObjects/ADLinearViscoelasticityManager

## Description

`ADLinearViscoelasticityManager` is the AD variant of
[LinearViscoelasticityManager](LinearViscoelasticityManager.md). At the beginning of each time
step it updates the internal time-stepping scheme of an AD linear viscoelastic material such as
[ADGeneralizedKelvinVoigtModel](ADGeneralizedKelvinVoigtModel.md) or
[ADGeneralizedMaxwellModel](ADGeneralizedMaxwellModel.md). The `viscoelastic_model` parameter must
name an AD linear viscoelastic material.

The manager reads the stress, creep strain, and elastic strain properties to establish ordering
with their producers. The apparent properties it updates are non-AD, while the current stress and
creep strain remain AD.

## Example Input File Syntax

!listing modules/solid_mechanics/test/tests/ad_migration/linear_viscoelasticity/ad_kelvin_voigt_small_strain.i block=UserObjects

!syntax parameters /UserObjects/ADLinearViscoelasticityManager

!syntax inputs /UserObjects/ADLinearViscoelasticityManager

!syntax children /UserObjects/ADLinearViscoelasticityManager
