#include "ColourPicker.h"
#include "../controls/EscapableSlider.h"

namespace iconsequence {

namespace {
constexpr int sliderWidth = 196;
constexpr int sliderHeight = 48;
constexpr int randomizeWidth = 104;
constexpr int resetWidth = 144;
constexpr int millisecondsUntilLetGo = 300; // After the last movement of the wheel or an arrow key.
} // namespace

// A box with a name, a number and a bar that shows which colour each place gives.
class ColourPicker::ColourSlider final : public EscapableSlider {
public:
    ColourSlider(const juce::String& name, const juce::String& explanation, int highestValue, const juce::String& unit)
        : EscapableSlider(LinearHorizontal, NoTextBox), highest(highestValue)
    {
        setTitle(name);
        setTooltip(explanation);
        setRange(0, highest, 1);
        setTextValueSuffix(unit);
        setWantsKeyboardFocus(true); // Tab goes to it. JUCE's own sliders take no keys.
        setMouseClickGrabsKeyboardFocus(false);
        setRepaintsOnMouseActivity(true);
        constexpr bool controlKeyChangesSpeed = false;
        setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    }

    std::function<void()> onGrab, onLetGo;

    float share() const { return static_cast<float>(getValue() / highest); }

    // The colours are in equal steps along the bar.
    void show(float share, const std::vector<juce::Colour>& coloursAlongTheBar)
    {
        setValue(share * static_cast<float>(highest), juce::dontSendNotification);
        colours = coloursAlongTheBar;
        repaint();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (isPressFromOther(event))
            return;
        onGrab();
        EscapableSlider::mouseDown(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (isFromOther(event))
            return;
        mouseDrag(event); // The last movement can arrive with the release alone.
        EscapableSlider::mouseUp(event);
        onLetGo();
    }
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (!wheel.isInertial) // Or else it would go on after the fingers have left the trackpad.
            EscapableSlider::mouseWheelMove(event, wheel);
    }
    void enablementChanged() override { setAlpha(isEnabled() ? 1.0f : 0.5f); }

    void paint(juce::Graphics& g) override
    {
        const auto hasFocus = hasKeyboardFocus(false);
        const auto thickness = hasFocus ? look::size::focusRing : look::size::outline;
        const auto box = getLocalBounds().toFloat().reduced(thickness / 2);
        const auto isHovered = isEnabled() && isMouseOverOrDragging();
        g.setColour(look::colour::control.interpolatedWith(look::colour::text, isHovered ? 0.1f : 0.0f));
        g.fillRoundedRectangle(box, look::size::corner);
        if (hasFocus) {
            g.setColour(look::colour::focus);
            g.drawRoundedRectangle(box, look::size::corner, thickness);
        }

        const auto left = getPositionOfValue(0), right = getPositionOfValue(highest);
        auto area = getLocalBounds().toFloat().withLeft(left).withRight(right).reduced(0, 6.0f);
        const auto words = area.removeFromTop(15.0f);
        g.setFont(look::font::label());
        g.setColour(look::colour::textQuiet);
        g.drawText(getTitle(), words, juce::Justification::centredLeft);
        g.setColour(look::colour::text);
        g.drawText(getTextFromValue(getValue()), words, juce::Justification::centredRight);

        const auto bar = area.withTrimmedTop(3.0f);
        juce::ColourGradient gradient;
        gradient.point1 = bar.getTopLeft();
        gradient.point2 = bar.getTopRight();
        for (size_t index = 0; index < colours.size(); ++index)
            gradient.addColour(static_cast<double>(index) / static_cast<double>(colours.size() - 1), colours[index]);
        g.setGradientFill(gradient);
        g.fillRoundedRectangle(bar, 3.0f);
        drawMarker(g, bar);
    }

private:
    // White between two dark lines, so it shows on any colour.
    void drawMarker(juce::Graphics& g, juce::Rectangle<float> bar) const
    {
        const auto place = bar.withX(getPositionOfValue(getValue())).withWidth(0);
        g.setColour(look::colour::page);
        g.fillRoundedRectangle(place.expanded(4.5f, 3.0f), 3.0f);
        g.setColour(look::colour::text);
        g.fillRoundedRectangle(place.expanded(2.5f, 1.5f), 2.0f);
    }

