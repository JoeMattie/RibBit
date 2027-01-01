#include "SongRig.h"
#include "../HiddenWindow.h"

#include "core/edit/SongCommands.h"

#include <algorithm>
#include <array>
#include <set>

namespace iconsequence::test {

namespace {
void visit(juce::Component& parent, const std::function<void(juce::Component&)>& action)
{
    for (auto* child : parent.getChildren()) {
        action(*child);
        visit(*child, action);
    }
}

songs::SongStrip& findStrip(juce::Component& area)
{
    songs::SongStrip* strip = nullptr;
    visit(area, [&](juce::Component& component) {
        if (auto* match = dynamic_cast<songs::SongStrip*>(&component))
            strip = match;
    });
    REQUIRE(strip != nullptr);
    return *strip;
}

juce::MouseEvent mouseOn(juce::Component& button, int clicks = 1)
{
    using Source = juce::MouseInputSource;
    const auto middle = button.getLocalBounds().getCentre().toFloat();
    return {juce::Desktop::getInstance().getMainMouseSource(),
            middle,
            juce::ModifierKeys::leftButtonModifier,
            Source::defaultPressure,
            Source::defaultOrientation,
            Source::defaultRotation,
            Source::defaultTiltX,
            Source::defaultTiltY,
            &button,
            &button,
            juce::Time{},
            middle,
            juce::Time{},
            clicks,
            false};
}
} // namespace

juce::MouseEvent Mouse::event(bool isDrag) const
{
    using Source = juce::MouseInputSource;
    return {source,
            touched->getLocalPoint(&strip, now),
            held,
            Source::defaultPressure,
            Source::defaultOrientation,
            Source::defaultRotation,
            Source::defaultTiltX,
            Source::defaultTiltY,
            touched,
            touched,
            juce::Time{clock},
            pressedAt,
            juce::Time{pressedTime},
            1,
            isDrag};
}

void Mouse::usePen()
{
    source = penSource().value();
}

void Mouse::press(juce::Point<float> point, int millisecondsLater)
{
    touched = strip.getComponentAt(point);
    REQUIRE(touched != nullptr);
    now = point;
    pressedAt = touched->getLocalPoint(&strip, now);
    clock = pressedTime + millisecondsLater;
    pressedTime = clock;
    touched->mouseDown(event(false));
}

void Mouse::dragTo(juce::Point<float> point, int milliseconds)
{
    now = point;
    clock += milliseconds;
    touched->mouseDrag(event(true));
}

void Mouse::hold(int milliseconds)
{
    constexpr int repeat = 16;
    for (int waited = 0; waited < milliseconds; waited += repeat)
        dragTo(now, repeat);
}

void Mouse::releaseAt(juce::Point<float> point)
{
    now = point;
    touched->mouseUp(event(true));
}

juce::Point<float> pointInStrip(OrderSlot slot)
{
    constexpr int besideNames = 23;
    const juce::Point<float> corner{static_cast<float>(besideNames + slot.place * songs::ColumnBox::width),
                                    static_cast<float>(songs::NumberBox::height + slot.row * songs::SlotBox::height)};
    return corner.translated(songs::SlotBox::width * 0.5f, songs::SlotBox::height * 0.5f);
}

PatternId numbered(int number)
{
    return PatternId{static_cast<std::uint32_t>(lowestPatternId) + static_cast<std::uint32_t>(number)};
}

Song songWithColumns(const std::vector<ColumnNumbers>& columns)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    std::set<int> all;
    for (const auto& numbers : columns) {
        Column& column = song.order.emplace_back();
        for (std::size_t row = 0; row < numbers.size(); ++row) {
            if (numbers[row] < 0)
                continue;
            column.at(static_cast<int>(row)) = numbered(numbers[row]);
            all.insert(numbers[row]);
        }
    }
    for (const int number : all) {
        Pattern pattern{.id = numbered(number)};
        pattern.at({0, 0}) = Note{.pitch = Pitch{36 + number % 80}};
        song.patterns.push_back(pattern);
    }
    return song;
}

Song songPlaying(const std::vector<int>& numbers)
{
    std::vector<ColumnNumbers> columns;
    for (const int number : numbers)
        columns.push_back({number});
    return songWithColumns(columns);
}

SongRig::SongRig(const Song& song) : strip(findStrip(area))
{
    // The isolated strip tests exercise a wide viewport with 18 whole columns and half of the next.
    area.setSize(1057, layout::areaBounds().songs.getHeight());
    open(song);
}

void SongRig::open(const Song& song)
{
    REQUIRE(app.workspace.openSong(song).ok());
    deliverChanges();
}

