# Finds the libraries of get_libraries.sh. The build files of the project ask for them as vcpkg names them, and stay as
# they are. CMake reads this through CMAKE_PROJECT_TOP_LEVEL_INCLUDES, see pack_linux.sh.
set(_own "${CMAKE_SOURCE_DIR}/build/linux-package/own")
set(_libs "${CMAKE_SOURCE_DIR}/build/linux-package/libs")

macro(instructor_provide_package method name)
    if("${name}" STREQUAL "VTK" AND "${ARGN}" MATCHES "GUISupportQtQuick")
        set(_wanted ${ARGN})
        list(REMOVE_ITEM _wanted GUISupportQtQuick)
        find_package(VTK ${_wanted} BYPASS_PROVIDER)
        if(NOT TARGET VTK::GUISupportQtQuick)
            add_library(VTK::GUISupportQtQuick STATIC IMPORTED GLOBAL)
            set_target_properties(VTK::GUISupportQtQuick PROPERTIES
                IMPORTED_LOCATION "${_own}/lib/libvtkGUISupportQtQuick.a"
                INTERFACE_INCLUDE_DIRECTORIES "${_own}/include/vtk-qtquick"
                INTERFACE_LINK_LIBRARIES "VTK::GUISupportQt;VTK::RenderingOpenGL2;Qt6::OpenGL;Qt6::OpenGLWidgets;Qt6::Quick")
        endif()
    elseif("${name}" STREQUAL "lib3mf")
        if(NOT TARGET lib3mf::lib3mf)
            add_library(lib3mf::lib3mf SHARED IMPORTED GLOBAL)
            set_target_properties(lib3mf::lib3mf PROPERTIES
                IMPORTED_LOCATION "${_libs}/lib/lib3mf.so"
                INTERFACE_INCLUDE_DIRECTORIES "${_libs}/include")
        endif()
        set(lib3mf_FOUND TRUE)
    elseif("${name}" STREQUAL "unofficial-libharu")
        if(NOT TARGET unofficial::libharu::hpdf)
            add_library(unofficial::libharu::hpdf SHARED IMPORTED GLOBAL)
            set_target_properties(unofficial::libharu::hpdf PROPERTIES
                IMPORTED_LOCATION "${_libs}/lib/libhpdf.so"
                INTERFACE_INCLUDE_DIRECTORIES "${_libs}/include")
        endif()
        set(unofficial-libharu_FOUND TRUE)
    elseif("${name}" STREQUAL "FFMPEG") # Only the tests use it directly.
        set(FFMPEG_INCLUDE_DIRS "${_own}/include")
        set(FFMPEG_LIBRARY_DIRS "${_own}/lib")
        set(FFMPEG_LIBRARIES "${_own}/lib/libavcodec.so" "${_own}/lib/libavutil.so")
        set(FFMPEG_FOUND TRUE)
    else()
        unset(${name}_FOUND) # Otherwise CMake takes it as found already.
    endif()
endmacro()
cmake_language(SET_DEPENDENCY_PROVIDER instructor_provide_package SUPPORTED_METHODS FIND_PACKAGE)
