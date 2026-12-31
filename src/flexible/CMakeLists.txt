add_library(instructor_flexible STATIC
    include/instructor/flexible/bending.hpp
    include/instructor/flexible/drawn_cable.hpp
    include/instructor/flexible/line.hpp
    include/instructor/flexible/mesh.hpp
    include/instructor/flexible/middle_line.hpp
    include/instructor/flexible/plug.hpp
    include/instructor/flexible/ready_shapes.hpp
    include/instructor/flexible/suggestion.hpp
    src/bending.cpp
    src/drawn_cable.cpp
    src/line.cpp
    src/middle_line.cpp
    src/plug.cpp
    src/ready_shapes.cpp
    src/suggestion.cpp
    src/vectors.hpp
)
add_library(instructor::flexible ALIAS instructor_flexible)

target_include_directories(instructor_flexible PUBLIC include)
target_link_libraries(instructor_flexible PUBLIC instructor::core)