namespace {
constexpr const char* emptySlot = "--";

std::string columnText(std::array<std::string, rowCount> rows)
{
    std::string text, notWrittenYet;
    for (const auto& row : rows) {
        notWrittenYet += (&row == rows.data() ? "" : "/") + row;
        if (row != emptySlot)
            text += std::exchange(notWrittenYet, {});
    }
    return text;
}

std::string joined(const std::vector<std::string>& words)
{
    std::string text;
    for (const auto& word : words)
        text += (text.empty() ? "" : " ") + word;
    return text;
}
} // namespace

std::string orderAsText(const Song& song)
{
    std::vector<std::string> columns;
    for (const Column& column : song.order) {
        std::array<std::string, rowCount> rows;
        std::ranges::transform(column.patterns, rows.begin(), [](const auto& id) {
            return id ? songs::patternName(shownNumber(*id)).toStdString() : emptySlot;
        });
        columns.push_back(columnText(rows));
    }
    return joined(columns);
}

std::string SongRig::order() const
{
    return orderAsText(app.editor.song());
}

std::string SongRig::boxesInView()
{
    std::vector<std::string> columns;
    for (int place = 0; auto* box = columnInView(place); ++place) {
        std::array<std::string, rowCount> rows;
        std::ranges::transform(box->slots, rows.begin(), [](const auto& slot) -> std::string {
            if (slot.face().isGap)
                return "__";
            return slot.face().number ? songs::patternName(*slot.face().number).toStdString() : emptySlot;
        });
        columns.push_back(columnText(rows));
    }
    while (!columns.empty() && columns.back().empty()) // Behind the end of the song.
        columns.pop_back();
    std::ranges::replace(columns, std::string{}, std::string{emptySlot}); // Its only pattern is being dragged.
    return joined(columns);
}

std::string SongRig::selected() const
{
    const auto row = app.workspace.selectedRow();
    return std::to_string(shown() + 1) + (row ? ":" + std::to_string(*row + 1) : "");
}

std::string SongRig::selectedInView()
{
    std::vector<std::string> found;
    for (int place = 0; auto* box = columnInView(place); ++place) {
        const auto name = std::to_string(place + 1);
        if (box->number.face().isSelected)
            found.push_back(name);
        for (int row = 0; row < rowCount; ++row)
            if (slotInView({place, row}).isSelected && !box->number.face().isSelected)
                found.push_back(name + ":" + std::to_string(row + 1));
    }
    return joined(found);
}

void SongRig::press(const juce::String& title, int clicks)
{
    holdDown(title, clicks);
    letGo(title);
}

void SongRig::holdDown(const juce::String& title, int clicks)
{
    juce::Component& button = find(area, title);
    REQUIRE_MESSAGE(button.isEnabled(), "Disabled: ", title);
    button.mouseDown(mouseOn(button, clicks));
    deliverChanges();
}

void SongRig::letGo(const juce::String& title)
{
    juce::Component& button = find(area, title);
    button.mouseUp(mouseOn(button));
    deliverChanges();
}

songs::ColumnBox* SongRig::columnInView(int place)
{
    songs::ColumnBox* found = nullptr;
    visit(strip, [&](juce::Component& component) {
        auto* box = dynamic_cast<songs::ColumnBox*>(&component);
        if (box && !box->isAlwaysOnTop() && box->number.face().place == place) // The dragged one is on top.
            found = box;
    });
    return found;
}

songs::NumberFace SongRig::numberInView(int place)
{
    auto* box = columnInView(place);
    REQUIRE_MESSAGE(box, "Not in view: place ", place);
    return box->number.face();
}

songs::SlotFace SongRig::slotInView(OrderSlot slot)
{
    auto* box = columnInView(slot.place);
    REQUIRE_MESSAGE(box, "Not in view: place ", slot.place);
    return box->slots.at(static_cast<std::size_t>(slot.row)).face();
}

juce::Point<float> SongRig::middleOf(int place)
{
    auto* box = columnInView(place);
    REQUIRE_MESSAGE(box, "Not in view: place ", place);
    return strip.getLocalPoint(&box->number, box->number.getLocalBounds().getCentre()).toFloat();
}

juce::Point<float> SongRig::middleOf(OrderSlot slot)
{
    auto* box = columnInView(slot.place);
    REQUIRE_MESSAGE(box, "Not in view: place ", slot.place);
    const auto& tile = box->slots.at(static_cast<std::size_t>(slot.row));
    return strip.getLocalPoint(&tile, tile.getLocalBounds().toFloat().getCentre());
}

void SongRig::selectGroup(int first, int last)
{
    press("Group");
    tap(first);
    tap(last);
}

void SongRig::undo()
{
    app.workspace.undo();
    deliverChanges();
}

void SongRig::redo()
{
    app.workspace.redo();
    deliverChanges();
}

void SongRig::type(const juce::KeyPress& key)
{
    strip.keyPressed(key, &area);
    deliverChanges();
}

} // namespace iconsequence::test
