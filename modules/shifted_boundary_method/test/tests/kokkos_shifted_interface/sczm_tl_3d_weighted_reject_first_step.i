!include sczm_tl_3d_weighted_reject_step.i

# The preset boundary displacement enters the initial interface tangent. With one element
# between the loaded boundary and the interface, that tangent differs between the rejected
# full step and the first half-step retry.
[Mesh/gen]
  nx := 2
[]

[BCs/ux_left]
  preset := true
[]

[UserObjects/reject_step]
  expression := 'abs(current_time - 0.5) < 0.1 & dt > 0.4'
[]
