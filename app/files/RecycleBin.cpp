#include "RecycleBin.h"
#include "Paths.h"

namespace iconsequence {

bool moveToRecycleBin(const std::filesystem::path& file)
{
    std::error_code error;
    const auto leadsNowhere =
        !std::filesystem::exists(file, error) && !error && std::filesystem::is_symlink(file, error);
    return leadsNowhere ? std::filesystem::remove(file, error) : letSystemRecycle(file);
}

#if !JUCE_WINDOWS
bool letSystemRecycle(const std::filesystem::path& file)
{
    return fileOf(file).moveToTrash(); // A Mac says so itself when a file cannot go there.
}
#endif

} // namespace iconsequence