    const int highest;
    std::vector<juce::Colour> colours;
};

ColourPicker::Mix ColourPicker::Mix::of(juce::Colour colour, const Mix& before)
{
    Mix mix;
    colour.getHSB(mix.hue, mix.saturation, mix.brightness);
    if (mix.brightness == 0.0f)
        mix.saturation = before.saturation;
    if (mix.saturation == 0.0f || mix.brightness == 0.0f)
        mix.hue = before.hue;
    return mix;
}

ColourPicker::ColourPicker(AppContext& context, OpenInstrument& openInstrument)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      number(openInstrument.number()),
      colour(openInstrument.colour()),
      mix(Mix::of(colour, {})),
      hue(std::make_unique<ColourSlider>("Hue", "Goes from red through yellow, green, blue and purple back to red", 360,
                                         juce::String::charToString(0xb0))),
      saturation(std::make_unique<ColourSlider>("Saturation", "From grey to the full colour", 100, "%")),
      brightness(std::make_unique<ColourSlider>("Brightness", "From black to the full colour", 100, "%"))
{
    setTitle("Colour");
    setFocusContainerType(FocusContainerType::focusContainer);
    add(*hue, &Mix::hue);
    add(*saturation, &Mix::saturation);
    add(*brightness, &Mix::brightness);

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
    setSize(3 * (sliderWidth + gap) + gap, sliderHeight + look::size::touchTarget + 3 * gap);
}

ColourPicker::~ColourPicker()
{
    workspace.removeListener(this);
    songChanges.removeChangeListener(this);
}

void ColourPicker::add(ColourSlider& slider, float Mix::* part)
{
    slider.onGrab = [this] {
        endTurn();
        refresh(); // The news of a change from elsewhere may still be on its way.
    };
    slider.onLetGo = [this] { endTurn(); };
    slider.onValueChange = [this, &slider, part] {
        auto wanted = mix;
        wanted.*part = slider.share();
        moveTo(wanted);
        if (!slider.isMouseButtonDown())
            startTimer(millisecondsUntilLetGo);
    };
    slider.onTakeBack = [this](double) { takeBack(); };
    addAndMakeVisible(slider);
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
        for (auto* slider : {hue.get(), saturation.get(), brightness.get()})
            slider->endDrag(); // Or else the hand that still holds it would write over the change.
        endTurn();
        number = instrument.number();
        colour = instrument.colour();
        mix = Mix::of(colour, mix);
        repaint();
    }
    const auto canChange = !instrument.isEmptySlot();
    for (auto* part :
         std::initializer_list<juce::Component*>{hue.get(), saturation.get(), brightness.get(), &randomize})
        part->setEnabled(canChange);
    reset.setEnabled(instrument.chosenColour().has_value());
    showMix();
}

void ColourPicker::showMix()
{
    std::vector<juce::Colour> allHues;
    for (int sixth = 0; sixth <= 6; ++sixth)
        allHues.push_back(juce::Colour::fromHSV(static_cast<float>(sixth) / 6.0f, 1.0f, 1.0f, 1.0f));
    hue->show(mix.hue, allHues);
    saturation->show(mix.saturation,
                     {Mix{mix.hue, 0.0f, mix.brightness}.colour(), Mix{mix.hue, 1.0f, mix.brightness}.colour()});
    brightness->show(mix.brightness, {juce::Colours::black, Mix{mix.hue, mix.saturation, 1.0f}.colour()});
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
    auto sliders = area.removeFromTop(sliderHeight);
    for (auto* slider : {hue.get(), saturation.get(), brightness.get()}) {
        slider->setBounds(sliders.removeFromLeft(sliderWidth));
        sliders.removeFromLeft(gap);
    }
    auto buttons = area.removeFromBottom(look::size::touchTarget);
    reset.setBounds(buttons.removeFromRight(resetWidth));
    buttons.removeFromRight(gap);
    randomize.setBounds(buttons.removeFromRight(randomizeWidth));
}

} // namespace iconsequence
