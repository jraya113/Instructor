include(GoogleTest)

# One test program for each library, so that a change builds and runs only what it can break.
function(instructor_add_tests name)
    cmake_parse_arguments(arg "" "" "SOURCES;LIBRARIES" ${ARGN})
    add_executable(${name} ${arg_SOURCES})
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support")
    target_link_libraries(${name} PRIVATE instructor_compile_options ${arg_LIBRARIES} GTest::gtest_main)
    gtest_discover_tests(${name} DISCOVERY_MODE PRE_TEST)
endfunction()

instructor_add_tests(instructor_core_tests
    SOURCES core/fasteners_tests.cpp core/fixtures_tests.cpp core/history_tests.cpp core/instruction_name_tests.cpp core/look_tests.cpp core/model_changes_tests.cpp core/model_link_tests.cpp core/model_tests.cpp core/needed_tests.cpp core/phases_tests.cpp core/progress_tests.cpp core/project_copy_tests.cpp core/project_tests.cpp core/sharp_edges_tests.cpp core/step_sight_tests.cpp core/version_tests.cpp
    LIBRARIES instructor::core spark3d::kernel spark3d::package nlohmann_json::nlohmann_json
)
target_compile_definitions(instructor_core_tests PRIVATE INSTRUCTOR_PROGRESS="${CMAKE_CURRENT_SOURCE_DIR}/files/progress.json")
instructor_add_tests(instructor_checklists_tests
    SOURCES checklists/checklists_tests.cpp checklists/records_tests.cpp checklists/shop_tests.cpp
    LIBRARIES instructor::checklists nlohmann_json::nlohmann_json
)
target_compile_definitions(instructor_checklists_tests PRIVATE INSTRUCTOR_ANSWERS="${CMAKE_CURRENT_SOURCE_DIR}/files/answers.json")
instructor_add_tests(instructor_feedback_tests
    SOURCES feedback/feedback_tests.cpp
    LIBRARIES instructor::feedback
)
instructor_add_tests(instructor_spark_tests
    SOURCES spark/models_in_file_tests.cpp spark/presentation_steps_tests.cpp spark/saved_by_spark3d_tests.cpp spark/spark_model_tests.cpp spark/stored_shapes_tests.cpp
    LIBRARIES instructor::spark spark3d::kernel spark3d::package nlohmann_json::nlohmann_json
)
target_compile_definitions(instructor_spark_tests PRIVATE INSTRUCTOR_SPARK_FILES="${CMAKE_CURRENT_SOURCE_DIR}/files/spark")
instructor_add_tests(instructor_cad_tests
    SOURCES cad/fbx_file_tests.cpp cad/kept_ids_tests.cpp cad/model_check_tests.cpp cad/native_file_tests.cpp cad/open_model_tests.cpp cad/sample_tests.cpp
    LIBRARIES instructor::cad spark3d::io spark3d::kernel spark3d::package assimp::assimp nlohmann_json::nlohmann_json
)
target_include_directories(instructor_cad_tests PRIVATE spark)
target_compile_definitions(instructor_cad_tests PRIVATE
    INSTRUCTOR_SAMPLES="${PROJECT_SOURCE_DIR}/samples"
    INSTRUCTOR_TEST_FILES="${CMAKE_CURRENT_SOURCE_DIR}/files/cad"
    INSTRUCTOR_COPY_NAMES="${CMAKE_CURRENT_SOURCE_DIR}/files/copy_names"
)

instructor_add_tests(instructor_viewer_tests
    SOURCES viewer/drag_points_tests.cpp viewer/model_view_tests.cpp
    LIBRARIES instructor::viewer
)

instructor_add_tests(instructor_publish_tests
    SOURCES publish/publish_tests.cpp
    LIBRARIES instructor::publish nlohmann_json::nlohmann_json
)
target_compile_definitions(instructor_publish_tests PRIVATE INSTRUCTOR_VIEWER_FOLDER="${INSTRUCTOR_VIEWER_FOLDER}")
add_dependencies(instructor_publish_tests instructor_browser_viewer)

