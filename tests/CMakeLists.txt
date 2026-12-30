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
    SOURCES core/model_tests.cpp core/version_tests.cpp
    LIBRARIES instructor::core
)
instructor_add_tests(instructor_spark_tests
    SOURCES spark/spark_model_tests.cpp
    LIBRARIES instructor::spark spark3d::kernel spark3d::package nlohmann_json::nlohmann_json
)
instructor_add_tests(instructor_cad_tests
    SOURCES cad/open_model_tests.cpp
    LIBRARIES instructor::cad spark3d::io
)

instructor_add_tests(instructor_viewer_tests
    SOURCES viewer/model_view_tests.cpp
    LIBRARIES instructor::viewer
)

# Both apps start, show their window and end. "offscreen" needs no screen.
foreach(app desktop tablet)
    add_test(NAME app_${app}_starts COMMAND instructor_${app} --self-test)
    set_tests_properties(app_${app}_starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
        TIMEOUT 60
    )
endforeach()
