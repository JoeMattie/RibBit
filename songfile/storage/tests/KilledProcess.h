#pragma once

#include <chrono>
#include <filesystem>
#include <string>

namespace iconsequence::test {

/// For tests that kill a real process. It is this program again, and runs one test case that is skipped otherwise.

/// Runs this test case in a process of its own, with `folder` as its current folder. Kills it this long after it has
/// called timeStartsNow(), and returns when it is gone. The test fails when the process ends by itself.
void killTestCase(const std::string& name, const std::filesystem::path& folder, std::chrono::microseconds after);

/// Whether this is such a process.
bool willBeKilled();

/// Starting a program takes a while on Windows, so it says itself when it begins with what the test is about.
void timeStartsNow();

} // namespace iconsequence::test
