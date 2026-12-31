add_library(instructor_motion STATIC
    include/instructor/motion/arrival.hpp
    src/arrival.cpp
)
add_library(instructor::motion ALIAS instructor_motion)

target_include_directories(instructor_motion PUBLIC include)
target_link_libraries(instructor_motion
    PUBLIC
        instructor::core
    PRIVATE
        spark3d::io
        spark3d::kernel
)
