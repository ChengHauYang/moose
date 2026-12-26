# ADStressFromTangent

!syntax description /Materials/ADStressFromTangent

Use a constitutive model that provides the consistent derivative of its stress with respect
to the small-strain increment. Supply its base name in model_base_name. Convert the AD strain
properties for that model with RankTwoTensorMaterialADConverter. The AD displacement kernels
consume the resulting stress. History remains in the constitutive model.

This adapter requires the strain increment to be the only solution-dependent input to stress.
An elastic or approximate tangent during plastic flow, nonlinear rotations or additional
temperature and field dependencies do not satisfy this contract.

!listing modules/solid_mechanics/test/tests/ad_migration/multi_surface.i block=Materials

## Abaqus UMAT

For an [AbaqusUMATStress](AbaqusUMATStress.md) material, use the same displacement variables
for the local and AD small-strain calculations. The UMAT must return the consistent mechanical
tangent in DDSDDE. This supplies displacement derivatives at fixed rotation, temperature and
external field values. It does not provide derivatives with respect to coupled fields.

!listing modules/solid_mechanics/test/tests/ad_migration/umat.i block=Materials

!syntax parameters /Materials/ADStressFromTangent

!syntax inputs /Materials/ADStressFromTangent

!syntax children /Materials/ADStressFromTangent
