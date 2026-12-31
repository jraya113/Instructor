add_library(instructor_drawings STATIC
    include/instructor/drawings/dxf_drawing.hpp
    src/dxf_drawing.cpp
)
add_library(instructor::drawings ALIAS instructor_drawings)

target_include_directories(instructor_drawings PUBLIC include)
target_link_libraries(instructor_drawings
    PUBLIC
        instructor::core
    PRIVATE
        spark3d::io
        spark3d::kernel
)
