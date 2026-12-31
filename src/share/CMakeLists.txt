add_library(instructor_share STATIC
    include/instructor/share/browser_note.hpp
    include/instructor/share/phone_inbox.hpp
    include/instructor/share/server.hpp
    src/note_slot.cpp
    src/note_slot.hpp
    src/phone_inbox.cpp
    src/private_server.cpp
    src/private_server.hpp
    src/server.cpp
)
add_library(instructor::share ALIAS instructor_share)

target_include_directories(instructor_share PUBLIC include)
target_link_libraries(instructor_share
    PUBLIC
        instructor_compile_options
        instructor::core
    PRIVATE
        httplib::httplib
        instructor::media
        nlohmann_json::nlohmann_json
)
