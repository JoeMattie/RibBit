#pragma once

#include "DeskRig.h"

namespace iconsequence::test {

// A file that a link leads to, and that nothing may change.
class LinkedFile {
public:
    LinkedFile(const juce::File& fileToKeep, const juce::File& linkToMake) : file(fileToKeep), link(linkToMake)
    {
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(link.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes, sizeof(bytes)));
        canMakeLinks = file.createSymbolicLink(link, false);
        if (!canMakeLinks)
            MESSAGE("Not tested, because this computer does not let the app make a link");
    }

    bool isAsBefore() const
    {
        // Not with loadFileAsData(), which expects as many bytes as the link itself has. On Windows it has none.
        const auto isWhole = [](const juce::File& name) {
            juce::FileInputStream file{name};
            juce::MemoryBlock now;
            return file.openedOk() && file.readIntoMemoryBlock(now) == sizeof(bytes) &&
                   now == juce::MemoryBlock{bytes, sizeof(bytes)};
        };
        return link.isSymbolicLink() && isWhole(link) && isWhole(file);
    }

    bool canMakeLinks = false; // Windows allows it only to some people.

private:
    static constexpr char bytes[] = "A song\r\nwith \0 and \xff in it";
    const juce::File file, link;
};

} // namespace iconsequence::test
