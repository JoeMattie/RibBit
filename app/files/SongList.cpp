#include "SongList.h"
#include "../controls/Icons.h"
#include "../shell/LastInput.h"
#include "Paths.h"

namespace iconsequence {

namespace {
using Kind = SongBrowser::Row::Kind;

constexpr int songRowHeight = 46;
constexpr int rowPadding = 12;
constexpr int spaceBesideScrollBar = 10;
constexpr int scrollBarWidth = 12;
constexpr int iconSize = 16;
constexpr int nameAfterIcon = 24;
constexpr int dateWidth = 136;
constexpr int openMarkWidth = 72;

juce::String savedText(const SongBrowser::Row& song)
{
    return song.changed ? timeOf(*song.changed).toString(true, true, false) : juce::String{"no date"};
}

int widthForName(const SongBrowser::Row& row, int width)
{
    const auto beside = row.kind == Kind::song ? spaceBesideScrollBar + dateWidth + openMarkWidth
                                               : spaceBesideScrollBar + nameAfterIcon;
    return width - rowPadding - beside;
}
} // namespace

SongList::SongList(SongBrowser& songBrowser)
    : browser(songBrowser),
      drag(*list.getViewport(), {.songOn = [this](auto& pressed) { return songOn(pressed); },
                                 .folderAt = [this](auto place) { return folderAt(place); }})
{
    drag.changed = [this] { drag.takesRelease() ? list.repaint() : refresh(); };
    drag.dropped = [this](const auto& song, const auto& folder) {
        if (const auto* onto = rowOf(folder))
            browser.moveSong(song, *onto);
    };
    list.setTitle("Folders and songs");
    list.setModel(this);
    list.setRowHeight(songRowHeight);
    list.setColour(juce::ListBox::backgroundColourId, look::colour::page);
    list.setColour(juce::ListBox::outlineColourId, look::colour::divider);
    list.setOutlineThickness(1);
    list.getViewport()->setScrollBarThickness(scrollBarWidth);
    addAndMakeVisible(list);
}

SongList::~SongList()
{
    list.setModel(nullptr);
}

const SongList::Row* SongList::rowAt(int row) const
{
    return juce::isPositiveAndBelow(row, static_cast<int>(rows.size())) ? &rows[static_cast<size_t>(row)] : nullptr;
}

const SongList::Row* SongList::rowOf(const std::filesystem::path& path) const
{
    const auto found = std::ranges::find(rows, path, &Row::path);
    return found == rows.end() ? nullptr : &*found;
}

int SongList::chosenRow() const
{
    const auto* chosen = browser.chosen();
    const auto* shown = chosen != nullptr ? rowOf(chosen->path) : nullptr;
    return shown == nullptr ? -1 : static_cast<int>(shown - rows.data());
}

std::optional<SongDrag::Song> SongList::songOn(juce::Component& pressed) const
{
    const auto* row = rowAt(list.getRowNumberOfComponent(&pressed));
    if (row == nullptr || row->kind != Kind::song)
        return std::nullopt;
    return SongDrag::Song{row->path, row->name};
}

std::filesystem::path SongList::folderAt(juce::Point<int> place) const
{
    const auto inList = list.getLocalPoint(list.getViewport(), place);
    const auto* row = rowAt(list.getRowContainingPosition(inList.x, inList.y));
    return row != nullptr && !browser.folderBehind(*row).empty() ? row->path : std::filesystem::path{};
}

void SongList::refresh()
{
    const juce::ScopedValueSetter<bool> isBusy{isRefreshing, true};
    // Somebody who has scrolled away from the chosen row stays there while the folder is the same.
    const auto isElsewhere = std::exchange(visit, browser.visits()) != browser.visits();
    const auto wasInView = list.getRowPosition(list.getSelectedRow(), true).intersects(list.getLocalBounds());
    const auto scrolls = isElsewhere || rows.empty() || (wasInView && drag.carried() == nullptr);
    if (rows != browser.rows()) {
        rows = browser.rows();
        list.updateContent();
    }
    if (const auto* carried = drag.carried(); carried != nullptr && rowOf(carried->path) == nullptr)
        drag.stop();
    if (const auto row = chosenRow(); row < 0)
        list.deselectAllRows();
    else if (row != list.getSelectedRow() || scrolls)
        list.selectRow(row, !scrolls);
    list.repaint();
    message = browser.message();
    repaint();
    tellScreenReader();
}

void SongList::focusRows()
{
    list.grabKeyboardFocus();
}

void SongList::selectedRowsChanged(int row)
{
    if (isRefreshing || drag.takesRelease()) // By then the row that was pressed can show another song.
        return;
    const auto* chosen = rowAt(row);
    browser.choose(chosen != nullptr ? chosen->path : std::filesystem::path{});
}

// JUCE looks only at the time and the place. So the first click of a double click can have been on another row, and the
// third one can be in the folder that the second one has opened.
void SongList::listBoxItemClicked(int row, const juce::MouseEvent& click)
{
    if (drag.takesRelease())
        return;
    const auto isSoon = isWithinDoubleClick(std::exchange(clickedAt, juce::Time::getMillisecondCounter()));
    const auto isFirst = click.getNumberOfClicks() == 1;
    if (isFirst)
        visitOfFirstClick = visit;
    else if (isSoon && visitOfFirstClick != visit)
        return list.deselectAllRows();
    if (const auto* clicked = rowAt(row); clicked != nullptr && isFirst)
        firstClick = {clicked->path, juce::Desktop::getInstance().getMouseButtonClickCounter()};
}

void SongList::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    const auto* clicked = rowAt(row);
    const auto clickBefore = juce::Desktop::getInstance().getMouseButtonClickCounter() - 1;
    if (clicked == nullptr || firstClick != Click{clicked->path, clickBefore})
        return;
    list.selectRow(row);
    browser.openChosen();
}

