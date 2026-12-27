#include "SongList.h"
#include "../controls/Icons.h"

namespace iconsequence {

namespace {
using Kind = SongBrowser::Row::Kind;

constexpr int songRowHeight = 46;
constexpr int rowPadding = 12;
constexpr int spaceBesideScrollBar = 10;
constexpr int iconSize = 16;
constexpr int nameAfterIcon = 24;
constexpr int dateWidth = 136;
constexpr int openMarkWidth = 72;

int widthForName(const SongBrowser::Row& row, int width)
{
    const auto beside = row.kind == Kind::song ? spaceBesideScrollBar + dateWidth + openMarkWidth
                                               : spaceBesideScrollBar + nameAfterIcon;
    return width - rowPadding - beside;
}
} // namespace

SongList::SongList(SongBrowser& songBrowser) : browser(songBrowser)
{
    list.setTitle("Folders and songs");
    list.setModel(this);
    list.setRowHeight(songRowHeight);
    list.setColour(juce::ListBox::backgroundColourId, look::colour::page);
    list.setColour(juce::ListBox::outlineColourId, look::colour::divider);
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
    const auto found = chosen != nullptr ? std::ranges::find(rows, chosen->path, &Row::path) : rows.end();
    return found == rows.end() ? -1 : static_cast<int>(found - rows.begin());
}

void SongList::refresh()
{
    const juce::ScopedValueSetter<bool> isBusy{isRefreshing, true};
    // Somebody who has scrolled away from the chosen row stays there while the folder is the same.
    const auto isElsewhere = std::exchange(visit, browser.visits()) != browser.visits();
    const auto wasInView = list.getRowPosition(list.getSelectedRow(), true).intersects(list.getLocalBounds());
    const auto scrolls = isElsewhere || wasInView || rows.empty();
    if (rows != browser.rows()) {
        rows = browser.rows();
        list.updateContent();
    }
    if (const auto row = chosenRow(); row < 0)
        list.deselectAllRows();
    else if (row != list.getSelectedRow() || scrolls)
        list.selectRow(row, !scrolls);
    list.repaint();
    message = browser.message();
    repaint();
    tellScreenReader(list, message);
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
    if (isRefreshing)
        return;
    const auto* chosen = rowAt(row);
    browser.choose(chosen != nullptr ? chosen->path : std::filesystem::path{});
}

void SongList::listBoxItemClicked(int row, const juce::MouseEvent& click)
{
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
        const auto mark = area.removeFromRight(openMarkWidth);
        if (browser.isOpenSong(*shown))
            g.drawText("Open now", mark, juce::Justification::centredRight);
    } else {
        const auto icon = area.removeFromLeft(nameAfterIcon).removeFromLeft(iconSize);
        drawIcon(g, shown->kind == Kind::folder ? Icon::folder : Icon::drive, icon.toFloat());
    }
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(shown->name, area, juce::Justification::centredLeft);
}

} // namespace iconsequence
