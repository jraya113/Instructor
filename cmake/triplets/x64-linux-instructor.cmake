# Linux x64 with shared libraries, because Qt loads plugins and LGPL libraries must stay replaceable.
# Release only: debug builds of Spark Assembler link the same libraries, which share one ABI on Linux.

set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE dynamic)

set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_BUILD_TYPE release)
set(VCPKG_FIXUP_ELF_RPATH ON)
