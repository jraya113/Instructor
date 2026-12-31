add_library(instructor_flexible STATIC
    include/instructor/flexible/bending.hpp
    include/instructor/flexible/line.hpp
    include/instructor/flexible/mesh.hpp
    include/instructor/flexible/middle_line.hpp
    src/bending.cpp
    src/line.cpp
    src/middle_line.cpp
    src/vectors.hpp
)
add_library(instructor::flexible ALIAS instructor_flexible)

target_include_directories(instructor_flexible PUBLIC include)
target_link_libraries(instructor_flexible PUBLIC instructor::core)
