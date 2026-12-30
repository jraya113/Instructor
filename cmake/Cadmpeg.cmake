# Gets the program cadmpeg, which reads files of Alibre and Inventor, and puts it beside the apps and tests.
# It is the version that Spark3D uses. The app starts it as a program of its own.

set(_version 0.7.15)
if(WIN32)
    set(_archive cadmpeg-x86_64-pc-windows-msvc.zip)
    set(_sha256 4f630745d6965aaa92a45a79dcdc105da2f3fb06f4e811cf22786a6c6be9899e)
    set(_program cadmpeg.exe)
else()
    set(_archive cadmpeg-x86_64-unknown-linux-gnu.tar.xz)
    set(_sha256 6f1996c5275cdf866d42444784dc89e410383c54153433016033fd70b11ad742)
    set(_program cadmpeg-x86_64-unknown-linux-gnu/cadmpeg)
endif()

# Shared by the debug and the release build, because it is large.
set(_folder "${PROJECT_SOURCE_DIR}/build/tools/cadmpeg-${_version}")
if(NOT EXISTS "${_folder}/${_program}")
    message(STATUS "Downloading cadmpeg ${_version}")
    set(_download "${PROJECT_SOURCE_DIR}/build/tools/${_version}-${_archive}")
    file(DOWNLOAD "https://github.com/cadmpeg/cadmpeg/releases/download/v${_version}/${_archive}" "${_download}"
        EXPECTED_HASH SHA256=${_sha256} TLS_VERIFY ON)
    file(ARCHIVE_EXTRACT INPUT "${_download}" DESTINATION "${_folder}")
    file(REMOVE "${_download}")
endif()

# A link takes no space. Where the disk has no links, it is copied.
get_filename_component(_name "${_program}" NAME)
file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
if(NOT EXISTS "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${_name}")
    file(CREATE_LINK "${_folder}/${_program}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${_name}" COPY_ON_ERROR)
endif()
