add_library(instructor_assistant STATIC
    include/instructor/assistant/bridge.hpp
    include/instructor/assistant/cad_programs.hpp
    include/instructor/assistant/connection_file.hpp
    include/instructor/assistant/instruction_check.hpp
    include/instructor/assistant/listener.hpp
    include/instructor/assistant/mcp_server.hpp
    include/instructor/assistant/model_report.hpp
    include/instructor/assistant/schema.hpp
    include/instructor/assistant/step_changes.hpp
    src/bridge.cpp
    src/cad_automation.hpp
    src/cad_programs.cpp
    src/connection_file.cpp
    src/instruction_check.cpp
    src/listener.cpp
    src/mcp_server.cpp
    src/model_report.cpp
    src/neighbors.cpp
    src/schema.cpp
    src/step_changes.cpp
)
if(WIN32)
    target_sources(instructor_assistant PRIVATE src/cad_automation_windows.cpp src/com_object.cpp src/com_object.hpp)
    target_link_libraries(instructor_assistant PRIVATE ole32 oleaut32)
else()
    target_sources(instructor_assistant PRIVATE src/cad_automation_none.cpp)
endif()
add_library(instructor::assistant ALIAS instructor_assistant)

target_include_directories(instructor_assistant PUBLIC include)
target_link_libraries(instructor_assistant
    PUBLIC
        instructor_compile_options
        instructor::core
        instructor::tools
        nlohmann_json::nlohmann_json
    PRIVATE
        httplib::httplib
        spark3d::assembly
        spark3d::kernel
)

# The program that Claude and other AI programs start to reach the open Author. The Claude desktop app copies it to a
# folder of its own, so it needs no library beside it, also not the one of Visual C++.
add_executable(instructor_connect program/connect.cpp src/bridge.cpp src/connection_file.cpp)
set_target_properties(instructor_connect PROPERTIES
    OUTPUT_NAME "instructor-connect"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
target_include_directories(instructor_connect PRIVATE include)
target_link_libraries(instructor_connect PRIVATE instructor_compile_options httplib::httplib nlohmann_json::nlohmann_json)
if(NOT WIN32)
    target_link_options(instructor_connect PRIVATE -static-libstdc++ -static-libgcc)
endif()

# An extension for the Claude desktop app is a ZIP file with a manifest.
set(INSTRUCTOR_CONNECT_NAME "instructor-connect${CMAKE_EXECUTABLE_SUFFIX}")
set(INSTRUCTOR_CONNECT_PLATFORM "linux")
if(WIN32)
    set(INSTRUCTOR_CONNECT_PLATFORM "win32")
endif()
set(_extension "${CMAKE_CURRENT_BINARY_DIR}/extension")
configure_file(program/manifest.json.in "${_extension}/manifest.json" @ONLY)
set(_packed "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/SparkAssembler.mcpb")
add_custom_command(OUTPUT "${_packed}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_extension}/server" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:instructor_connect>" "${_extension}/server/${INSTRUCTOR_CONNECT_NAME}"
    COMMAND "${CMAKE_COMMAND}" -E chdir "${_extension}" "${CMAKE_COMMAND}" -E tar cf "${_packed}" --format=zip manifest.json server
    DEPENDS instructor_connect "${_extension}/manifest.json"
    COMMENT "Packing the extension for the Claude desktop app"
    VERBATIM
)
add_custom_target(instructor_claude_extension ALL DEPENDS "${_packed}")
