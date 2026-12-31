add_library(instructor_spark STATIC
    include/instructor/spark/spark_model.hpp
    src/copies.cpp
    src/copies.hpp
    src/documents.cpp
    src/documents.hpp
    src/models_in_file.cpp
    src/presentation_steps.cpp
    src/presentation_steps.hpp
    src/spark_model.cpp
    src/stored_shapes.cpp
    src/stored_shapes.hpp
)
add_library(instructor::spark ALIAS instructor_spark)

target_include_directories(instructor_spark PUBLIC include)
target_link_libraries(instructor_spark
    PUBLIC
        instructor::core
    PRIVATE
        nlohmann_json::nlohmann_json
        spark3d::generators
        spark3d::package
)
