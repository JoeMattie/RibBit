#include "OpenElsewhere.h"

namespace iconsequence {

LeadsToOpenSong OpenElsewhere::has(Disk& disk, const std::filesystem::path& file) const
{
    auto found = LeadsToOpenSong::no;
    for (const auto& open : files) {
        const auto leads = leadsToOpenSong(disk, file, open);
        if (leads == LeadsToOpenSong::yes)
            return leads;
        if (leads == LeadsToOpenSong::nobodyKnows)
            found = leads;
    }
    return found;
}

} // namespace iconsequence
