# Small programs for the developers. They are not part of the product.
add_executable(instructor_model_info model_info.cpp)
target_link_libraries(instructor_model_info PRIVATE instructor_compile_options instructor::cad)

add_executable(instructor_make_sample make_sample.cpp)
target_link_libraries(instructor_make_sample PRIVATE instructor_compile_options instructor::core spark3d::io)

add_executable(instructor_publish_project publish.cpp)
target_link_libraries(instructor_publish_project PRIVATE instructor_compile_options instructor::publish)
add_dependencies(instructor_publish_project instructor_browser_viewer)

add_executable(instructor_tool_pictures tool_pictures.cpp)
target_link_libraries(instructor_tool_pictures PRIVATE instructor_compile_options instructor::tools instructor::viewer)
