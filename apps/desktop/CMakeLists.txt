# The window is a library, so that the tests can use it.
qt_add_library(instructor_desktop_ui STATIC
    src/about_dialog.cpp
    src/about_dialog.hpp
    src/app_look.cpp
    src/app_look.hpp
    src/app_look_dialog.cpp
    src/app_look_dialog.hpp
    src/assistant_connection.cpp
    src/assistant_connection.hpp
    src/assistant_dialog.cpp
    src/assistant_dialog.hpp
    src/assistant_files.cpp
    src/assistant_files.hpp
    src/assistant_panel.cpp
    src/assistant_tools.cpp
    src/assistant_tools.hpp
    src/browser_notes.cpp
    src/browser_notes.hpp
    src/cable_page.cpp
    src/cable_page.hpp
    src/cable_panel.cpp
    src/camera_dialog.cpp
    src/camera_dialog.hpp
    src/checklist_dialog.cpp
    src/checklist_dialog.hpp
    src/checklist_editor.cpp
    src/checklist_editor.hpp
    src/checklists_menu.cpp
    src/clip_dialog.cpp
    src/clip_dialog.hpp
    src/color_button.cpp
    src/color_button.hpp
    src/drag_route.hpp
    src/drawing_dialog.cpp
    src/drawing_dialog.hpp
    src/edit_menu.cpp
    src/feedback_page.cpp
    src/feedback_page.hpp
    src/feedback_panel.cpp
    src/fixtures_menu.cpp
    src/sight_menu.cpp
    src/file_reader.cpp
    src/file_reader.hpp
    src/flexible_page.cpp
    src/flexible_page.hpp
    src/flexible_page_connectors.cpp
    src/flexible_page_layout.cpp
    src/flexible_panel.cpp
    src/gage_table.cpp
    src/gage_table.hpp
    src/help_menu.cpp
    src/look_dialog.cpp
    src/look_dialog.hpp
    src/look_menu.cpp
    src/look_preview.cpp
    src/look_preview.hpp
    src/main_window.cpp
    src/main_window.hpp
    src/manual_window.cpp
    src/manual_window.hpp
    src/media_file.cpp
    src/media_file.hpp
    src/media_list.cpp
    src/media_list.hpp
    src/model_file.cpp
    src/model_tree.cpp
    src/model_tree.hpp
    src/model_watch.cpp
    src/model_watch.hpp
    src/networks.cpp
    src/networks.hpp
    src/opening.cpp
    src/pdf_dialog.cpp
    src/pdf_dialog.hpp
    src/pdf_export.cpp
    src/pdf_export.hpp
    src/phone_dialog.cpp
    src/phone_dialog.hpp
    src/pictures.cpp
    src/preview.cpp
    src/preview.hpp
    src/preview_menu.cpp
    src/publishing.cpp
    src/question_dialog.cpp
    src/question_dialog.hpp
    src/records_page.cpp
    src/records_page.hpp
    src/recovering.cpp
    src/recovery.cpp
    src/recovery.hpp
    src/saved_file.cpp
    src/saved_file.hpp
    src/saving.cpp
    src/share_dialog.cpp
    src/share_dialog.hpp
    src/instruction_text.hpp
    src/instruction_title.cpp
    src/station_dialog.cpp
    src/station_dialog.hpp
    src/step_display.cpp
    src/step_display.hpp
    src/step_editor.cpp
    src/step_editor.hpp
    src/step_editor_phases.cpp
    src/step_editor_stations.cpp
    src/step_editor_tables.cpp
    src/spoken_commands.cpp
    src/step_sheet.cpp
    src/step_sheet.hpp
    src/tool_dialog.cpp
    src/tool_dialog.hpp
    src/undoing.cpp
    src/view_widget.cpp
    src/view_widget.hpp
    src/voice_bar.cpp
    src/voice_bar.hpp
    src/window_files.hpp
)
target_include_directories(instructor_desktop_ui PUBLIC src)
# The package of this library has no CMake file. vcpkg adds its folders to the search.
find_library(INSTRUCTOR_QR_LIBRARY NAMES nayuki-qr-code-generator qrcodegencpp qrcodegen REQUIRED)
find_path(INSTRUCTOR_QR_FOLDER qrcodegen.hpp REQUIRED)
target_include_directories(instructor_desktop_ui SYSTEM PRIVATE "${INSTRUCTOR_QR_FOLDER}")
target_link_libraries(instructor_desktop_ui
    PUBLIC
        instructor_compile_options
        instructor::assistant
        instructor::checklists
        instructor::core
        instructor::feedback
        instructor::flexible
        instructor::motion
        instructor::publish
        instructor::share
        instructor::tools
        instructor::viewer
        instructor_about
        instructor_program_icon
        instructor_sound_and_video
        instructor_voice_control
        instructor_drawing_pages
        instructor_manual
        instructor_shop_place
        Qt6::Widgets
        VTK::GUISupportQt
    PRIVATE
        instructor::cad
        instructor::drawings
        instructor::media
        Qt6::Concurrent
        Qt6::MultimediaWidgets
        Qt6::Network
        ${INSTRUCTOR_QR_LIBRARY}
        VTK::RenderingOpenGL2
)

qt_add_resources(instructor_desktop_ui "browser_viewer"
    PREFIX "/browser"
    BASE "${INSTRUCTOR_VIEWER_FOLDER}"
    FILES ${INSTRUCTOR_VIEWER_FILES}
)
add_dependencies(instructor_desktop_ui instructor_browser_viewer)
# The page that a phone opens to take pictures for Author
qt_add_resources(instructor_desktop_ui "phone_page"
    PREFIX "/phone"
    BASE "${PROJECT_SOURCE_DIR}/apps/browser/phone"
    FILES "${PROJECT_SOURCE_DIR}/apps/browser/phone/phone.html"
)
# Made by instructor_tool_pictures from the designs, so that Author needs no time to draw them.
file(GLOB tool_pictures CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/tools/pictures/*.jpg")
qt_add_resources(instructor_desktop_ui "tool_pictures"
    PREFIX "/tools"
    BASE "${PROJECT_SOURCE_DIR}/src/tools/pictures"
    FILES ${tool_pictures}
)

qt_add_executable(instructor_desktop src/main.cpp)
set_target_properties(instructor_desktop PROPERTIES
    OUTPUT_NAME "SparkAssemblerAuthor"
    WIN32_EXECUTABLE ON
)
target_link_libraries(instructor_desktop PRIVATE instructor_desktop_ui instructor_about instructor_graphics_check instructor_program_icon instructor_startup_screen)
instructor_describe_program(instructor_desktop author "SparkAssemblerAuthor.exe" "Spark Assembler Author")
add_dependencies(instructor_desktop instructor_claude_extension) # Author opens it from the folder that it is in.
