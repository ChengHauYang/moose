# ComputeLinearViscoelasticStress / ADComputeLinearViscoelasticStress

!syntax description /Materials/ADComputeLinearViscoelasticStress

## Description

`ADComputeLinearViscoelasticStress` is the AD variant of
[ComputeLinearViscoelasticStress](ComputeLinearViscoelasticStress.md). It uses a total small strain
approximation and computes the creep strain, elastic strain, and stress from the current mechanical
strain,

\begin{equation}
\sigma_{ij} = C_{ijkl} \left( \epsilon^{mech}_{kl} - \epsilon^{creep}_{kl} \right),
\end{equation}

with the apparent elasticity tensor, apparent creep strain, and their inverses provided by an AD
linear viscoelastic material such as [ADGeneralizedKelvinVoigtModel](ADGeneralizedKelvinVoigtModel.md)
or [ADGeneralizedMaxwellModel](ADGeneralizedMaxwellModel.md).

The apparent properties and the converged history are non-AD, so derivatives of the residual with
respect to the current displacement enter only through the AD mechanical strain. The current creep
strain resulting from the history update is stored as an AD material property.

## Example Input File Syntax

!listing modules/solid_mechanics/test/tests/ad_migration/linear_viscoelasticity/ad_kelvin_voigt_small_strain.i block=Materials

!syntax parameters /Materials/ADComputeLinearViscoelasticStress

!syntax inputs /Materials/ADComputeLinearViscoelasticStress

!syntax children /Materials/ADComputeLinearViscoelasticStress
