#include <gtest/gtest.h>

#include "beatgrid/version.hpp"

// The first test proves the whole chain works: CMake configures, Ninja builds the library and
// this test program, the test links against the library, and CTest runs it.
TEST(Version, MatchesTheProjectVersion) { EXPECT_EQ(beatgrid::version(), "0.1.0"); }
