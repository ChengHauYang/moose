# ADComputeSimoHughesJ2PlasticityStress

!syntax description /Materials/ADComputeSimoHughesJ2PlasticityStress

Use an AD isotropic elasticity tensor and an ADDerivativeParsedMaterial with compute = false for
flow_stress. The local Newton solve uses the first derivative with respect to effective_plastic_strain.
The AD stress retains the dependence of the plastic increment on the trial deformation.

!syntax parameters /Materials/ADComputeSimoHughesJ2PlasticityStress

!syntax inputs /Materials/ADComputeSimoHughesJ2PlasticityStress

!syntax children /Materials/ADComputeSimoHughesJ2PlasticityStress
