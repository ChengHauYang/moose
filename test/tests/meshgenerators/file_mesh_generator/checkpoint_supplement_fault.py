# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
# Licensed under LGPL 2.1, please see LICENSE for details

"""Corrupt a private copy of a checkpoint while retaining its mesh metadata."""

import shutil
import struct
import sys
from pathlib import Path

mode = sys.argv[1]
source = Path("supplement_source_cp")
if mode == "clean":
    if source.exists():
        shutil.rmtree(source)
    sys.exit(0)
target = Path("supplement_" + mode + "_cp")
if target.exists():
    shutil.rmtree(target)
shutil.copytree(source, target)
files = sorted(target.glob("0001-mesh.cpa.gz.supplement*"))
assert files, "The source checkpoint must contain mesh supplements"
if mode == "missing_all":
    for path in files:
        path.unlink()
elif mode == "missing_rank":
    files[-1].unlink()
elif mode == "truncated":
    data = files[-1].read_bytes()
    files[-1].write_bytes(data[:-1])
elif mode == "version":
    data = files[-1].read_bytes()
    files[-1].write_bytes(b"invalid!" + data[8:])
elif mode == "constraint":
    data = files[-1].read_bytes()
    # The final entry is a native Real constraint coefficient; retain the file size.
    invalid = struct.pack("d", float("nan"))
    files[-1].write_bytes(data[: -len(invalid)] + invalid)
else:
    raise ValueError(mode)
