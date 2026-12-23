# Beatgrid's build. CMake doesn't compile anything itself: it reads this file and writes build
# instructions for a real build tool (here Ninja), which then calls the compiler.

cmake_minimum_required(VERSION 3.25)
project(beatgrid VERSION 0.1.0 DESCRIPTION "A C++ library that listens to music" LANGUAGES CXX)

# Only build the tests when Beatgrid is the main project, not when another project pulls it in.
option(BEATGRID_BUILD_TESTS "Build Beatgrid's unit tests" ${PROJECT_IS_TOP_LEVEL})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)  # plain standard C++, no compiler-specific dialect
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # lets editors (VS Code, CLion) understand the code

# ---- the library -------------------------------------------------------------------------------
add_library(beatgrid
  src/version.cpp
)
add_library(beatgrid::beatgrid ALIAS beatgrid)

# Public headers live in include/beatgrid/, so users write #include <beatgrid/version.hpp>.
target_include_directories(beatgrid PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
target_compile_definitions(beatgrid PRIVATE BEATGRID_VERSION="${PROJECT_VERSION}")

# Strict warnings, only for our own code: treat sloppy code as a bug early.
target_compile_options(beatgrid PRIVATE
  $<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow>
)

# ---- tests -------------------------------------------------------------------------------------
if(BEATGRID_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
