# ADMultiParameterPlasticityStressUpdate

!syntax description /Materials/ADMultiParameterPlasticityStressUpdate

Set `model` to a capped Drucker-Prager, Mohr-Coulomb, weak-plane or tensile stress update.
Use the adapter in the `inelastic_models` list of `ADComputeMultipleInelasticStress`. The existing
return map owns the history and supplies its consistent tangent. The adapter applies that tangent
to the strain derivatives and uses the compliance to recover the elastic and plastic increments.

Use fixed elasticity and incremental small strain. For layered Cosserat media, supply the
`compliance_tensor` property. Derivatives of the individual internal state variables are unavailable.
The stress derivative is as accurate as the local tangent on the active yield surface.

!listing modules/solid_mechanics/test/tests/ad_migration/capped.i block=Materials

!syntax parameters /Materials/ADMultiParameterPlasticityStressUpdate

!syntax inputs /Materials/ADMultiParameterPlasticityStressUpdate

!syntax children /Materials/ADMultiParameterPlasticityStressUpdate
