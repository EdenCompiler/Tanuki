#!/bin/sh
# CPU OpenGL fallback on Linux when Mesa software rendering is installed.
# Also force the CPU-dispatched particle backend.
set -eu
base=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LIBGL_ALWAYS_SOFTWARE=1
export LEAF_CPU_PARTICLES=1
if [ -x "$base/tanuki" ]; then
    cd "$base"
    exec ./tanuki "$@"
elif [ -x "$base/../dist/linux/tanuki" ]; then
    cd "$base/../dist/linux"
    exec ./tanuki "$@"
else
    cd "$base/.."
    exec sbcl --script run.lisp "$@"
fi
