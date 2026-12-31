add_library(instructor_core STATIC
    include/instructor/core/checklist.hpp
    include/instructor/core/flexible.hpp
    include/instructor/core/look.hpp
    include/instructor/core/history.hpp
    include/instructor/core/instruction_name.hpp
    include/instructor/core/model.hpp
    include/instructor/core/model_changes.hpp
    include/instructor/core/model_link.hpp
    include/instructor/core/explode.hpp
    include/instructor/core/fasteners.hpp
    include/instructor/core/fixtures.hpp
    include/instructor/core/needed.hpp
    include/instructor/core/project.hpp
    include/instructor/core/project_file.hpp
    include/instructor/core/result.hpp
    include/instructor/core/sharp_edges.hpp
    include/instructor/core/step_sight.hpp
    include/instructor/core/version.hpp
    src/checklist.cpp
    src/checklist_json.hpp
    src/flexible_json.cpp
    src/flexible_json.hpp
    src/history.cpp
    src/instruction_name.cpp
    src/look.cpp
    src/model.cpp
    src/model_changes.cpp
    src/model_link.cpp
    src/model_link_json.hpp
    src/explode.cpp
    src/fasteners.cpp
    src/fixtures.cpp
    src/needed.cpp
    src/phase_json.cpp
    src/phase_json.hpp
    src/phases.cpp
    src/project.cpp
    src/project_file.cpp
    src/sharp_edges.cpp
    src/step_sight.cpp
    src/version.cpp
)
add_library(instructor::core ALIAS instructor_core)

target_include_directories(instructor_core PUBLIC include)
target_link_libraries(instructor_core
    PUBLIC
        instructor_compile_options
        spark3d::kernel
    PRIVATE
        nlohmann_json::nlohmann_json
        spark3d::assembly
        spark3d::package
        spark3d::process
)
target_compile_definitions(instructor_core PRIVATE INSTRUCTOR_VERSION="${PROJECT_VERSION}")
