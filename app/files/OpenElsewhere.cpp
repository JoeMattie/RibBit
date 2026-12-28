#include "OpenElsewhere.h"
#include "Question.h"

#include <algorithm>

namespace iconsequence {

LeadsToOpenSong OpenElsewhere::has(Disk& disk, const std::filesystem::path& file) const
{
    if (std::ranges::find(unanswered, file) != unanswered.end())
        return LeadsToOpenSong::yes;
    auto found = unanswered.empty() ? LeadsToOpenSong::no : LeadsToOpenSong::nobodyKnows;
    for (const auto& open : files) {
        const auto leads = leadsToOpenSong(disk, file, open);
        if (leads == LeadsToOpenSong::yes)
            return leads;
        if (leads == LeadsToOpenSong::nobodyKnows)
            found = leads;
    }
    return found;
}

LeadsToOpenSong OpenElsewhere::hasOnceAnswered(Disk& disk, const std::filesystem::path& file) const
{
    const auto found = has(disk, file);
    if (found != LeadsToOpenSong::nobodyKnows || unanswered.empty())
        return found;
    OpenElsewhere all{.place = place, .files = files};
    for (const auto& path : unanswered)
        all.files.push_back(disk.resolved(path));
    return all.has(disk, file);
}

std::optional<OpenElsewhere::Hit> OpenElsewhere::firstOf(Disk& disk, const std::vector<FileStep>& steps) const
{
    for (const auto& step : steps)
        for (const auto& file : {step.file, step.newFile})
            if (const auto isIt = file.empty() ? LeadsToOpenSong::no : has(disk, file); isIt != LeadsToOpenSong::no)
                return Hit{file, isIt};
    return std::nullopt;
}

OpenElsewhere::Sorted OpenElsewhere::sorted(Disk& disk, const std::vector<FileStep>& steps) const
{
    Sorted all;
    for (const auto& step : steps) {
        const auto isIt = has(disk, step.file);
        const auto why = questions::isOpenIn("It", place, isIt == LeadsToOpenSong::yes).toStdString();
        if (isIt == LeadsToOpenSong::no)
            all.steps.push_back(step);
        else
            all.stay.push_back({step, {SaveTrouble::other, {ErrorKind::refused, why}}});
    }
    return all;
}

} // namespace iconsequence
