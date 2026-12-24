#pragma once

namespace iconsequence {

// Which build of the app this is.
struct Build {
    juce::String version;
    juce::String commit;     // All of it, or "unknown".
    bool hasChanges = false; // Made from source that is not quite the commit.
};

Build thisBuild();

// For people, in About and in their reports. The commit is as short as GitHub shows it.
juce::String describe(const Build&);

// For scripts: version=..., commit=... and changed=yes or no, each on a line of its own.
juce::Result save(const Build&, const juce::File&);

} // namespace iconsequence