instructor_add_tests(instructor_drawings_tests
    SOURCES drawings/dxf_drawing_tests.cpp
    LIBRARIES instructor::drawings
)
target_compile_definitions(instructor_drawings_tests PRIVATE INSTRUCTOR_SPARK_FILES="${CMAKE_CURRENT_SOURCE_DIR}/files/spark")

instructor_add_tests(instructor_motion_tests
    SOURCES motion/arrival_tests.cpp motion/shape_changes_tests.cpp motion/tool_places_tests.cpp
    LIBRARIES instructor::motion spark3d::kernel
)

instructor_add_tests(instructor_flexible_tests
    SOURCES flexible/drawn_cable_tests.cpp flexible/flexible_tests.cpp flexible/plug_tests.cpp flexible/ready_shapes_tests.cpp flexible/suggestion_tests.cpp
    LIBRARIES instructor::flexible
)

instructor_add_tests(instructor_tools_tests
    SOURCES tools/tool_library_tests.cpp
    LIBRARIES instructor::tools spark3d::kernel
)

instructor_add_tests(instructor_assistant_tests
    SOURCES assistant/server_tests.cpp assistant/steps_tests.cpp
    LIBRARIES instructor::assistant httplib::httplib
)

instructor_add_tests(instructor_voice_tests
    SOURCES voice/commands_tests.cpp voice/conversation_tests.cpp
    LIBRARIES instructor::voice
)

instructor_add_tests(instructor_share_tests
    SOURCES share/note_slot_tests.cpp share/phone_inbox_tests.cpp share/server_tests.cpp
    LIBRARIES instructor::share httplib::httplib nlohmann_json::nlohmann_json
)

# Uses the viewer in a real browser, on computers that have Node.js and Chrome or Edge.
find_program(INSTRUCTOR_NODE node)
if(INSTRUCTOR_NODE)
    add_test(NAME browser_bends_parts COMMAND "${INSTRUCTOR_NODE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/browser/bending.test.mjs")
    add_test(NAME browser_judges_answers COMMAND "${INSTRUCTOR_NODE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/browser/answers.test.mjs")
    add_test(NAME browser_moves_through_steps COMMAND "${INSTRUCTOR_NODE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/browser/progress.test.mjs")
endif()
find_program(INSTRUCTOR_CHROME NAMES google-chrome chromium chrome msedge
    PATHS "$ENV{ProgramFiles}/Google/Chrome/Application" "$ENV{ProgramFiles\(x86\)}/Microsoft/Edge/Application")
