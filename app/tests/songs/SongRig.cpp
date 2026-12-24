#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <algorithm>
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

juce::MouseEvent mouseOn(juce::Component& button)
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
            1,
            false};
}
} // namespace

juce::MouseEvent Mouse::event(bool isDrag) const
{
    using Source = juce::MouseInputSource;
    return {juce::Desktop::getInstance().getMainMouseSource(),
            touched->getLocalPoint(&strip, now),
            juce::ModifierKeys::leftButtonModifier,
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

void Mouse::press(juce::Point<float> point)
{
    touched = strip.getComponentAt(point);
    REQUIRE(touched != nullptr);
    now = point;
    pressedAt = touched->getLocalPoint(&strip, now);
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

void Mouse::release()
{
    touched->mouseUp(event(true));
}

PatternId numbered(int number)
{
    return PatternId{static_cast<std::uint32_t>(lowestPatternId) + static_cast<std::uint32_t>(number)};
}

Song songPlaying(const std::vector<int>& numbers)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (const int number : std::set(numbers.begin(), numbers.end())) {
        Pattern pattern{.id = numbered(number)};
        pattern.at({0, 0}) = Note{.pitch = Pitch{36 + number % 80}};
        song.patterns.push_back(pattern);
    }
    for (const int number : numbers)
        song.order.push_back(numbered(number));
    return song;
}

SongRig::SongRig(const std::vector<int>& numbers) : strip(findStrip(area))
{
    area.setSize(layout::areaBounds().songs.getWidth(), layout::areaBounds().songs.getHeight());
    open(songPlaying(numbers));
}

void SongRig::open(const Song& song)
{
    REQUIRE(app.workspace.openSong(song).ok());
    deliverChanges();
}

std::string SongRig::order() const
{
    std::string text;
    for (const PatternId id : app.editor.song().order)
        text += (text.empty() ? "" : " ") + songs::patternName(shownNumber(id)).toStdString();
    return text;
}

std::string SongRig::boxesInView()
{
    std::string text;
    for (int place = 0; place < std::ssize(app.editor.song().order); ++place)
        if (const auto* box = boxInView(place))
            text += (text.empty() ? "" : " ") +
                    (box->face().isGap ? "__" : songs::patternName(box->face().number).toStdString());
    return text;
}

void SongRig::press(const juce::String& title)
{
    holdDown(title);
    letGo(title);
}

void SongRig::holdDown(const juce::String& title)
{
    juce::Component& button = find(area, title);
    REQUIRE_MESSAGE(button.isEnabled(), "Disabled: ", title);
    button.mouseDown(mouseOn(button));
    deliverChanges();
}

void SongRig::letGo(const juce::String& title)
{
    juce::Component& button = find(area, title);
    button.mouseUp(mouseOn(button));
    deliverChanges();
}

songs::PositionBox* SongRig::boxInView(int place)
{
    songs::PositionBox* found = nullptr;
    visit(strip, [&](juce::Component& component) {
        auto* box = dynamic_cast<songs::PositionBox*>(&component);
        if (box && box->isVisible() && box->face().place == place && !box->face().isLifted)
            found = box;
    });
    return found;
}

juce::Point<float> SongRig::middleOf(int place)
{
    auto* box = boxInView(place);
    REQUIRE_MESSAGE(box, "Not in view: place ", place);
    return strip.getLocalPoint(box, box->getLocalBounds().getCentre()).toFloat();
}

void SongRig::tap(int place)
{
    mouse.press(middleOf(place));
    mouse.release();
    deliverChanges();
}

void SongRig::drag(int from, int to)
{
    const auto target = middleOf(to);
    mouse.press(middleOf(from));
    mouse.dragTo(target);
    mouse.release();
    deliverChanges();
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

} // namespace iconsequence::test
