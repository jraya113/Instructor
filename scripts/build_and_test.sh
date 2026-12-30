#!/usr/bin/env bash
# Builds Instructor on Linux and runs all tests.
#   scripts/build_and_test.sh [linux-gcc-release|linux-clang-release]
set -euo pipefail

preset="${1:-linux-gcc-release}"
export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
if [[ ! -x "$VCPKG_ROOT/vcpkg" ]]; then
    echo "vcpkg is not in $VCPKG_ROOT. See docs/toolchain.md." >&2
    exit 1
fi

cd "$(dirname "$0")/.."
cmake --preset "$preset"
cmake --build --preset "$preset" -- -k 0 # Lists the errors of all files at once
ctest --preset "$preset" --parallel 8
echo "== All done. The apps are in build/$preset/bin"
