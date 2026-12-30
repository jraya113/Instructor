# What both apps need from Qt Multimedia
qt_add_library(instructor_sound_and_video STATIC
    src/audio_converter.cpp
    src/audio_converter.hpp
    src/audio_recorder.cpp
    src/audio_recorder.hpp
    src/clip_player.cpp
    src/clip_player.hpp
    src/samples.cpp
    src/samples.hpp
)
target_include_directories(instructor_sound_and_video PUBLIC src)
target_link_libraries(instructor_sound_and_video
    PUBLIC
        instructor_compile_options
        instructor::media
        Qt6::Multimedia
)
