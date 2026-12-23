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
  test_version.cpp
)
target_link_libraries(beatgrid_tests PRIVATE beatgrid::beatgrid GTest::gtest_main)

# Register each TEST() with CTest, so `ctest` can run, list and filter them one by one.
include(GoogleTest)
gtest_discover_tests(beatgrid_tests)
