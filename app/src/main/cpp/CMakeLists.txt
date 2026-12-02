cmake_minimum_required(VERSION 3.28)
project(gtnative_app LANGUAGES C CXX)

# Same DSP sources as the host build; native/engine is the only Android-specific code.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../native native)

# gt_engine is an object library so its JNI symbols always end up in the shared library.
add_library(gtnative SHARED $<TARGET_OBJECTS:gt_engine>)
target_link_libraries(gtnative PRIVATE gt_engine)
