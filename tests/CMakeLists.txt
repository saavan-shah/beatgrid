# GoogleTest is downloaded at a pinned version the first time you configure, so nobody needs to
# install it by hand and every machine (yours, CI) tests with exactly the same version.
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
  URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(beatgrid_tests
  test_audio.cpp
  test_mp3.cpp
  test_resample.cpp
  test_version.cpp
  test_wav.cpp
)
target_link_libraries(beatgrid_tests PRIVATE beatgrid::beatgrid GTest::gtest_main)
target_include_directories(beatgrid_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Tests find their audio files (tests/data/) through this path, wherever the build folder is.
target_compile_definitions(beatgrid_tests PRIVATE BEATGRID_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")

# Register each TEST() with CTest, so `ctest` can run, list and filter them one by one.
include(GoogleTest)
gtest_discover_tests(beatgrid_tests)
