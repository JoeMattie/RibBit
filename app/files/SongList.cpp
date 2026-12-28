#include "SongList.h"
#include "../controls/Icons.h"
#include "PathText.h"

namespace iconsequence {

namespace {
using Kind = SongBrowser::Row::Kind;

constexpr int songRowHeight = 46;
constexpr int rowPadding = 12;
constexpr int spaceBesideScrollBar = 10;
constexpr int iconSize = 16;
constexpr int nameAfterIcon = 24;
constexpr int dateWidth = 136;
constexpr int versionsWidth = 84; // Only in Version mode.
constexpr int openMarkWidth = 72;
constexpr int gapBeforeMark = 12;

int widthOfName(const SongBrowser::Row& row)
{
    constexpr int spaceAfter = 24;
    return widthOfLine(look::font::body(), row.name) + spaceAfter;
}

// "Open now" always has room, so that the names end in the same place. What an older version needs is longer.
int widthForMark(const SongBrowser& browser, const SongBrowser::Row& song)
{
    const auto needed = juce::GlyphArrangement::getStringWidthInt(look::font::label(), openMark(browser, song));
    return juce::jmax(openMarkWidth, needed + gapBeforeMark);
}

int widthForName(const SongBrowser& browser, const SongBrowser::Row& row, int width)
{
    const auto left = width - rowPadding - spaceBesideScrollBar;
    if (row.kind != Kind::song)
        return left - nameAfterIcon;
    return left - dateWidth - (browser.isVersionMode() ? versionsWidth : 0) - widthForMark(browser, row);
}
} // namespace

SongList::SongList(SongBrowser& songBrowser)
    : browser(songBrowser),
      drag(*list.getViewport(), *list.getViewport(),
           {.entryOn = [this](auto& press) { return songOn(*press.eventComponent); },
            .targetAt = [this](auto place) -> std::optional<std::filesystem::path> {
                const auto* row = rowAt(folderAt(place));
                return row != nullptr ? std::optional{row->path} : std::nullopt;
            },
            .areaAt = [this](auto place) -> std::optional<juce::Rectangle<int>> {
                const auto row = folderAt(place);
                if (row < 0)
                    return std::nullopt;
                return list.getViewport()->getLocalArea(&list, list.getRowPosition(row, true));
            }})
{
    drag.changed = [this] {
        if (drag.takesRelease())
            return list.repaint();
        chooseAgain();
        refresh();
    };
    drag.dropped = [this](const auto& song, const auto& folder) {
        if (const auto* onto = entryOf(rows, folder))
            if (const auto* moved = entryOf(rows, song)) // With the files that the row has now, as it is seen.
                browser.moveSong(*moved, *onto);
    };
    list.setTitle("Folders and songs");
    list.setModel(this);
    list.setRowHeight(songRowHeight);
    look::setColour(list, juce::ListBox::backgroundColourId, &look::Skin::page);
    look::setColour(list, juce::ListBox::outlineColourId, &look::Skin::divider);
    list.setOutlineThickness(1);
    list.getViewport()->setScrollBarThickness(scrollBarOfSongs);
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

int SongList::chosenRow() const
{
    const auto* chosen = browser.chosen();
    const auto* shown = chosen != nullptr ? entryOf(rows, chosen->path) : nullptr;
    return shown == nullptr ? -1 : static_cast<int>(shown - rows.data());
}

std::optional<SongDrag::Entry> SongList::songOn(juce::Component& pressed) const
{
    const auto* row = rowAt(list.getRowNumberOfComponent(&pressed));
    if (row == nullptr || row->kind != Kind::song)
        return std::nullopt;
    return SongDrag::Entry{row->path, row->name};
}

int SongList::folderAt(juce::Point<int> placeInView) const
{
    const auto inList = list.getLocalPoint(list.getViewport(), placeInView);
    const auto number = list.getRowContainingPosition(inList.x, inList.y);
    const auto* row = rowAt(number);
    return row != nullptr && !browser.folderBehind(*row).empty() ? number : -1;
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
    if (const auto* carried = drag.carried(); carried != nullptr && entryOf(rows, *carried) == nullptr)
        drag.stop();
    if (const auto row = chosenRow(); row < 0)
        list.deselectAllRows();
    else if (row != list.getSelectedRow() || scrolls)
        list.selectRow(row, !scrolls);
    list.repaint();
    message = browser.message();
    repaint();
    tellScreenReader(list, message);
}

// After a drag that scrolled, the row that was pressed shows another song. JUCE chooses that one on the release.
void SongList::chooseAgain()
{
    const juce::ScopedValueSetter<bool> isBusy{isRefreshing, true};
    list.selectRow(chosenRow(), true);
}

void SongList::showChosen()
{
    if (const auto row = chosenRow(); row >= 0)
        list.scrollToEnsureRowIsOnscreen(row);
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

void SongList::listBoxItemClicked(int row, const juce::MouseEvent& click)
{
    if (drag.takesRelease())
        return;
    const auto* clicked = rowAt(row);
    if (!clicks.mayChoose(click, clicked != nullptr ? clicked->path : std::filesystem::path{}, visit))
        list.deselectAllRows();
}

void SongList::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    const auto* clicked = rowAt(row);
    if (clicked == nullptr || !clicks.isDoubleClickOn(clicked->path))
        return;
    list.selectRow(row);
    browser.openChosen();
}

juce::String SongList::getNameForRow(int row)
{
    const auto* shown = rowAt(row);
    return shown != nullptr ? textForScreenReader(browser, *shown) : juce::String{};
}

juce::String SongList::getTooltipForRow(int row)
{
    const auto* shown = rowAt(row);
    if (shown == nullptr)
        return {};
    if (shown->where.isNotEmpty())
        return shown->where;
    const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), shown->name);
    return width > widthForName(browser, *shown, list.getVisibleRowWidth()) ? shown->name : juce::String{};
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
    } else if (shown->path == drag.target()) {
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
        g.drawText(timeSaved(*shown), area.removeFromRight(dateWidth), juce::Justification::centredRight);
        if (browser.isVersionMode())
            g.drawText(versionsOf(*shown), area.removeFromRight(versionsWidth), juce::Justification::centredRight);
        g.drawText(openMark(browser, *shown), area.removeFromRight(widthForMark(browser, *shown)),
                   juce::Justification::centredRight);
    } else {
        const auto icon = area.removeFromLeft(nameAfterIcon).removeFromLeft(iconSize);
        drawIcon(g, shown->kind == Kind::drive ? Icon::drive : Icon::folder, icon.toFloat());
        g.setFont(look::font::label());
        g.drawText(endThatFits(shown->where, look::font::label(), area.getWidth() - widthOfName(*shown)), area,
                   juce::Justification::centredRight);
    }
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(shown->name, area, juce::Justification::centredLeft);
}

void SongList::paintOverChildren(juce::Graphics& g)
{
    drawMessage(g, getLocalBounds().withTrimmedTop(getNumRows() * songRowHeight), message);
}

} // namespace iconsequence
