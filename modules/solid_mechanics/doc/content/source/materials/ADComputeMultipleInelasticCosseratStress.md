# ADComputeMultipleInelasticCosseratStress

!syntax description /Materials/ADComputeMultipleInelasticCosseratStress

Use ADComputeLayeredCosseratElasticityTensor for stiffness, flexural rigidity and compliance.
Use ADStressDivergenceTensors for force balance and again with base_name = couple for the
divergence of the couple stress in the rotation equations. Add ADMomentBalancing to each rotation
equation to include the skew part of the stress.

!syntax parameters /Materials/ADComputeMultipleInelasticCosseratStress

!syntax inputs /Materials/ADComputeMultipleInelasticCosseratStress

!syntax children /Materials/ADComputeMultipleInelasticCosseratStress
