# Builds the copied Spark3D modules without changing them.

# The modules link this target for their compiler options.
add_library(spark3d_compile_options INTERFACE)
target_link_libraries(spark3d_compile_options INTERFACE instructor_compile_options)

add_subdirectory(package)
add_subdirectory(process)
add_subdirectory(kernel)
add_subdirectory(io)
add_subdirectory(assembly)
add_subdirectory(voice)

# Of the module "generators", only the library of standard parts is here, so its own build file does not fit.
file(GLOB _library_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generators/src/*.cpp")
add_library(spark3d_generators STATIC ${_library_sources})
add_library(spark3d::generators ALIAS spark3d_generators)
target_include_directories(spark3d_generators PUBLIC generators/include)
target_link_libraries(spark3d_generators PUBLIC spark3d_compile_options spark3d::kernel)
