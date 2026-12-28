#include "MovedNote.h"

namespace iconsequence {

namespace {
constexpr int noteLineHeight = 20;
const juce::String dots = juce::String::fromUTF8("\xe2\x80\xa6");

struct Line {
    juce::String name, words, otherName = {}, lastWords = {};

    juce::String whole() const { return name + words + otherName + lastWords; }
};

int widthOf(const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(look::font::body(), text);
}

juce::String fitted(Line line, int width)
{
    while (widthOf(line.whole()) > width) {
        auto& longer = widthOf(line.name) > widthOf(line.otherName) ? line.name : line.otherName;
        const auto letters = longer.upToLastOccurrenceOf(dots, false, false);
        if (letters.length() < 2)
            break;
        longer = letters.dropLastCharacters(1).trimEnd() + dots;
    }
    return line.whole();
}

Line wordsFor(const SaveProblem& problem, const juce::String& folder)
{
    if (problem.trouble == SaveTrouble::driveIsNotSafe)
        return {{}, "RibBit can't move files safely on this drive."};
    if (!problem.reason)
        return {{}, toText(problem.error.message)};
    switch (*problem.reason) {
    case DiskResult::inUse:
        return {{}, "Another program is using it."};
    case DiskResult::notAllowed:
        return {{}, "RibBit isn't allowed to change this folder."};
    case DiskResult::otherDrive:
        return {folder, " is on another drive."};
    case DiskResult::missing:
        return {{}, "The song is not there any more."};
    case DiskResult::unreachable:
        return {{}, "Its folder or drive is not there any more."};
    default:
        return {{}, "The drive reported an error."};
    }
}
} // namespace

juce::StringArray MovedNote::linesFor(const SongBrowser::Moved& moved, int width)
{
    if (!moved.whyNot)
        return {fitted({moved.song,
                        moved.files > 1 ? " (" + juce::String{moved.files} + " versions) is in " : juce::String{" is in "},
                        moved.folder, " now."},
                       width)};
    if (moved.whyNot->reason == DiskResult::taken)
        return {fitted({moved.folder, " already has a song named ", moved.song, "."}, width), "Nothing was moved."};
    return {fitted({moved.song, " was not moved."}, width), fitted(wordsFor(*moved.whyNot, moved.folder), width)};
}

void MovedNote::show(const std::optional<SongBrowser::Moved>& newest)
{
    moved = newest;
    setVisible(moved.has_value());
    const auto text = moved ? linesFor(*moved, std::numeric_limits<int>::max()).joinIntoString(" ") : juce::String{};
    if (getTitle() == text)
        return;
    setTitle(text);
    setTooltip(text);
    repaint();
    if (isShowing() && text.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

void MovedNote::paint(juce::Graphics& g)
{
    if (!moved)
        return;
    const auto lines = linesFor(*moved, getWidth());
    auto area = getLocalBounds().withSizeKeepingCentre(getWidth(), lines.size() * noteLineHeight);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    for (const auto& line : lines)
        g.drawText(line, area.removeFromTop(noteLineHeight), juce::Justification::centredLeft);
}

} // namespace iconsequence
