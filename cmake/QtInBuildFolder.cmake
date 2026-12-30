# On Windows, vcpkg copies the Qt libraries beside the programs, and Qt then looks for its plugins and
# QML files in the wrong place. This file tells it where they are. It is only for the build folder.
# Qt reads qt6.conf before qt.conf, which its own CMake code writes there for QML modules.
if(WIN32)
    set(_qt_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    set(_qt_kind "")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(_qt_kind "debug/")
    endif()
    file(WRITE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/qt6.conf"
        "[Paths]\nPrefix=${_qt_root}\nPlugins=${_qt_kind}Qt6/plugins\nQmlImports=${_qt_kind}Qt6/qml\n")
endif()
