add_library(instructor_voice STATIC
    include/instructor/voice/commands.hpp
    include/instructor/voice/conversation.hpp
    src/commands.cpp
    src/conversation.cpp
)
add_library(instructor::voice ALIAS instructor_voice)

target_include_directories(instructor_voice PUBLIC include)
target_link_libraries(instructor_voice PUBLIC instructor_compile_options)
