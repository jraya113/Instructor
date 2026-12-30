# Builds the copied Spark3D modules without changing them.

# The modules link this target for their compiler options.
add_library(spark3d_compile_options INTERFACE)
target_link_libraries(spark3d_compile_options INTERFACE instructor_compile_options)

add_subdirectory(package)
add_subdirectory(process)
add_subdirectory(kernel)
add_subdirectory(io)
add_subdirectory(assembly)
