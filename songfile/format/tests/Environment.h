#pragma once

#include <string>

namespace iconsequence::test {

/// What the person who runs the tests has set, or nothing.
std::string environmentText(const char* name);
double fromEnvironment(const char* name, double normal);

/// Whether the tests write how far they are, so that the output says where the program was when it stopped. Always on
/// Windows, and elsewhere with ICONSEQUENCE_PROGRESS=1.
bool showsProgress();

} // namespace iconsequence::test
