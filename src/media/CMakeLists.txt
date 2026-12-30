add_library(instructor_media STATIC
    include/instructor/media/media_type.hpp
    include/instructor/media/wav.hpp
    src/media_type.cpp
    src/wav.cpp
)
add_library(instructor::media ALIAS instructor_media)

target_include_directories(instructor_media PUBLIC include)
target_link_libraries(instructor_media PUBLIC instructor_compile_options instructor::core)
