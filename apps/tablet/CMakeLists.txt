# The screens and what is behind them are a library, so that the tests can use them.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")
qt_add_library(instructor_tablet_ui STATIC)
qt_add_qml_module(instructor_tablet_ui
    URI Instructor.Tablet
    VERSION 1.0
    SOURCES
        src/about_info.cpp
        src/about_info.hpp
        src/appearance.cpp
        src/appearance.hpp
        src/checklist_runner.cpp
        src/checklist_runner.hpp
        src/feedback_box.cpp
        src/feedback_box.hpp
        src/manual_pages.cpp
        src/manual_pages.hpp
        src/marked_picture.cpp
        src/marked_picture.hpp
        src/media_images.cpp
        src/media_images.hpp
        src/model_item.cpp
        src/model_item.hpp
        src/player.cpp
        src/player.hpp
        src/preview_link.cpp
        src/preview_link.hpp
        src/unit_result.cpp
        src/voice_input.cpp
        src/voice_input.hpp
    QML_FILES
        qml/AboutView.qml
        qml/ChecklistQuestion.qml
        qml/ChecklistView.qml
        qml/InputField.qml
        qml/DrawingPanel.qml
        qml/FeedbackView.qml
        qml/GestureSurface.qml
        qml/HelpPanel.qml
        qml/InstructionPanel.qml
        qml/Logo.qml
        qml/LookPanel.qml
        qml/Main.qml
        qml/ManualView.qml
        qml/MessageBox.qml
        qml/MessageWindow.qml
        qml/NoteBox.qml
        qml/OperatorNotes.qml
        qml/Panel.qml
        qml/PanelButton.qml
        qml/PictureView.qml
        qml/PlaceView.qml
        qml/StepBar.qml
        qml/StepButton.qml
        qml/StepList.qml
        qml/Theme.qml
        qml/ToolList.qml
        qml/VideoView.qml
)
target_include_directories(instructor_tablet_ui PUBLIC src)
target_link_libraries(instructor_tablet_ui
    PUBLIC
        instructor_compile_options
        instructor::checklists
        instructor::core
        instructor::feedback
        instructor::viewer
        instructor_sound_and_video
        instructor_voice_control
        instructor_drawing_pages
        instructor_manual
        instructor_shop_place
        Qt6::Network
        Qt6::Quick
        VTK::GUISupportQtQuick
    PRIVATE
        instructor_about
        instructor_program_icon
        instructor::cad
        instructor::motion
        Qt6::Concurrent
)

# Qt turns the .qml files into C++. The optimizer finds unreachable code there, in Qt's own headers.
target_compile_options(instructor_tablet_ui PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/wd4702>)

qt_add_executable(instructor_tablet src/main.cpp)
set_target_properties(instructor_tablet PROPERTIES
    OUTPUT_NAME "SparkAssemblerOperator"
    WIN32_EXECUTABLE ON
)
target_link_libraries(instructor_tablet
    PRIVATE
        instructor_tablet_ui
        instructor_tablet_uiplugin
        instructor_about
        instructor_graphics_check
        instructor_program_icon
        instructor_startup_screen
        Qt6::QuickControls2
)
instructor_describe_program(instructor_tablet operator "SparkAssemblerOperator.exe" "Spark Assembler Operator")
