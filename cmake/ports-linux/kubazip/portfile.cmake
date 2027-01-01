# Thin vcpkg overlay wrapper for kubazip, the zip library of Assimp, only for Linux: delegates directly to
# vcpkg's stock portfile (zero copied upstream source, zero copied patches).
#
# Kubazip and libzip both have a function zip_close. On Linux, all shared libraries of a program share one
# table of names, so lib3mf opened an archive with libzip and closed it with kubazip, which destroyed memory.
# Here kubazip becomes a part of Assimp, and its names stay hidden in there. Windows looks up every function
# in the library that it belongs to, and needs nothing of this.
set(VCPKG_LIBRARY_LINKAGE static)
list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS -DCMAKE_C_VISIBILITY_PRESET=hidden -DCMAKE_POSITION_INDEPENDENT_CODE=ON)

if(NOT EXISTS "${VCPKG_ROOT_DIR}/ports/kubazip/portfile.cmake")
    message(FATAL_ERROR
        "This overlay needs a full vcpkg checkout, but ${VCPKG_ROOT_DIR} has no ports folder. "
        "Point VCPKG_ROOT at a clone of https://github.com/microsoft/vcpkg at the builtin-baseline in vcpkg.json.")
endif()
set(CURRENT_PORT_DIR "${VCPKG_ROOT_DIR}/ports/kubazip")
include("${VCPKG_ROOT_DIR}/ports/kubazip/portfile.cmake")
