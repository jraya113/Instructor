add_library(instructor_motion STATIC
    include/instructor/motion/arrival.hpp
    include/instructor/motion/shape_changes.hpp
    include/instructor/motion/tool_places.hpp
    src/arrival.cpp
    src/shape_changes.cpp
    src/tool_places.cpp
)
add_library(instructor::motion ALIAS instructor_motion)

target_include_directories(instructor_motion PUBLIC include)
target_link_libraries(instructor_motion
    PUBLIC
        instructor::core
        instructor::flexible
    PRIVATE
        instructor::tools
        spark3d::io
        spark3d::kernel
)
