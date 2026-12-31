add_library(instructor_publish STATIC
    include/instructor/publish/publish.hpp
    src/bends.cpp
    src/bends.hpp
    src/bytes.hpp
    src/meshes.cpp
    src/meshes.hpp
    src/publish.cpp
)
add_library(instructor::publish ALIAS instructor_publish)

target_include_directories(instructor_publish PUBLIC include)
target_link_libraries(instructor_publish
    PUBLIC
        instructor_compile_options
        instructor::core
    PRIVATE
        instructor::media
        instructor::motion
        nlohmann_json::nlohmann_json
        spark3d::io
        spark3d::kernel
        ZLIB::ZLIB
)
