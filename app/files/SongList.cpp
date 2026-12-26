#include "SongList.h"
#include "FolderText.h"
#include "Paths.h"

#include <unordered_set>

namespace iconsequence {

namespace {
constexpr int rowPadding = 12;
constexpr int savedWidth = 150;
constexpr int openMarkWidth = 60;
constexpr int nameHeight = 22; // In a row that shows a folder below the name.
constexpr int folderHeight = 14;
constexpr int belowHeight = 44; // Two lines.

juce::String nameOf(const FoundSong& song)
{
    return fileOf(song.file).getFileNameWithoutExtension();
}

juce::String savedText(const FoundSong& song)
{
    return timeOf(song.changed).toString(true, true, false);
}
} // namespace

SongList::SongList(SongDesk& songDesk, SongFinder& songFinder) : desk(songDesk), finder(songFinder)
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

const FoundSong* SongList::songAt(int row) const
{
    return juce::isPositiveAndBelow(row, static_cast<int>(songs.size())) ? &songs[static_cast<size_t>(row)] : nullptr;
}

int SongList::rowOf(const std::filesystem::path& song) const
{
    const auto found = std::ranges::find(songs, song, &FoundSong::file);
    return found == songs.end() ? -1 : static_cast<int>(found - songs.begin());
}

std::optional<juce::File> SongList::chosen() const
{
    const auto* song = songAt(list.getSelectedRow());
    return song != nullptr ? std::optional{fileOf(song->file)} : std::nullopt;
}

void SongList::refresh()
{
    if (songs != finder.songs()) {
        const auto row = list.getSelectedRow();
        const auto* before = songAt(row);
        const auto chosenSong = before != nullptr ? before->file : std::filesystem::path{};
        const auto isInView = list.getRowPosition(row, true).intersects(list.getLocalBounds());
        songs = finder.songs();
        list.updateContent();
        list.selectRow(rowOf(chosenSong), !isInView); // Somebody who has scrolled on stays where they are.
        shortFolders.clear();
    }
    list.repaint();
    tellScreenReader();
    onChoose();
}

void SongList::listBoxItemClicked(int row, const juce::MouseEvent& click)
{
    if (const auto* song = songAt(row); song != nullptr && click.getNumberOfClicks() == 1)
        firstClick = {song->file, juce::Desktop::getInstance().getMouseButtonClickCounter()};
}

// JUCE looks only at the time and the place. So the first click can have been beside the list, or on another song: next
// to this one, or in this place until songs of a slow folder arrived.
void SongList::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    const auto* song = songAt(row);
    const auto clickBefore = juce::Desktop::getInstance().getMouseButtonClickCounter() - 1;
    if (song == nullptr || firstClick != Click{song->file, clickBefore})
        return;
    list.selectRow(row);
    onOpen();
}

juce::String SongList::folderOfChosen() const
{
    const auto* song = songAt(list.getSelectedRow());
    if (song == nullptr)
        return {};
    const auto folder = song->file.parent_path();
    if (std::ranges::all_of(songs, [&](const FoundSong& each) { return each.file.parent_path() == folder; }))
        return {};
    return song->isInSongsFolder ? folderText(desk.songsFolder(), home) : folderOf(*song);
}

juce::String SongList::folderOf(const FoundSong& song) const
{
    return song.isInSongsFolder ? juce::String{} : folderText(fileOf(song.file).getParentDirectory(), home);
}

juce::String SongList::shortFolderOf(const FoundSong& song, int width)
{
    if (shortFolders.empty()) {
        folders = juce::StringArray{folderText(desk.songsFolder(), home)};
        std::unordered_set<std::filesystem::path::string_type> known;
        for (const auto& each : songs)
            if (known.insert(each.file.parent_path().native()).second)
                folders.add(folderOf(each));
    }
    const auto folder = folderOf(song);
    const auto [place, isNew] = shortFolders.try_emplace({folder, width});
    if (isNew)
        place->second = shortFolderText(folder, folders, [width](const juce::String& text) {
            return juce::GlyphArrangement::getStringWidth(look::font::label(), text) <= static_cast<float>(width);
        });
    return place->second;
}

// The text is only painted, and it can change while somebody waits for the songs.
void SongList::tellScreenReader()
{
    const auto text = songs.empty() ? textWithoutSongs() : textAboutUnreadable();
    if (std::exchange(textInList, text) == text)
        return;
    resized();
    list.setDescription(text);
    if (isShowing() && text.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

juce::String SongList::getNameForRow(int row)
{
    const auto* song = songAt(row);
    if (song == nullptr)
        return {};
    return nameOf(*song) + (song->isInSongsFolder ? "" : ", in " + folderOf(*song)) + ", saved " + savedText(*song) +
           (fileOf(song->file) == desk.file() ? ", open now" : "");
}

juce::String SongList::getTooltipForRow(int row)
{
    const auto* song = songAt(row);
    return song == nullptr || song->isInSongsFolder ? juce::String{} : fileOf(song->file).getFullPathName();
}

void SongList::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isChosen)
{
    const auto* song = songAt(row);
    if (song == nullptr)
        return;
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
    g.drawText(savedText(*song), area.removeFromRight(savedWidth), juce::Justification::centredRight);
    if (fileOf(song->file) == desk.file())
        g.drawText("Open now", area.removeFromRight(openMarkWidth), juce::Justification::centredRight);
    if (!song->isInSongsFolder) {
        area = area.withSizeKeepingCentre(area.getWidth(), nameHeight + folderHeight);
        g.drawText(shortFolderOf(*song, area.getWidth()), area.removeFromBottom(folderHeight),
                   juce::Justification::centredLeft);
    }
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(nameOf(*song), area, juce::Justification::centredLeft);
}

void SongList::paintOverChildren(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    if (!songs.empty()) {
        g.setFont(look::font::label());
        g.drawFittedText(textAboutUnreadable(), getLocalBounds().removeFromBottom(belowHeight).reduced(rowPadding, 0),
                         juce::Justification::centredLeft, 2);
        return;
    }
    g.setFont(look::font::body());
    g.drawFittedText(textWithoutSongs(), getLocalBounds().reduced(look::size::touchTarget),
                     juce::Justification::centred, 3);
}

juce::String SongList::textWithoutSongs() const
{
    if (const auto unreadable = textAboutUnreadable(); unreadable.isNotEmpty())
        return unreadable;
    if (desk.isLookingForOldSongs() || !finder.haveSongsFoldersAnswered())
        return juce::String::fromUTF8("Looking for your songs\xe2\x80\xa6\nYou can work meanwhile.");
    const auto start = juce::String{"No songs here yet.\nThe songs you save are kept in\n"};
    if (desk.isSongsFolderBesideTheApp())
        return start + "the folder Songs beside the app";
    const auto folder = desk.songsFolder();
    // Such as Documents/RibBit/Songs. The way to the documents is long, and people know it.
    return start + folder.getRelativePathFrom(folder.getParentDirectory().getParentDirectory().getParentDirectory());
}

juce::String SongList::textAboutUnreadable() const
{
    const auto unreadable = finder.unreadableSongsFolder();
    return unreadable.empty() ? juce::String{}
                              : "The folder with your songs cannot be read:\n" + fileOf(unreadable).getFullPathName();
}

void SongList::resized()
{
    const auto isTextBelow = !songs.empty() && textAboutUnreadable().isNotEmpty();
    list.setBounds(getLocalBounds().withTrimmedBottom(isTextBelow ? belowHeight : 0));
}

} // namespace iconsequence
