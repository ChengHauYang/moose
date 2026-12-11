# Checkpoint

!syntax description /Outputs/Checkpoint

## Overview

The Checkpoint output object is designed to perform
[restart and recovery](restart_recover.md optional=True) of simulations. The output files
created contain a complete snapshot of the simulation. These files are required to perform
restart or recovery operations with a MOOSE-base application.

Meshes with constraint rows or nondefault element mappings also write a mesh supplement next
to the checkpoint mesh file. It preserves the constraints and mapping information needed to
recover the same discretization, including rational IGA bases. Replicated meshes use one
supplement; distributed meshes use one per rank. Keep these files with the rest of the checkpoint.

New checkpoints record the required supplement sizes in the existing mesh metadata and
include a supplement format version. Missing, truncated, or unsupported supplements cause
recovery to fail on all ranks before further mesh communication. Keep the mesh metadata
with the checkpoint as well. Ordinary meshes do not require supplement files.

Older checkpoints without this metadata remain readable, but cannot identify a missing
supplement if every copy has been lost. Such incomplete IGA checkpoints must not be used.
Supplements use the native binary types of the application and are not a portable mesh format.

## Example Input Syntax

The simplest method for enabling checkpoint files is to use the short-cut syntax
(see [syntax/Outputs/index.md]) as follows. This will write checkpoint files at every timestep, but only
keep the most recent two sets of files to avoid excessive data storage.

```text
[Outputs]
  checkpoint = true
[]
```

To change the interval, the number of stored files, or any of the other parameters for the
Checkpoint object it is required to create a sub-block.

!listing checkpoint_interval.i block=Outputs


!syntax parameters /Outputs/Checkpoint

!syntax inputs /Outputs/Checkpoint

!syntax children /Outputs/Checkpoint