// The text is only painted, and it can change while somebody waits for the drive.
void SongList::tellScreenReader()
{
    if (list.getDescription() == message)
        return;
    list.setDescription(message);
    if (isShowing() && message.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(message, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

juce::String SongList::getNameForRow(int row)
{
    const auto* shown = rowAt(row);
    if (shown == nullptr)
        return {};
    if (shown->kind == Kind::above)
        return "Folder above";
    if (shown->kind != Kind::song)
        return shown->name + (shown->kind == Kind::folder ? ", folder" : ", drive");
    return shown->name + ", saved " + savedText(*shown) + (browser.isOpenSong(*shown) ? ", open now" : "");
}

juce::String SongList::getTooltipForRow(int row)
{
    const auto* shown = rowAt(row);
    if (shown == nullptr)
        return {};
    const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), shown->name);
    return width > widthForName(*shown, list.getVisibleRowWidth()) ? shown->name : juce::String{};
}

void SongList::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isChosen)
{
    const auto* shown = rowAt(row);
    if (shown == nullptr)
        return;
    auto area = juce::Rectangle{width, height};
    if (isChosen) {
        g.setColour(look::colour::active);
        g.fillRect(area);
    } else if (!drag.folderUnder().empty() && shown->path == drag.folderUnder()) {
        g.setColour(look::colour::control);
        g.fillRect(area);
        g.setColour(look::colour::active);
        g.drawRect(area, 2);
    } else {
        g.setColour(look::colour::divider);
        g.fillRect(area.removeFromBottom(1));
    }

    area.removeFromLeft(rowPadding);
    area.removeFromRight(spaceBesideScrollBar);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::textQuiet);
    if (shown->kind == Kind::song) {
        g.setFont(look::font::label());
        g.drawText(savedText(*shown), area.removeFromRight(dateWidth), juce::Justification::centredRight);
        const auto mark = area.removeFromRight(openMarkWidth);
        if (browser.isOpenSong(*shown))
            g.drawText("Open now", mark, juce::Justification::centredRight);
    } else {
        const auto icon = area.removeFromLeft(nameAfterIcon).removeFromLeft(iconSize);
        drawIcon(g, shown->kind == Kind::drive ? Icon::drive : Icon::folder, icon.toFloat());
    }
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(shown->name, area, juce::Justification::centredLeft);
}

void SongList::paintOverChildren(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    const auto below = getLocalBounds().withTrimmedTop(static_cast<int>(rows.size()) * songRowHeight);
    g.drawFittedText(message, below.reduced(look::size::touchTarget), juce::Justification::centred, 4);
}

} // namespace iconsequence
