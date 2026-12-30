add_library(instructor_core STATIC
    include/instructor/core/model.hpp
    include/instructor/core/result.hpp
    include/instructor/core/version.hpp
    src/model.cpp
    src/version.cpp
)
add_library(instructor::core ALIAS instructor_core)

target_include_directories(instructor_core PUBLIC include)
target_link_libraries(instructor_core PUBLIC instructor_compile_options spark3d::kernel)
target_compile_definitions(instructor_core PRIVATE INSTRUCTOR_VERSION="${PROJECT_VERSION}")
