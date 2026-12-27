#pragma once

#include "app.h"

namespace iconsequence::test {

// Whether the tests run on a computer of GitHub.
inline bool isAtGitHub()
{
    return juce::SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", {}).isNotEmpty();
}

} // namespace iconsequence::test
