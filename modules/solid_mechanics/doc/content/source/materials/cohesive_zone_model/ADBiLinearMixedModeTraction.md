# ADBiLinearMixedModeTraction

!syntax description /Materials/ADBiLinearMixedModeTraction

Use this AD version of [BiLinearMixedModeTraction](BiLinearMixedModeTraction.md) with the AD displacement jump and global
traction materials. Set use_automatic_differentiation = true in the cohesive zone Action.
The BK and power-law criteria use the current separation unless lagged. Old damage and
lagged displacement jumps are fixed during each nonlinear solve.

!syntax parameters /Materials/ADBiLinearMixedModeTraction

!syntax inputs /Materials/ADBiLinearMixedModeTraction

!syntax children /Materials/ADBiLinearMixedModeTraction