if(INSTRUCTOR_NODE AND INSTRUCTOR_CHROME)
    add_test(NAME browser_takes_pictures COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/phone_check.mjs")
    set_tests_properties(browser_takes_pictures PROPERTIES ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
    foreach(form Sample Sample.html)
        set(_out "${CMAKE_CURRENT_BINARY_DIR}/${form}")
        add_test(NAME publish_${form}
            COMMAND instructor_publish_project "${PROJECT_SOURCE_DIR}/samples/shaft_support.winst" "${INSTRUCTOR_VIEWER_FOLDER}" "${_out}")
        if(form STREQUAL "Sample")
            string(APPEND _out "/index.html")
        endif()
        add_test(NAME browser_uses_${form} COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/viewer_check.mjs" "${_out}")
        set_tests_properties(publish_${form} PROPERTIES FIXTURES_SETUP "${form}")
        set_tests_properties(browser_uses_${form} PROPERTIES FIXTURES_REQUIRED "${form}" ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
    endforeach()
    add_test(NAME browser_uses_stations
        COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/stations_check.mjs" "${CMAKE_CURRENT_BINARY_DIR}/Sample/index.html")
    set_tests_properties(browser_uses_stations PROPERTIES FIXTURES_REQUIRED Sample ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
    add_test(NAME browser_hides_parts_in_one_step
        COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/sight_check.mjs" "${CMAKE_CURRENT_BINARY_DIR}/Sample")
    add_test(NAME browser_asks_for_values
        COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/answers_check.mjs" "${CMAKE_CURRENT_BINARY_DIR}/Sample")
    set_tests_properties(browser_asks_for_values PROPERTIES FIXTURES_REQUIRED Sample ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
    set_tests_properties(browser_hides_parts_in_one_step PROPERTIES FIXTURES_REQUIRED Sample ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
    add_test(NAME browser_draws_edges
        COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/edges_check.mjs" "${CMAKE_CURRENT_BINARY_DIR}/Sample")
    set_tests_properties(browser_draws_edges PROPERTIES FIXTURES_REQUIRED Sample ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
endif()

find_package(FFMPEG REQUIRED)
instructor_add_tests(instructor_media_tests
    SOURCES media/media_tests.cpp
    LIBRARIES instructor::media ${FFMPEG_LIBRARIES}
)
target_include_directories(instructor_media_tests SYSTEM PRIVATE ${FFMPEG_INCLUDE_DIRS})
target_link_directories(instructor_media_tests PRIVATE ${FFMPEG_LIBRARY_DIRS})

add_executable(instructor_sound_tests apps/sound_tests.cpp)
target_link_libraries(instructor_sound_tests PRIVATE instructor_sound_and_video Qt6::Gui Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_sound_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

# The list of open source software has every library that the build asks for.
add_executable(instructor_about_tests apps/about_tests.cpp)
target_compile_definitions(instructor_about_tests PRIVATE INSTRUCTOR_MANIFEST="${PROJECT_SOURCE_DIR}/vcpkg.json")
target_link_libraries(instructor_about_tests PRIVATE instructor_about GTest::gtest)
gtest_discover_tests(instructor_about_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 60)

add_executable(instructor_voice_control_tests apps/voice_control_tests.cpp)
target_link_libraries(instructor_voice_control_tests PRIVATE instructor_voice_control Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_voice_control_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 60)

add_executable(instructor_drawing_pages_tests apps/drawing_pages_tests.cpp)
target_link_libraries(instructor_drawing_pages_tests PRIVATE instructor_drawing_pages GTest::gtest)
gtest_discover_tests(instructor_drawing_pages_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

# This one has a main of its own, for the pictures and fonts.
add_executable(instructor_manual_tests apps/manual_tests.cpp)
target_link_libraries(instructor_manual_tests PRIVATE instructor_manual GTest::gtest)
gtest_discover_tests(instructor_manual_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

add_executable(instructor_program_icon_tests apps/program_icon_tests.cpp)
target_link_libraries(instructor_program_icon_tests PRIVATE instructor_program_icon GTest::gtest)
gtest_discover_tests(instructor_program_icon_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

add_executable(instructor_startup_screen_tests apps/startup_screen_tests.cpp)
target_link_libraries(instructor_startup_screen_tests PRIVATE instructor_startup_screen Qt6::Test Qt6::Widgets GTest::gtest)
gtest_discover_tests(instructor_startup_screen_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

# Windows can speak, so there the real recognizer hears real words. Linux has no voice of its own.
add_executable(instructor_hear apps/hear.cpp)
target_link_libraries(instructor_hear PRIVATE instructor_voice_control instructor_sound_and_video)
if(WIN32)
    add_test(NAME recognizer_hears_commands
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/apps/speak_and_hear.ps1" -Hear $<TARGET_FILE:instructor_hear>)
    set_tests_properties(recognizer_hears_commands PROPERTIES TIMEOUT 120)
endif()
# This one has a main of its own, for the QApplication.
add_executable(instructor_desktop_tests apps/about_dialog_tests.cpp apps/assistant_tests.cpp apps/browser_notes_tests.cpp apps/cable_page_tests.cpp apps/camera_dialog_tests.cpp apps/checklist_dialog_tests.cpp apps/desktop_tests.cpp apps/feedback_page_tests.cpp apps/flexible_page_tests.cpp apps/look_dialog_tests.cpp apps/manual_window_tests.cpp apps/model_file_tests.cpp apps/names_tests.cpp apps/pdf_tests.cpp apps/phases_tests.cpp apps/recovery_tests.cpp apps/saved_file_tests.cpp apps/undo_tests.cpp)
target_include_directories(instructor_desktop_tests PRIVATE support "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(instructor_desktop_tests PRIVATE instructor_desktop_ui instructor::cad instructor::media spark3d::io spark3d::package httplib::httplib nlohmann_json::nlohmann_json Qt6::Concurrent Qt6::MultimediaWidgets Qt6::Network Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_desktop_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

# Author without a window, to try the connection for AI programs with a real model. No test starts it.
add_executable(instructor_assistant_host apps/assistant_host.cpp)
target_link_libraries(instructor_assistant_host PRIVATE instructor_desktop_ui)

# An operator reports a problem from a browser, to a server that takes notes as Author does.
if(INSTRUCTOR_NODE AND INSTRUCTOR_CHROME)
    add_executable(instructor_share_notes apps/share_notes.cpp)
    target_link_libraries(instructor_share_notes PRIVATE instructor_desktop_ui)
    add_test(NAME browser_reports_a_problem
        COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/feedback_check.mjs" $<TARGET_FILE:instructor_share_notes>
            "${PROJECT_SOURCE_DIR}/samples/shaft_support.winst" "${CMAKE_CURRENT_BINARY_DIR}/Sample/index.html")
    set_tests_properties(browser_reports_a_problem PROPERTIES FIXTURES_REQUIRED Sample ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60)
endif()

# What Author does for the preview. The program starts itself in the place of Operator.
add_executable(instructor_preview_tests apps/preview_tests.cpp)
target_link_libraries(instructor_preview_tests PRIVATE instructor_desktop_ui Qt6::Network Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_preview_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 60)

add_executable(instructor_tablet_tests apps/checklist_runner_tests.cpp apps/preview_link_tests.cpp apps/tablet_tests.cpp)
target_include_directories(instructor_tablet_tests PRIVATE support)
target_link_libraries(instructor_tablet_tests PRIVATE instructor_tablet_ui Qt6::Test GTest::gtest)
# One after the other, because the tests of the checklists share their settings and their folder.
gtest_discover_tests(instructor_tablet_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 60 RESOURCE_LOCK tablet_settings)

add_executable(instructor_checklist_view_tests apps/about_view_tests.cpp apps/checklist_view_tests.cpp apps/feedback_tests.cpp apps/manual_view_tests.cpp)
target_link_libraries(instructor_checklist_view_tests PRIVATE instructor_tablet_ui instructor_tablet_uiplugin Qt6::Test GTest::gtest)
# A second variable would need a semicolon, and then CMake drops the properties behind it, such as the lock.
gtest_discover_tests(instructor_checklist_view_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen TIMEOUT 60 RESOURCE_LOCK tablet_settings
)

# Both apps start, show their window and end. "offscreen" needs no screen, but it cannot draw 3D.
# So the sample opens in a real window, and on Linux on a virtual screen when there is one.
find_program(INSTRUCTOR_XVFB xvfb-run)
set(_on_screen "")
if(INSTRUCTOR_XVFB AND NOT WIN32)
    set(_on_screen "${INSTRUCTOR_XVFB}" -a -s "-screen 0 1600x1000x24")
endif()
foreach(app desktop tablet)
    add_test(NAME app_${app}_starts COMMAND instructor_${app} --self-test)
    set_tests_properties(app_${app}_starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
        TIMEOUT 60
    )
    add_test(NAME app_${app}_opens_sample
        COMMAND ${_on_screen} $<TARGET_FILE:instructor_${app}> --self-test "${PROJECT_SOURCE_DIR}/samples/shaft_support.winst"
    )
    set_tests_properties(app_${app}_opens_sample PROPERTIES TIMEOUT 60 LABELS window)
endforeach()

# A computer that cannot draw 3D gets a message. Only on Windows, because "offscreen" can have OpenGL on Linux.
if(WIN32)
    foreach(app desktop tablet)
        add_test(NAME app_${app}_says_that_3d_is_missing COMMAND instructor_${app} --self-test "${PROJECT_SOURCE_DIR}/samples/shaft_support.winst")
        set_tests_properties(app_${app}_says_that_3d_is_missing PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1"
            PASS_REGULAR_EXPRESSION "cannot show 3D models"
            TIMEOUT 60
        )
    endforeach()
endif()

# Author publishes the sample with pictures of its real 3D view, and a browser shows them.
set(_page "${CMAKE_CURRENT_BINARY_DIR}/author.html")
add_test(NAME app_desktop_publishes
    COMMAND ${_on_screen} $<TARGET_FILE:instructor_desktop> --self-test "--publish=${_page}" "--pdf=${CMAKE_CURRENT_BINARY_DIR}/author.pdf" "${PROJECT_SOURCE_DIR}/samples/shaft_support.winst"
)
# The mouse in the 3D view needs a real window too.
add_executable(instructor_view_widget_tests apps/view_widget_tests.cpp)
target_include_directories(instructor_view_widget_tests PRIVATE support)
target_link_libraries(instructor_view_widget_tests PRIVATE instructor_desktop_ui Qt6::Test GTest::gtest)
add_test(NAME view_widget_follows_the_mouse COMMAND ${_on_screen} $<TARGET_FILE:instructor_view_widget_tests>)
set_tests_properties(view_widget_follows_the_mouse PROPERTIES TIMEOUT 60 LABELS window)

# Author opens Operator, which is in the same folder, as its preview.
add_executable(instructor_preview_window_tests apps/preview_window_tests.cpp)
target_compile_definitions(instructor_preview_window_tests PRIVATE INSTRUCTOR_SAMPLES="${PROJECT_SOURCE_DIR}/samples")
target_link_libraries(instructor_preview_window_tests PRIVATE instructor_desktop_ui Qt6::Test GTest::gtest)
add_dependencies(instructor_preview_window_tests instructor_tablet)
add_test(NAME preview_opens_operator COMMAND ${_on_screen} $<TARGET_FILE:instructor_preview_window_tests>)
set_tests_properties(preview_opens_operator PROPERTIES TIMEOUT 60 LABELS window)

# The operator circles a part of the 3D model.
add_executable(instructor_feedback_window_tests apps/feedback_window_tests.cpp)
target_compile_definitions(instructor_feedback_window_tests PRIVATE INSTRUCTOR_SAMPLES="${PROJECT_SOURCE_DIR}/samples")
target_link_libraries(instructor_feedback_window_tests PRIVATE instructor_tablet_ui instructor_tablet_uiplugin Qt6::QuickControls2 Qt6::Test GTest::gtest)
add_test(NAME feedback_knows_the_circled_part COMMAND ${_on_screen} $<TARGET_FILE:instructor_feedback_window_tests>)
set_tests_properties(feedback_knows_the_circled_part PROPERTIES TIMEOUT 60 LABELS window)

set_tests_properties(app_desktop_publishes PROPERTIES TIMEOUT 60 LABELS window FIXTURES_SETUP author)
if(INSTRUCTOR_NODE AND INSTRUCTOR_CHROME)
    add_test(NAME browser_uses_author COMMAND "${INSTRUCTOR_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/browser/viewer_check.mjs" "${_page}")
    set_tests_properties(browser_uses_author PROPERTIES
        FIXTURES_REQUIRED author ENVIRONMENT "CHROME=${INSTRUCTOR_CHROME}" TIMEOUT 60 LABELS window)
endif()
