# Gives a program its icon and its name in Windows, for Explorer, shortcuts and "Open with".
#
# `icon` is a name in packaging/icons. The program also holds the icon of Spark Assembler as a whole, for instruction files.
function(instructor_describe_program target icon file title)
    if(NOT WIN32)
        return()
    endif()
    set(ICONS "${PROJECT_SOURCE_DIR}/packaging/icons")
    set(ICON "${icon}")
    set(FILE "${file}")
    set(TITLE "${title}")
    set(_resource "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
    configure_file("${PROJECT_SOURCE_DIR}/packaging/windows/program.rc.in" "${_resource}" @ONLY)
    # Without this, a build in an existing folder keeps the old icon in the program.
    set_source_files_properties("${_resource}" PROPERTIES OBJECT_DEPENDS "${ICONS}/${icon}.ico;${ICONS}/instructor.ico")
    # On its own, because the resource compiler does not know the compiler options of the program.
    add_library(${target}_description OBJECT "${_resource}")
    target_sources(${target} PRIVATE $<TARGET_OBJECTS:${target}_description>)
endfunction()
