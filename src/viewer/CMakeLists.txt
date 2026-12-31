add_library(instructor_viewer STATIC
    include/instructor/viewer/drag_points.hpp
    include/instructor/viewer/model_painter.hpp
    include/instructor/viewer/model_picture.hpp
    include/instructor/viewer/model_view.hpp
    src/bent_part.cpp
    src/bent_part.hpp
    src/drag_points.cpp
    src/model_painter.cpp
    src/model_picture.cpp
    src/model_view.cpp
    src/part_lines.cpp
    src/part_lines.hpp
    src/part_shape.cpp
    src/part_shape.hpp
    src/window_jpeg.cpp
    src/window_jpeg.hpp
)
add_library(instructor::viewer ALIAS instructor_viewer)

target_include_directories(instructor_viewer PUBLIC include)
target_link_libraries(instructor_viewer
    PUBLIC
        instructor::core
        instructor::flexible
        VTK::CommonCore
        VTK::CommonDataModel
        VTK::RenderingCore
    PRIVATE
        spark3d::io
        VTK::FiltersSources
        VTK::IOImage
        VTK::InteractionStyle
        VTK::RenderingOpenGL2
)
vtk_module_autoinit(TARGETS instructor_viewer MODULES VTK::InteractionStyle VTK::RenderingCore VTK::RenderingOpenGL2)
