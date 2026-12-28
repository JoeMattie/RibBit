#include "ColourPicker.h"

namespace iconsequence {

namespace {
constexpr int randomizeWidth = 104;
constexpr int resetWidth = 144;
constexpr int millisecondsUntilLetGo = 300; // After the last movement of the wheel or an arrow key.
} // namespace

ColourPicker::ColourPicker(AppContext& context, OpenInstrument& openInstrument)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      number(openInstrument.number()),
      colour(openInstrument.colour()),
      mix(Mix::of(colour, {}))
{
    setTitle("Colour");
    setFocusContainerType(FocusContainerType::focusContainer);
    sliders.onGrab = [this] {
        endTurn();
        refresh(); // The news of a change from elsewhere may still be on its way.
    };
    sliders.onLetGo = [this] { endTurn(); };
    sliders.onMove = [this](const Mix& wanted, bool isHeld) {
        moveTo(wanted);
        if (!isHeld)
            startTimer(millisecondsUntilLetGo);
    };
    sliders.onTakeBack = [this] { takeBack(); };
    addAndMakeVisible(sliders);

    randomize.setTooltip("Gives this instrument any colour");
    reset.setTooltip("Gives this instrument the colour that its number has in a new song");
    randomize.onClick = [this] {
        const auto any = static_cast<juce::uint32>(juce::Random::getSystemRandom().nextInt(0x1000000));
        choose(juce::Colour{0xff000000 | any});
    };
    reset.onClick = [this] { choose(std::nullopt); };
    for (auto* button : {&randomize, &reset}) {
        button->setMouseClickGrabsKeyboardFocus(false);
        addAndMakeVisible(button);
    }

    songChanges.addChangeListener(this);
    workspace.addListener(this);
    refresh();
    constexpr int gap = look::size::gap;
    setSize(sliders.getWidth() + 2 * gap, sliders.getHeight() + look::size::touchTarget + 3 * gap);
}

ColourPicker::~ColourPicker()
{
    workspace.removeListener(this);
    songChanges.removeChangeListener(this);
}

void ColourPicker::moveTo(const Mix& wanted)
{
    if (instrument.number() != number || instrument.colour() != colour)
        return refresh(); // Such as after Undo. The slider must not write over that.
    if (!turn || !instrument.isOpen(*turn->step)) {
        auto step = instrument.beginTurn(false);
        if (step == nullptr)
            return;
        turn = Turn{std::move(step), instrument.chosenColour(), mix};
    }
    mix = wanted;
    colour = mix.colour();
    instrument.setColour(colour, turn->step.get());
    refresh();
}

void ColourPicker::takeBack()
{
    if (turn && instrument.isOpen(*turn->step)) {
        instrument.setColour(turn->chosenBefore, turn->step.get());
        colour = instrument.colour();
        mix = turn->mixBefore;
    }
    endTurn();
    refresh();
}

void ColourPicker::endTurn()
{
    stopTimer();
    turn.reset();
}

void ColourPicker::endDrag()
{
    sliders.endDrag();
    endTurn();
}

void ColourPicker::timerCallback()
{
    const std::array arrows{juce::KeyPress::leftKey, juce::KeyPress::rightKey, juce::KeyPress::upKey,
                            juce::KeyPress::downKey};
    if (std::ranges::none_of(arrows, isKeyDown))
        endTurn();
}

void ColourPicker::choose(std::optional<juce::Colour> wanted)
{
    endTurn();
    instrument.setColour(wanted);
    refresh();
}

void ColourPicker::refresh()
{
    if (instrument.number() != number || instrument.colour() != colour) {
        endDrag(); // Or else the hand that still holds it would write over the change.
        number = instrument.number();
        colour = instrument.colour();
        mix = Mix::of(colour, mix);
        repaint();
    }
    const auto canChange = !instrument.isEmptySlot();
    sliders.setEnabled(canChange);
    randomize.setEnabled(canChange);
    reset.setEnabled(instrument.chosenColour().has_value());
    sliders.show(mix);
}

void ColourPicker::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    g.drawText("Colour of instrument " + juce::String(number.value()),
               getLocalBounds().reduced(2 * look::size::gap, look::size::gap).removeFromBottom(look::size::touchTarget),
               juce::Justification::centredLeft);
}

void ColourPicker::resized()
{
    constexpr int gap = look::size::gap;
    auto area = getLocalBounds().reduced(gap);
    sliders.setBounds(area.removeFromTop(sliders.getHeight()));
    auto buttons = area.removeFromBottom(look::size::touchTarget);
    reset.setBounds(buttons.removeFromRight(resetWidth));
    buttons.removeFromRight(gap);
    randomize.setBounds(buttons.removeFromRight(randomizeWidth));
}

} // namespace iconsequence
