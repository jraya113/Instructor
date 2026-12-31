add_library(instructor_checklists STATIC
    include/instructor/checklists/calendar.hpp
    include/instructor/checklists/gages.hpp
    include/instructor/checklists/records.hpp
    include/instructor/checklists/run.hpp
    include/instructor/checklists/standard.hpp
    src/calendar.cpp
    src/csv.cpp
    src/csv.hpp
    src/gages.cpp
    src/number.hpp
    src/records.cpp
    src/run.cpp
    src/standard.cpp
)
add_library(instructor::checklists ALIAS instructor_checklists)

target_include_directories(instructor_checklists PUBLIC include)
target_link_libraries(instructor_checklists
    PUBLIC
        instructor::core
    PRIVATE
        nlohmann_json::nlohmann_json
        spark3d::package
)
