// Beatgrid's version, so programs using the library can check which one they got.
#pragma once

#include <string_view>

namespace beatgrid {

// The library version, e.g. "0.1.0". Set once, in CMakeLists.txt.
std::string_view version() noexcept;

}  // namespace beatgrid
