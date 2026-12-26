# ADLinearElasticTruss

!syntax description /Materials/ADLinearElasticTruss

## Description

`ADLinearElasticTruss` computes the elastic stretch and axial stress of a two-node truss while preserving derivatives with respect to the current displacement degrees of freedom at both nodes. Use it with `ADStressDivergenceTensorsTruss` to assemble the AD elastic truss residual.

The supported configuration is a displacement-driven linear elastic truss. Derivatives with respect to coupled temperature, Young's modulus, and cross-sectional area variables are preserved through the material-to-residual chain.

!syntax parameters /Materials/ADLinearElasticTruss

!syntax inputs /Materials/ADLinearElasticTruss

!syntax children /Materials/ADLinearElasticTruss
