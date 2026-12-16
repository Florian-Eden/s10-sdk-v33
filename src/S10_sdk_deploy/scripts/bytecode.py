"""Compile live ROS Python sources while the native libraries are built."""
from importlib.util import cache_from_source
from pathlib import Path
import py_compile
import sys

src, build, install = map(Path, sys.argv[1:])
for path in sorted(src.rglob('*.py')):
    rel = path.relative_to(src)
    py_compile.compile(str(path), cache_from_source(str(build / rel)),
                       dfile=str(install / rel), doraise=True)
