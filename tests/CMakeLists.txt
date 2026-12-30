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
    SOURCES core/fasteners_tests.cpp core/model_tests.cpp core/project_tests.cpp core/version_tests.cpp
    LIBRARIES instructor::core
)
instructor_add_tests(instructor_spark_tests
    SOURCES spark/spark_model_tests.cpp
    LIBRARIES instructor::spark spark3d::kernel spark3d::package nlohmann_json::nlohmann_json
)
instructor_add_tests(instructor_cad_tests
    SOURCES cad/fbx_file_tests.cpp cad/native_file_tests.cpp cad/open_model_tests.cpp cad/sample_tests.cpp
    LIBRARIES instructor::cad spark3d::io assimp::assimp
)
target_compile_definitions(instructor_cad_tests PRIVATE
    INSTRUCTOR_SAMPLES="${PROJECT_SOURCE_DIR}/samples"
    INSTRUCTOR_TEST_FILES="${CMAKE_CURRENT_SOURCE_DIR}/files/cad"
)

instructor_add_tests(instructor_viewer_tests
    SOURCES viewer/model_view_tests.cpp
    LIBRARIES instructor::viewer
)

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

# This one has a main of its own, for the QApplication.
add_executable(instructor_desktop_tests apps/desktop_tests.cpp)
target_include_directories(instructor_desktop_tests PRIVATE support)
target_link_libraries(instructor_desktop_tests PRIVATE instructor_desktop_ui instructor::media Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_desktop_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
)

add_executable(instructor_tablet_tests apps/tablet_tests.cpp)
target_include_directories(instructor_tablet_tests PRIVATE support)
target_link_libraries(instructor_tablet_tests PRIVATE instructor_tablet_ui Qt6::Test GTest::gtest)
gtest_discover_tests(instructor_tablet_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 60)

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
