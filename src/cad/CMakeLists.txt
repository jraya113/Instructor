add_library(instructor_cad STATIC
    include/instructor/cad/open_model.hpp
    src/open_model.cpp
)
add_library(instructor::cad ALIAS instructor_cad)

target_include_directories(instructor_cad PUBLIC include)
target_link_libraries(instructor_cad
    PUBLIC
        instructor::core
    PRIVATE
        instructor::spark
        spark3d::io
)
