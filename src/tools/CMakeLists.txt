add_library(instructor_tools STATIC
    include/instructor/tools/tool_library.hpp
    src/building.cpp
    src/building.hpp
    src/designs.hpp
    src/keys_and_drivers.cpp
    src/tool_library.cpp
    src/wrenches.cpp
)
add_library(instructor::tools ALIAS instructor_tools)

target_include_directories(instructor_tools PUBLIC include)
target_link_libraries(instructor_tools
    PUBLIC
        instructor::core
    PRIVATE
        spark3d::kernel
)
