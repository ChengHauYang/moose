# ADComputeLagrangianObjectiveCustomStress

!syntax description /Materials/ADComputeLagrangianObjectiveCustomStress

Set `custom_small_stress` to an AD rank-two tensor computed by the small-strain model.
For large kinematics the material uses the change from the previous stress and applies the
selected `objective_rate` to recover the Cauchy stress.

!syntax parameters /Materials/ADComputeLagrangianObjectiveCustomStress

!syntax inputs /Materials/ADComputeLagrangianObjectiveCustomStress

!syntax children /Materials/ADComputeLagrangianObjectiveCustomStress
