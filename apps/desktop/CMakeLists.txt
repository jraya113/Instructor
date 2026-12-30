# The window is a library, so that the tests can use it.
qt_add_library(instructor_desktop_ui STATIC
    src/clip_dialog.cpp
    src/clip_dialog.hpp
    src/main_window.cpp
    src/main_window.hpp
    src/media_file.cpp
    src/media_file.hpp
    src/media_list.cpp
    src/media_list.hpp
    src/model_tree.cpp
    src/model_tree.hpp
    src/step_editor.cpp
    src/step_editor.hpp
    src/step_sheet.cpp
    src/step_sheet.hpp
    src/view_widget.cpp
    src/view_widget.hpp
)
target_include_directories(instructor_desktop_ui PUBLIC src)
target_link_libraries(instructor_desktop_ui
    PUBLIC
        instructor_compile_options
        instructor::core
        instructor::viewer
        instructor_sound_and_video
        Qt6::Widgets
        VTK::GUISupportQt
    PRIVATE
        instructor::cad
        instructor::media
        instructor::publish
        Qt6::Concurrent
        Qt6::MultimediaWidgets
        VTK::RenderingOpenGL2
)

qt_add_resources(instructor_desktop_ui "browser_viewer"
    PREFIX "/browser"
    BASE "${PROJECT_SOURCE_DIR}/apps/browser/viewer"
    FILES
        "${PROJECT_SOURCE_DIR}/apps/browser/viewer/index.html"
        "${PROJECT_SOURCE_DIR}/apps/browser/viewer/viewer.css"
        "${PROJECT_SOURCE_DIR}/apps/browser/viewer/viewer.js"
)

qt_add_executable(instructor_desktop src/main.cpp)
set_target_properties(instructor_desktop PROPERTIES
    OUTPUT_NAME "InstructorAuthor"
    WIN32_EXECUTABLE ON
)
target_link_libraries(instructor_desktop PRIVATE instructor_desktop_ui)
