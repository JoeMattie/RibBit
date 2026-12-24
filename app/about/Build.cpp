#include "Build.h"

#include <BuildInfo.h>

namespace iconsequence {

Build thisBuild()
{
    return {.version = buildinfo::version, .commit = buildinfo::commit, .hasChanges = buildinfo::hasChanges};
}

juce::String describe(const Build& build)
{
    constexpr int shortCommit = 7;
    return "Version " + build.version + ", commit " + build.commit.substring(0, shortCommit) +
           (build.hasChanges ? " with changes" : "");
}

juce::Result save(const Build& build, const juce::File& file)
{
    const auto text = "version=" + build.version + "\ncommit=" + build.commit +
                      "\nchanged=" + (build.hasChanges ? "yes" : "no") + "\n";

    file.deleteFile();
    juce::FileOutputStream stream{file};
    if (stream.openedOk() && stream.writeText(text, false, false, "\n")) {
        stream.flush();
        return stream.getStatus();
    }
    return juce::Result::fail("Could not write " + file.getFullPathName());
}

} // namespace iconsequence
