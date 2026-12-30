qt_add_executable(instructor_tablet
    src/main.cpp
)

set_target_properties(instructor_tablet PROPERTIES
    AUTOMOC ON
    OUTPUT_NAME "InstructorOperator"
    WIN32_EXECUTABLE ON
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(instructor_tablet
    URI Instructor.Tablet
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/StepBar.qml
        qml/StepButton.qml
        qml/Theme.qml
)

target_link_libraries(instructor_tablet
    PRIVATE
        instructor_compile_options
        instructor::core
        Qt6::Quick
        Qt6::QuickControls2
)
