include(FetchContent)

# GoogleTest, pinned to a release tarball with its SHA-256 (research R12).
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

file(GLOB GT_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp)
add_executable(gt_tests ${GT_TEST_SOURCES})
target_include_directories(gt_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gt_tests PRIVATE gt_dsp gt_common GTest::gtest_main)
gt_enable_warnings(gt_tests)
gtest_discover_tests(gt_tests)
