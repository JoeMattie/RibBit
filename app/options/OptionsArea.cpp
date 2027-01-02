#include "OptionsArea.h"
#include "../about/AboutPanel.h"
#include "../files/Question.h"
#include "../files/SongDesk.h"
#include "../shell/OtherPrograms.h"
#include "SettingsPage.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int columns = 6;
constexpr int gap = 4;
constexpr int buttonWidth = 79;
constexpr int buttonHeight = 50; // Three rows of these fit under the controls.
constexpr int widthOfTwo = 2 * buttonWidth + gap;
constexpr int widthOfShortWord = 68; // For About and Help. Settings gets the rest of the row.
constexpr auto manual = "https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md";

int rowsOfSwitches(int count)
{
    return (count + columns - 1) / columns;
}

Icon iconOf(Toggle toggle)
{
    switch (toggle) {
    case Toggle::moveCursorAfterNote:
        return Icon::cursorMovesOn;
    case Toggle::pastedGapsErase:
        return Icon::gapsErase;
    case Toggle::playFromPatternStart:
        return Icon::fromPatternStart;
    case Toggle::hearTappedNote:
        return Icon::hearTap;
    case Toggle::hearStep:
        return Icon::hearStep;
    case Toggle::tapSwitchesInstrument:
        return Icon::noteToInstrument;
    case Toggle::velocityChangesSelection:
        return Icon::velocityToAll;
    case Toggle::tapMovesPlayhead:
        return Icon::tapJumps;
    case Toggle::twoRowKeyboard:
        return Icon::twoRowsOfKeys;
    case Toggle::recordingWipes:
        return Icon::recordingWipes;
    }
    return Icon::clear;
}

struct StyleInfo {
    PlayheadStyle style;
    Icon icon;
    const char* fullName;
};

// The playhead button steps through these.
constexpr std::array styles{
    StyleInfo{PlayheadStyle::line, Icon::playheadLine, "Playhead: line"},
    StyleInfo{PlayheadStyle::box, Icon::playheadBox, "Playhead: box"},
    StyleInfo{PlayheadStyle::dash, Icon::playheadDash, "Playhead: dash above"},
};

std::size_t indexOf(PlayheadStyle style)
{
    const auto found = std::ranges::find(styles, style, &StyleInfo::style);
    return static_cast<std::size_t>(std::distance(styles.begin(), found));
}

#if defined(__EMSCRIPTEN__)
extern "C" [[clang::import_name("canFullscreen")]] bool canFullscreen();
extern "C" [[clang::import_name("inFullscreen")]] bool inFullscreen();
extern "C" [[clang::import_name("toggleFullscreen")]] void toggleFullscreen();

class FullscreenButton final : public juce::TextButton {
public:
    FullscreenButton()
    {
        setName("Toggle fullscreen");
        setTitle(getName());
        setTooltip(getName());
        onClick = [] { toggleFullscreen(); };
    }

    void paintButton(juce::Graphics& g, bool hovered, bool pressed) override
    {
        juce::TextButton::paintButton(g, hovered, pressed);
        g.setColour(look::colour::text);
        g.setFont(look::font::label());
        g.drawText("Fullscreen", getLocalBounds().removeFromBottom(20), juce::Justification::centred);
        g.setOrigin((getWidth() - 26) / 2, 2);
        const bool collapse = inFullscreen();
        for (int x : {5, 15})
            for (int y : {5, 15}) {
                const bool left = (x == 5) != collapse;
                const bool top = (y == 5) != collapse;
                g.fillRect(x, top ? y : y + 4, 6, 2);
                g.fillRect(left ? x : x + 4, y, 2, 6);
            }
    }
};

extern "C" [[clang::import_name("openManual")]] void openBrowserManual(const char* address);

void openManual(PanelHost& host, SongDesk&)
{
    host.closeDrawer();
    openBrowserManual(manual);
}
#else
/// Closes the drawer in any case, and the area with it.
void openManual(PanelHost& host, SongDesk& desk)
{
    const bool isInNetwork = OtherPrograms::isInNetwork();
    if (isInNetwork && OtherPrograms::openPage(juce::URL{manual}))
        return host.closeDrawer();
    desk.ask(questions::manualNotOpened(manual, isInNetwork), {});
}
#endif

} // namespace

OptionsArea::OptionsArea(AppContext& context)
    : toggles(context.toggles), playhead(Icon::playheadLine, "", ""), trackLock(context)
{
    setTitle("Options");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (const ToggleInfo& info : toggleTable()) {
        auto* button = switches.add(new ToolButton(iconOf(info.toggle), info.label, info.label, info.explanation));
        button->onClick = [this, toggle = info.toggle] { toggles.set(toggle, !toggles.isOn(toggle)); };
        addAndMakeVisible(button);
    }
    playhead.onClick = [this] {
        toggles.setPlayheadStyle(styles[(indexOf(toggles.playheadStyle()) + 1) % styles.size()].style);
    };
    addAndMakeVisible(playhead);

    // Opening a panel closes the drawer, and this area with it.
    settings.onClick = [&context] { context.panels.openPanel("Settings", std::make_unique<SettingsPage>(context)); };
    about.onClick = [&host = context.panels] { host.openPanel("About", std::make_unique<AboutPanel>()); };
    help.onClick = [&host = context.panels, &desk = context.desk] { openManual(host, desk); };
    addAndMakeVisible(trackLock);
    addAndMakeVisible(settings);
    addAndMakeVisible(about);
    addAndMakeVisible(help);
#if defined(__EMSCRIPTEN__)
    if (canFullscreen()) {
        fullscreen = std::make_unique<FullscreenButton>();
        addAndMakeVisible(*fullscreen);
    }
#endif

    toggles.addListener(this);
    togglesChanged();

    const int rows = rowsOfSwitches(switches.size() + 1 + (fullscreen ? 1 : 0)) + 1;
    setSize(columns * (buttonWidth + gap) - gap + 2 * look::size::gap,
            rows * (buttonHeight + gap) - gap + 2 * look::size::gap);
}

OptionsArea::~OptionsArea()
{
    toggles.removeListener(this);
}

void OptionsArea::togglesChanged()
{
    for (int index = 0; index < switches.size(); ++index)
        switches[index]->setOn(toggles.isOn(toggleTable()[static_cast<std::size_t>(index)].toggle));
    const StyleInfo& style = styles[indexOf(toggles.playheadStyle())];
    playhead.change(style.icon, "Playhead", style.fullName, "Press for the next style");
}

void OptionsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void OptionsArea::resized()
{
    juce::Array<juce::Component*> all;
    for (auto* button : switches)
        all.add(button);
    all.add(&playhead);
    if (fullscreen)
        all.add(fullscreen.get());
    for (int index = 0; index < all.size(); ++index)
        all[index]->setBounds(look::size::gap + index % columns * (buttonWidth + gap),
                              look::size::gap + index / columns * (buttonHeight + gap), buttonWidth, buttonHeight);

    const int top = look::size::gap + rowsOfSwitches(all.size()) * (buttonHeight + gap);
    juce::Rectangle<int> lastRow{look::size::gap, top, columns * (buttonWidth + gap) - gap, buttonHeight};
    trackLock.setBounds(lastRow.removeFromLeft(widthOfTwo));
    for (auto* button : {&help, &about}) {
        button->setBounds(lastRow.removeFromRight(widthOfShortWord));
        lastRow.removeFromRight(gap);
    }
    settings.setBounds(lastRow.withTrimmedLeft(gap));
}

} // namespace iconsequence
