#include "SongList.h"
#include "Paths.h"

namespace iconsequence {

namespace {
constexpr int rowPadding = 12;
constexpr int savedWidth = 150;
constexpr int openMarkWidth = 60;
} // namespace

SongList::SongList(SongDesk& songDesk) : desk(songDesk)
{
    setTitle("Your songs");
    list.setTitle("Your songs, newest first");
    list.setModel(this);
    list.setRowHeight(look::size::touchTarget);
    list.setColour(juce::ListBox::backgroundColourId, look::colour::page);
    list.setColour(juce::ListBox::outlineColourId, look::colour::divider);
    list.setOutlineThickness(1);
    addAndMakeVisible(list);
}

SongList::~SongList()
{
    list.setModel(nullptr);
}

std::optional<juce::File> SongList::chosen() const
{
    const auto row = list.getSelectedRow();
    return juce::isPositiveAndBelow(row, static_cast<int>(songs.size()))
               ? std::optional{songs[static_cast<size_t>(row)].file}
               : std::nullopt;
}

void SongList::refresh()
{
    const auto before = chosen();
    songs.clear();
    for (const auto& song : desk.songs()) {
        const auto file = fileOf(song.file);
        songs.push_back({file, timeOf(song.changed).toString(true, true, false), file == desk.file()});
    }
    list.updateContent();
    const auto same = std::ranges::find_if(songs, [&](const Row& song) { return song.file == before; });
    if (same != songs.end())
        list.selectRow(static_cast<int>(same - songs.begin()));
    else
        list.deselectAllRows();
    list.repaint();
    tellScreenReader();
    onChoose();
}

// The text is only painted, and it can change while somebody waits for the songs.
void SongList::tellScreenReader()
{
    const auto text = songs.empty() ? textWithoutSongs() : juce::String{};
    if (std::exchange(textInList, text) == text)
        return;
    list.setDescription(text);
    if (isShowing() && text.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

juce::String SongList::getNameForRow(int row)
{
    if (!juce::isPositiveAndBelow(row, getNumRows()))
        return {};
    const auto& song = songs[static_cast<size_t>(row)];
    return song.file.getFileNameWithoutExtension() + ", saved " + song.saved + (song.isOpen ? ", open now" : "");
}

void SongList::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isChosen)
{
    if (!juce::isPositiveAndBelow(row, getNumRows()))
        return;
    const auto& song = songs[static_cast<size_t>(row)];
    auto area = juce::Rectangle{width, height};
    if (isChosen) {
        g.setColour(look::colour::active);
        g.fillRect(area);
    } else {
        g.setColour(look::colour::divider);
        g.fillRect(area.removeFromBottom(1));
    }

    area.reduce(rowPadding, 0);
    const auto quiet = isChosen ? look::colour::textOnActive : look::colour::textQuiet;
    g.setColour(quiet);
    g.setFont(look::font::label());
    g.drawText(song.saved, area.removeFromRight(savedWidth), juce::Justification::centredRight);
    if (song.isOpen)
        g.drawText("Open now", area.removeFromRight(openMarkWidth), juce::Justification::centredRight);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(song.file.getFileNameWithoutExtension(), area, juce::Justification::centredLeft);
}

void SongList::paintOverChildren(juce::Graphics& g)
{
    if (!songs.empty())
        return;
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    g.drawFittedText(textWithoutSongs(), getLocalBounds().reduced(look::size::touchTarget),
                     juce::Justification::centred, 3);
}

juce::String SongList::textWithoutSongs() const
{
    if (const auto unreadable = desk.unreadableSongsFolder(); unreadable != juce::File{})
        return "The folder with your songs cannot be read:\n" + unreadable.getFullPathName();
    if (desk.isLookingForOldSongs())
        return juce::String::fromUTF8("Looking for your songs\xe2\x80\xa6\nYou can work meanwhile.");
    const auto start = juce::String{"No songs here yet.\nThe songs you save are kept in\n"};
    if (desk.isSongsFolderBesideTheApp())
        return start + "the folder Songs beside the app";
    const auto folder = desk.songsFolder();
    // Such as Documents/RibBit/Songs. The way to the documents is long, and people know it.
    return start + folder.getRelativePathFrom(folder.getParentDirectory().getParentDirectory().getParentDirectory());
}

void SongList::resized()
{
    list.setBounds(getLocalBounds());
}

} // namespace iconsequence
