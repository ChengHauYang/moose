# Merged after sczm_tl_3d_weighted_native.i (dt = 0.5), this input rejects the converged step that
# reaches t = 1 at the full time step once, so ConstantDT retries it at dt = 0.25 (t = 0.75) and
# then grows back to dt = 0.5. With num_steps = 4 the accepted steps match the time sequence
# 0.5, 0.75, 1.25, 1.75.

[Postprocessors]
  [current_time]
    type = TimePostprocessor
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [dt]
    type = TimestepSize
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[UserObjects]
  [reject_step]
    type = Terminator
    # The bounds separate t = 1 at dt = 0.5 from every accepted step
    expression = 'abs(current_time - 1) < 0.1 & dt > 0.4'
    fail_mode = SOFT
    execute_on = TIMESTEP_END
  []
[]
