#!/usr/bin/env bash
# Builds the programs for the Linux package, and their tests, with the libraries of get_libraries.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
libs="$root/build/linux-package/libs"
own="$root/build/linux-package/own"
"$root/packaging/linux/get_libraries.sh"

export PATH="$libs/bin:$PATH" LC_ALL=C.UTF-8
# GCC 16 warns about more than the compilers of build_and_test.sh, and about code in Spark3D's modules, which stay unchanged.
warnings='-Wno-error=stringop-overflow -Wno-error=maybe-uninitialized -Wno-error=array-bounds -Wno-error=dangling-reference -Wno-error=dangling-pointer -Wno-error=free-nonheap-object -Wno-error=restrict'
# -ldl and -lanl: in glibc 2.28, these are not yet in the main library.
cmake -S "$root" -B "$root/build/linux-package/programs" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_C_COMPILER=$libs/bin/x86_64-conda-linux-gnu-gcc" "-DCMAKE_CXX_COMPILER=$libs/bin/x86_64-conda-linux-gnu-g++" \
    "-DCMAKE_PREFIX_PATH=$own;$libs" "-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=$root/packaging/linux/find_libraries.cmake" \
    "-DCMAKE_CXX_FLAGS=$warnings" "-DCMAKE_CXX_STANDARD_LIBRARIES=-ldl -lanl" \
    "-DCMAKE_EXE_LINKER_FLAGS=-Wl,-rpath-link,$own/lib:$libs/lib" "-DCMAKE_BUILD_RPATH=$own/lib;$libs/lib"
cmake --build "$root/build/linux-package/programs" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}" -- -k 0
