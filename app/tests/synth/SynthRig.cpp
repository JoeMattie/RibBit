#include "SynthRig.h"

#include <array>
#include <cstdlib>

namespace iconsequence::test {

namespace {
constexpr std::array<ControlChoice, 7> tones{{{"sine", "Sine"},
                                              {"square", "Square"},
                                              {"saw", "Saw"},
                                              {"a", "Tone A"},
                                              {"b", "Tone B"},
                                              {"c", "Tone C"},
                                              {"d", "Tone D"}}};
constexpr std::array<ControlChoice, 3> chords{{{"off", "Off"}, {"major", "Major"}, {"minor", "Minor"}}};
constexpr std::array<ControlChoice, 2> offOn{{{"off", "Off"}, {"on", "On"}}};
constexpr std::array<ControlChoice, 4> lengths{
    {{"8_steps", "8", 8}, {"4_steps", "4", 4}, {"1_steps", "1", 1}, {"0.5_steps", "\xC2\xBD", 0.5}}};

// The page must not care which controls there are, so these use whatever numbers are free.
constexpr auto syncControl = static_cast<Control>(200);

constexpr std::array table{ControlInfo{.control = static_cast<Control>(201),
                                       .id = "tone",
                                       .name = "Tone",
                                       .group = "Tone",
                                       .explanation = "The basic tone.",
                                       .highest = 6,
                                       .defaultValue = 1,
                                       .scale = ControlScale::choice,
                                       .choices = tones,
                                       .choicesInView = true},
                           ControlInfo{.control = static_cast<Control>(202),
                                       .id = "tune",
                                       .name = "Tune",
                                       .group = "Sound",
                                       .explanation = "Higher or lower.",
                                       .unit = "semitones",
                                       .lowest = -36,
                                       .highest = 36,
                                       .scale = ControlScale::whole},
                           ControlInfo{.control = static_cast<Control>(203),
                                       .id = "brightness",
                                       .name = "Brightness",
                                       .group = "Sound",
                                       .explanation = "How bright it is.",
                                       .unit = "Hz",
                                       .lowest = 20,
                                       .highest = 18000,
                                       .defaultValue = 18000,
                                       .scale = ControlScale::logarithmic},
                           ControlInfo{.control = static_cast<Control>(204),
                                       .id = "fade",
                                       .name = "Fade",
                                       .group = "Sound",
                                       .explanation = "How long it rings.",
                                       .unit = "ms",
                                       .lowest = 10,
                                       .highest = 10000,
                                       .defaultValue = 50,
                                       .scale = ControlScale::logarithmic},
                           ControlInfo{.control = syncControl,
                                       .id = "sync",
                                       .name = "Sync",
                                       .group = "Movement",
                                       .explanation = "Follows the tempo.",
                                       .scale = ControlScale::choice,
                                       .choices = offOn},
                           ControlInfo{.control = static_cast<Control>(205),
                                       .id = "speed",
                                       .name = "Speed",
                                       .group = "Movement",
                                       .explanation = "How fast it moves.",
                                       .unit = "Hz",
                                       .lowest = 0.05,
                                       .highest = 20,
                                       .defaultValue = 5,
                                       .scale = ControlScale::logarithmic,
                                       .shownWhen = ShownWhen{syncControl, 0}},
                           ControlInfo{.control = static_cast<Control>(206),
                                       .id = "length",
                                       .name = "Speed",
                                       .group = "Movement",
                                       .explanation = "How long one round takes.",
                                       .unit = "steps",
                                       .highest = 3,
                                       .defaultValue = 1,
                                       .scale = ControlScale::choice,
                                       .choices = lengths,
                                       .shownWhen = ShownWhen{syncControl, 1}},
                           ControlInfo{.control = static_cast<Control>(207),
                                       .id = "chord",
                                       .name = "Chord",
                                       .group = "Chord",
                                       .explanation = "Adds notes.",
                                       .highest = 2,
                                       .scale = ControlScale::choice,
                                       .choices = chords,
                                       .choicesInView = true}};

constexpr int pageContentWidth = 1248;
constexpr int pageContentHeight = 169;
constexpr int pageTitleWidth = 1063; // What a large panel leaves beside its Close button.

template <typename Kind>
Kind* findControl(juce::Component& parent, std::string_view id)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child); match != nullptr && match->control().id == id)
            return match;
        if (auto* match = findControl<Kind>(*child, id))
            return match;
    }
    return nullptr;
}
} // namespace

std::span<const ControlInfo> smallTable()
{
    return table;
}

const ControlInfo& smallTableControl(std::string_view id)
{
    return *std::ranges::find(table, id, &ControlInfo::id);
}

const std::vector<Preset>& smallPresets()
{
    static const std::vector<Preset> presets{
        {"A start", {.name = "Plain", .isDrum = false, .controls = {}}},
        {"Deep notes", {.name = "Low", .isDrum = false, .controls = {{"tune", -12.0}, {"tone", "saw"}}}},
        {"Drum", {.name = "Thud", .isDrum = true, .controls = {{"fade", 400.0}}}}};
    return presets;
}

bool fieldOpens(const ControlTile& tile)
{
    constexpr juce::uint32 longest = 1000;
    const auto start = juce::Time::getMillisecondCounter();
    do
        letTimeGoBy(5); // Once at least, because a message that still waits can close an open field.
    while (!tile.isTyping() && juce::Time::getMillisecondCounter() - start < longest);
    return tile.isTyping();
}

int undoStepsIn(Editor& editor)
{
    int steps = 0;
    while (editor.undo())
        ++steps;
    for (int step = 0; step < steps; ++step)
        editor.redo();
    return steps;
}

