#include "HomeNews.h"
#include "Paths.h"

namespace iconsequence {

namespace {
const juce::String toldSetting = "files.toldAboutHome";

juce::StringArray toldIn(const juce::PropertySet& settings)
{
    return juce::StringArray::fromLines(settings.getValue(toldSetting));
}

juce::String nameOf(WhyDocuments why)
{
    switch (why) { // They are in the settings of every release, so none may change.
    case WhyDocuments::maybeInsideZip:
        return "maybeInsideZip";
    case WhyDocuments::withoutItsFiles:
        return "withoutItsFiles";
    case WhyDocuments::amongPrograms:
        return "amongPrograms";
    case WhyDocuments::pathTooLong:
        return "pathTooLong";
    case WhyDocuments::cannotWrite:
        return "cannotWrite";
    case WhyDocuments::notOnWindows:
    case WhyDocuments::insideZip:
    case WhyDocuments::asAdministrator:
        break;
    }
    return {};
}
} // namespace

std::vector<HomeNews> newsAboutHome(const AppFolders& folders, const juce::PropertySet& settings)
{
    const auto& home = folders.found;
    if (folders.home == juce::File{} || home.whyDocuments == WhyDocuments::notOnWindows)
        return {};
    std::vector<HomeNews> news;
    if (home.whyDocuments == WhyDocuments::insideZip) {
        news.push_back({questions::startedInsideZip(folders), {}});
    } else if (home.whyDocuments && home.whyDocuments != WhyDocuments::asAdministrator) {
        // Each folder of the app has its own reason. Nobody has to hear it at each start, because it stays as it is.
        const auto name = nameOf(*home.whyDocuments) + " " + fileOf(home.app).getFullPathName();
        if (!toldIn(settings).contains(name))
            news.push_back({questions::songsAreInDocuments(*home.whyDocuments, folders), name});
    }
    if (!home.canWrite)
        news.push_back({questions::cannotWriteBesideTheApp(folders), {}});
    if (home.isOfOtherPerson || home.whyDocuments == WhyDocuments::asAdministrator)
        news.push_back({questions::startedAsAdministrator(folders), {}});
    return news;
}

void rememberTold(juce::PropertySet& settings, const HomeNews& news)
{
    auto told = toldIn(settings);
    if (news.onceAs.isEmpty() || !told.addIfNotAlreadyThere(news.onceAs))
        return;
    settings.setValue(toldSetting, told.joinIntoString("\n"));
}

} // namespace iconsequence
