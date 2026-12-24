#pragma once

#include <string>

namespace iconsequence::test {

/// What the person who runs the tests has set, or nothing.
std::string environmentText(const char* name);
double fromEnvironment(const char* name, double normal);

} // namespace iconsequence::test