juce::MouseEvent Pointer::event(juce::ModifierKeys mods) const
{
    using Source = juce::MouseInputSource;
    return {juce::Desktop::getInstance().getMainMouseSource(),
            now,
            mods,
            Source::defaultPressure,
            Source::defaultOrientation,
            Source::defaultRotation,
            Source::defaultTiltX,
            Source::defaultTiltY,
            &touched,
            &touched,
            juce::Time{},
            pressedAt,
            juce::Time{},
            clickCount,
            hasMoved};
}

void Pointer::press(juce::Point<float> point, int clicks)
{
    pressedAt = now = point;
    clickCount = clicks;
    hasMoved = false;
    touched.mouseDown(event(juce::ModifierKeys::leftButtonModifier));
}

void Pointer::moveBy(float right, float down)
{
    now += {right, down};
    hasMoved = true;
    touched.mouseDrag(event(juce::ModifierKeys::leftButtonModifier));
}

void Pointer::release()
{
    touched.mouseUp(event(juce::ModifierKeys::leftButtonModifier));
}

void Pointer::releaseAfter(float right, float down)
{
    now += {right, down};
    hasMoved = true;
    release();
}

void Pointer::tap()
{
    press();
    release();
}

void Pointer::doubleTap()
{
    tap();
    press(touched.getLocalBounds().toFloat().getCentre(), 2);
    release();
}

void Pointer::turnWheel(int notches)
{
    for (int notch = 0; notch < std::abs(notches); ++notch)
        turnWheel({0.0f, notches < 0 ? -oneNotch : oneNotch, false, false, false});
}

void Pointer::turnWheelBy(float deltaY)
{
    turnWheel({0.0f, deltaY, false, true, false});
}

void Pointer::turnWheel(const juce::MouseWheelDetails& wheel, int keys)
{
    touched.mouseWheelMove(event(keys), wheel);
}

juce::String nameOf(const juce::Component& component)
{
    const auto* button = dynamic_cast<const juce::Button*>(&component);
    return component.getTitle().isEmpty() && button != nullptr ? button->getButtonText() : component.getTitle();
}

namespace {
juce::Button* findButton(juce::Component& parent, const std::function<bool(const juce::Button&)>& isWanted)
{
    for (auto* child : parent.getChildren()) {
        if (auto* button = dynamic_cast<juce::Button*>(child); button != nullptr && isWanted(*button))
            return button;
        if (auto* button = findButton(*child, isWanted))
            return button;
    }
    return nullptr;
}
} // namespace

juce::Button& buttonNamed(juce::Component& parent, const juce::String& name)
{
    auto* found = findButton(parent, [&](const juce::Button& button) { return nameOf(button) == name; });
    REQUIRE_MESSAGE(found != nullptr, "No button is called ", name);
    return *found;
}

void press(juce::Component& parent, const juce::String& name)
{
    auto& button = buttonNamed(parent, name);
    REQUIRE_MESSAGE(button.isEnabled(), "Disabled: ", name);
    button.onClick();
}

juce::String reallyDelete(const juce::String& sound, const juce::String& folder)
{
    return juce::String::fromUTF8("Really delete “") + sound + juce::String::fromUTF8("” in ") + folder + "?";
}

bool typeKey(juce::Component& focused, const juce::KeyPress& key)
{
    for (auto* component = &focused; component != nullptr; component = component->getParentComponent())
        if (component->keyPressed(key))
            return true;
    return false;
}

SynthRig::SynthRig(std::span<const ControlInfo> controls, const std::vector<Preset>& builtIn)
    : presets(builtIn, own, app), instrument(app, controls, presets)
{
    auto song = makeNewSong();
    song.instruments = {builtIn.front().sound};
    REQUIRE(app.workspace.openSong(song).ok());
    settle();
}

SynthPage& SynthRig::openPage(SynthPage::Shows shows)
{
    page = std::make_unique<SynthPage>(app, instrument, shows);
    page->setSize(pageContentWidth, pageContentHeight);
    page->titleRow().setSize(pageTitleWidth, look::size::touchTarget);
    return *page;
}

void SynthRig::pressSaveAs(const juce::String& folder)
{
    press(page->titleRow(), "Save as");
    press(*page, folder);
}

void SynthRig::pressInList(const juce::String& name)
{
    const auto sounds = presets.allNamed(name.toStdString());
    REQUIRE(sounds.size() == 1);
    press(*page, sounds.front().folder.shownName());
    press(*page, name);
}

void SynthRig::settle()
{
    deliverChanges();
    deliverMessages();
}

double SynthRig::valueOf(std::string_view id) const
{
    return instrument.value(*std::ranges::find(instrument.controls(), id, &ControlInfo::id));
}

juce::String SynthRig::shownSoundName()
{
    const auto isIt = [](const juce::Button& button) { return button.getTitle().startsWith("Sound: "); };
    return findButton(page->titleRow(), isIt)->getButtonText();
}

ControlTile* SynthRig::tile(std::string_view id)
{
    return findControl<ControlTile>(*page, id);
}

ChoiceButtons* SynthRig::choices(std::string_view id)
{
    return findControl<ChoiceButtons>(*page, id);
}

void SynthRig::armNote()
{
    app.workspace.showSide(PatternSide::automation);
    app.workspace.putAutomationNote({0, 4});
    app.workspace.setArmed(true);
    REQUIRE(app.workspace.isArmed());
    settle();
}

bool SynthRig::isStillSounding()
{
    run(static_cast<int>(sampleRate));
    return run(4800) > 0.0001f;
}

} // namespace iconsequence::test
