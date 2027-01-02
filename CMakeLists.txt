cmake_minimum_required(VERSION 3.28)

# In the code, the project keeps the name that it had until Trial 11. Users see Spark Assembler. See docs/names.md.
project(
    Instructor
    VERSION 2027.1.1 # Year, month and build in that month, without zeros in front. The only place for it, see docs/versions.md.
    DESCRIPTION "Work instructions for assembly, made from 3D models"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Every target of this project links this one. Warnings are errors.
add_library(instructor_compile_options INTERFACE)
if(MSVC)
    target_compile_options(instructor_compile_options INTERFACE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus /external:W0)
    target_compile_definitions(instructor_compile_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(instructor_compile_options INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

find_package(OpenCASCADE CONFIG REQUIRED)
find_package(VTK CONFIG REQUIRED COMPONENTS
    CommonCore CommonDataModel GUISupportQt GUISupportQtQuick InteractionStyle RenderingCore RenderingOpenGL2)
find_package(Qt6 REQUIRED COMPONENTS Core Concurrent Gui Network Widgets OpenGLWidgets Svg Pdf Qml Quick QuickControls2 Multimedia MultimediaWidgets Test)
find_package(assimp CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(whisper CONFIG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(GTest CONFIG REQUIRED)

qt_standard_project_setup(REQUIRES 6.8)

include(cmake/QtInBuildFolder.cmake)
include(cmake/Cadmpeg.cmake)
include(cmake/BrowserViewer.cmake)
include(cmake/SpeechModel.cmake)
include(cmake/ProgramDescription.cmake)

enable_testing()

add_subdirectory(third_party/spark3d)
add_subdirectory(src/core)
add_subdirectory(src/checklists)
add_subdirectory(src/feedback)
add_subdirectory(src/spark)
add_subdirectory(src/cad)
add_subdirectory(src/viewer)
add_subdirectory(src/media)
add_subdirectory(src/drawings)
add_subdirectory(src/tools)
add_subdirectory(src/assistant)
add_subdirectory(src/motion)
add_subdirectory(src/flexible)
add_subdirectory(src/publish)
add_subdirectory(src/share)
add_subdirectory(src/voice)
add_subdirectory(apps/shared)
add_subdirectory(apps/desktop)
add_subdirectory(apps/tablet)
add_subdirectory(tools)
add_subdirectory(tests)
