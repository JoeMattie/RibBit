#include "SongEntries.h"
#include "../shell/LastInput.h"
#include "Paths.h"

namespace iconsequence {

namespace {
using Row = SongBrowser::Row;

int clicksInApp()
{
    return juce::Desktop::getInstance().getMouseButtonClickCounter();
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
    return row.name + ", saved " + timeSaved(row) + (browser.isOpenSong(row) ? ", open now" : "");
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
