add_library(instructor_viewer STATIC
    include/instructor/viewer/explode.hpp
    include/instructor/viewer/model_view.hpp
    src/explode.cpp
    src/model_view.cpp
)
add_library(instructor::viewer ALIAS instructor_viewer)

target_include_directories(instructor_viewer PUBLIC include)
target_link_libraries(instructor_viewer
    PUBLIC
        instructor::core
        VTK::CommonCore
        VTK::RenderingCore
    PRIVATE
        spark3d::assembly
        spark3d::io
        VTK::CommonDataModel
        VTK::InteractionStyle
        VTK::RenderingOpenGL2
)
vtk_module_autoinit(TARGETS instructor_viewer MODULES VTK::InteractionStyle VTK::RenderingCore VTK::RenderingOpenGL2)
