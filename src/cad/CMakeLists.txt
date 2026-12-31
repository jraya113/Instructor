add_library(instructor_cad STATIC
    include/instructor/cad/model_check.hpp
    include/instructor/cad/open_model.hpp
    src/copy_names.cpp
    src/copy_names.hpp
    src/fbx_file.cpp
    src/fbx_file.hpp
    src/kept_ids.cpp
    src/kept_ids.hpp
    src/model_check.cpp
    src/native_file.cpp
    src/native_file.hpp
    src/open_model.cpp
)
add_library(instructor::cad ALIAS instructor_cad)

target_include_directories(instructor_cad PUBLIC include)
target_link_libraries(instructor_cad
    PUBLIC
        instructor::core
    PRIVATE
        instructor::spark
        assimp::assimp
        nlohmann_json::nlohmann_json
        spark3d::io
        spark3d::process
)
