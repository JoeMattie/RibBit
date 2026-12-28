#include "SongEntries.h"
#include "../shell/LastInput.h"
#include "Paths.h"
#include "songfile/storage/VersionName.h"

namespace iconsequence {

namespace {
using Row = SongBrowser::Row;

int clicksInApp()
{
    return juce::Desktop::getInstance().getMouseButtonClickCounter();
}

// "v3" for "Night bus v3", and "3" for "Night bus (3)". Empty for a name without a version.
juce::String versionIn(const std::filesystem::path& file)
{
    const auto name = textOf(file.stem());
    const auto version = versionOf(name, {});
    if (version.sign.empty())
        return {};
    return toText(name.substr(version.song.size())).trimCharactersAtStart(" _-.([{").trimCharactersAtEnd(")]}");
}

juce::String saved(const Row& song, bool withTime)
{
    return song.changed ? timeOf(*song.changed).toString(true, withTime, false) : juce::String{"no date"};
}
} // namespace

bool EntryClicks::mayChoose(const juce::MouseEvent& click, const std::filesystem::path& entry, int visit)
{
    const auto isSoon = isWithinDoubleClick(std::exchange(clickedAt, juce::Time::getMillisecondCounter()));
    const auto isFirst = click.getNumberOfClicks() == 1;
    if (isFirst)
        visitOfFirstClick = visit;
    else if (isSoon && visitOfFirstClick != visit)
        return false;
    if (isFirst && !entry.empty())
        firstClick = {entry, clicksInApp()};
    return true;
}

bool EntryClicks::isDoubleClickOn(const std::filesystem::path& entry) const
{
    return !entry.empty() && firstClick == Click{entry, clicksInApp() - 1};
}

const Row* entryOf(const std::vector<Row>& entries, const std::filesystem::path& path)
{
    const auto found = std::ranges::find(entries, path, &Row::path);
    return found != entries.end() ? &*found : nullptr;
}

juce::String textForScreenReader(const SongBrowser& browser, const Row& row)
{
    if (row.kind == Row::Kind::above)
        return "Folder above";
    if (row.where.isNotEmpty())
        return row.name + ", " + row.where;
    if (row.kind != Row::Kind::song)
        return row.name + (row.kind == Row::Kind::folder ? ", folder" : ", drive");
    const auto mark = openMark(browser, row);
    juce::StringArray parts{row.name, versionsOf(row), "saved " + timeSaved(row),
                            mark.substring(0, 1).toLowerCase() + mark.substring(1)};
    parts.removeEmptyStrings();
    return parts.joinIntoString(", ");
}

juce::String openMark(const SongBrowser& browser, const Row& song)
{
    const auto open = browser.openFileIn(song), other = browser.otherFileIn(song);
    const auto& file = open.empty() ? other : open;
    if (file.empty())
        return {};
    const auto inOtherPlace = " in " + questions::letterOf(browser.placeOfOther());
    const auto isNewest = file == song.path;
    const auto version = versionIn(file);
    auto mark = isNewest ? juce::String{"Open"} : (version.isEmpty() ? "Older version" : version) + " open";
    if (open.empty())
        mark += inOtherPlace;
    else if (isNewest)
        mark += " now";
    if (!open.empty() && !other.empty()) {
        const auto otherVersion = versionIn(other);
        return mark + ", " + (otherVersion.isEmpty() ? "another version" : otherVersion) + inOtherPlace;
    }
    const auto newest = versionIn(song.path);
    return isNewest || newest.isEmpty() ? mark : mark + ", newest " + newest;
}

juce::String versionsOf(const Row& song)
{
    return song.versions.empty() ? juce::String{} : juce::String{song.versions.size()} + " versions";
}

juce::String timeSaved(const Row& song)
{
    return saved(song, true);
}

juce::String daySaved(const Row& song)
{
    return saved(song, false);
}

void drawMessage(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& message)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    g.drawFittedText(message, area.reduced(look::size::touchTarget), juce::Justification::centred, 4);
}

void tellScreenReader(juce::Component& entries, const juce::String& message)
{
    if (entries.getDescription() == message)
        return;
    entries.setDescription(message);
    if (entries.isShowing() && message.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(message, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

} // namespace iconsequence
