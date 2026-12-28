#include "RecycleBin.h"
#include "Paths.h"

#if !JUCE_WINDOWS
bool iconsequence::moveToRecycleBin(const std::filesystem::path& file)
{
    return fileOf(file).moveToTrash(); // A Mac says so itself when a file cannot go there.
}

void iconsequence::waitUntilFree(const std::filesystem::path&) {}
#endif
