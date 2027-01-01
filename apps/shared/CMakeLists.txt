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

# Spoken commands
qt_add_library(instructor_voice_control STATIC
    src/voice_control.cpp
    src/voice_control.hpp
)
target_include_directories(instructor_voice_control PUBLIC src)
target_link_libraries(instructor_voice_control
    PUBLIC
        instructor_compile_options
        instructor::voice
        spark3d::voice
        Qt6::Multimedia
)

# Drawings, page by page
qt_add_library(instructor_drawing_pages STATIC
    src/drawing_pages.cpp
    src/drawing_pages.hpp
)
target_include_directories(instructor_drawing_pages PUBLIC src)
target_link_libraries(instructor_drawing_pages
    PUBLIC
        instructor_compile_options
        Qt6::Gui
    PRIVATE
        instructor::media
        Qt6::Pdf
        Qt6::Svg
)

# Whether the 3D view can work on this computer
qt_add_library(instructor_graphics_check STATIC
    src/graphics_check.cpp
    src/graphics_check.hpp
)
target_include_directories(instructor_graphics_check PUBLIC src)
target_link_libraries(instructor_graphics_check PUBLIC instructor_compile_options Qt6::Gui)

# The shop folder, the folder of this device, and what takes their place in a preview
qt_add_library(instructor_shop_place STATIC
    src/preview_mode.cpp
    src/preview_mode.hpp
    src/shop_place.cpp
    src/shop_place.hpp
)
target_include_directories(instructor_shop_place PUBLIC src)
target_link_libraries(instructor_shop_place PUBLIC instructor_compile_options instructor::checklists Qt6::Core)

# The user manual, with its text and pictures inside
qt_add_library(instructor_manual STATIC
    src/manual.cpp
    src/manual.hpp
    src/manual_text.cpp
    src/manual_text.hpp
)
target_include_directories(instructor_manual PUBLIC src)
target_link_libraries(instructor_manual PUBLIC instructor_compile_options Qt6::Gui)
file(GLOB manual_pictures CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/manual/images/*.png" "${CMAKE_CURRENT_SOURCE_DIR}/manual/images/*.jpg")
qt_add_resources(instructor_manual "manual"
    PREFIX "/manual"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/manual"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/manual/manual.md" ${manual_pictures}
)

# What both apps say about themselves. The list of open source software is the one in docs.
qt_add_library(instructor_about STATIC
    src/about.cpp
    src/about.hpp
)
target_include_directories(instructor_about PUBLIC src)
target_compile_definitions(instructor_about PRIVATE INSTRUCTOR_RELEASE="${INSTRUCTOR_RELEASE}")
target_link_libraries(instructor_about PUBLIC instructor_compile_options Qt6::Core PRIVATE instructor::core)
qt_add_resources(instructor_about "about"
    PREFIX "/about"
    BASE "${PROJECT_SOURCE_DIR}/docs"
    FILES "${PROJECT_SOURCE_DIR}/docs/THIRD_PARTY.md"
)

# The picture while a program starts
qt_add_library(instructor_startup_screen STATIC
    src/startup_screen.cpp
    src/startup_screen.hpp
)
target_include_directories(instructor_startup_screen PUBLIC src)
target_link_libraries(instructor_startup_screen PUBLIC instructor_compile_options Qt6::Gui)
qt_add_resources(instructor_startup_screen "startup_pictures"
    PREFIX "/startup"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/startup"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/startup/author.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/startup/operator.jpg"
)

# The icon that the windows and the taskbar show
qt_add_library(instructor_program_icon STATIC
    src/program_icon.cpp
    src/program_icon.hpp
)
target_include_directories(instructor_program_icon PUBLIC src)
target_link_libraries(instructor_program_icon PUBLIC instructor_compile_options Qt6::Gui PRIVATE Qt6::Svg)
set(_icons "${PROJECT_SOURCE_DIR}/packaging/icons")
qt_add_resources(instructor_program_icon "program_icons"
    PREFIX "/icons"
    BASE "${_icons}"
    FILES
        "${_icons}/author.svg" "${_icons}/author-small.svg"
        "${_icons}/instructor.svg" "${_icons}/instructor-small.svg"
        "${_icons}/logo.svg"
        "${_icons}/operator.svg" "${_icons}/operator-small.svg"
)
