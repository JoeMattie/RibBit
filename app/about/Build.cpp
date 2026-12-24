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

    const auto failure = juce::Result::fail("Could not write " + file.getFullPathName());
    if (file.isDirectory())
        return failure;

    juce::TemporaryFile temporary{file};
    {
        juce::FileOutputStream stream{temporary.getFile()};
        if (!stream.openedOk() || !stream.writeText(text, false, false, "\n"))
            return failure;
        stream.flush();
        if (stream.getStatus().failed())
            return failure;
    }

    juce::MemoryBlock written;
    const juce::MemoryBlock expected{text.toRawUTF8(), text.getNumBytesAsUTF8()};
    if (! temporary.getFile().loadFileAsData(written) || written != expected)
        return failure;

    return temporary.overwriteTargetFileWithTemporary() ? juce::Result::ok() : failure;
}

} // namespace iconsequence
