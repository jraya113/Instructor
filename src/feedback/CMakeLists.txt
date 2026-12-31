add_library(instructor_feedback STATIC
    include/instructor/feedback/feedback.hpp
    src/feedback.cpp
    src/feedback_json.cpp
)
add_library(instructor::feedback ALIAS instructor_feedback)

target_include_directories(instructor_feedback PUBLIC include)
target_link_libraries(instructor_feedback
    PUBLIC
        instructor::checklists
        instructor::core
    PRIVATE
        nlohmann_json::nlohmann_json
        spark3d::package
)
