#include "OscillatorChoice.h"
#include "../controls/RightClick.h"
#include "ControlLayout.h"
#include "WaveShape.h"

namespace iconsequence {

namespace {
constexpr int oscillatorCount = static_cast<int>(mostOscillators);
constexpr int buttonGap = synthpage::gapInBlock;
constexpr int numberWidth = 20;
constexpr int pictureMargin = 7;
constexpr float pictureLine = 1.5f;
constexpr float lampWidth = 18.0f;
constexpr float lampHeight = 6.0f;
constexpr int buttonsBesideNumbers = 3;
constexpr int numbersAsGroup = 1; // Only tells screen readers that one of the buttons is on at a time.

juce::String nameOfOscillator(int oscillator)
{
    return "Oscillator " + juce::String(oscillator + 1);
}
} // namespace

// Its number, and its wave or that it is off.
class OscillatorChoice::NumberButton final : public WithRightClick<juce::Button> {
public:
    NumberButton(const OpenInstrument& openInstrument, int shownOscillator)
        : WithRightClick(nameOfOscillator(shownOscillator)), instrument(openInstrument), oscillator(shownOscillator)
    {
        setRadioGroupId(numbersAsGroup, juce::dontSendNotification);
    }

    void refresh()
    {
        setEnabled(!instrument.isEmptySlot());
        setToggleState(instrument.oscillator() == oscillator, juce::dontSendNotification);
        const Shown now{instrument.isOscillatorOn(oscillator), instrument.isOscillatorInNote(oscillator),
                        instrument.waveIn(oscillator), instrument.nameOfWave(oscillator)};
        if (std::exchange(shown, now) == now)
            return;
        setTitle(getName() + ", " + (now.isOn ? now.nameOfWave : juce::String{"off"}) +
                 (now.isInNote ? ", changed by the note" : ""));
        setTooltip("Shows the controls of oscillator " + juce::String(oscillator + 1) +
                   (now.isInNote ? howToTakeAllOutOfNote : ""));
        repaint();
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto isOpen = getToggleState();
        const auto fill = isOpen ? look::colour::active : (shown->isOn ? look::colour::control : look::colour::panel);
        if (shown->isInNote && hasKeyboardFocus(false))
            look::drawButtonBody(g, *this, getLocalBounds().reduced(synthpage::focusInsetInNote), fill,
                                 look::colour::outline, isHovered, isPressed);
        else
            getLookAndFeel().drawButtonBackground(g, *this, fill, isHovered, isPressed);
        if (shown->isInNote)
            look::drawInNote(g, getLocalBounds());
        const auto ink = isOpen ? look::colour::textOnActive : (shown->isOn ? look::colour::text : look::colour::textQuiet);
        g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));

        auto area = getLocalBounds().reduced(pictureMargin, 0);
        g.setFont(look::font::body());
        g.drawText(juce::String(oscillator + 1), area.removeFromLeft(numberWidth), juce::Justification::centredLeft);
        if (!shown->isOn) {
            g.setFont(look::font::label());
            g.drawText("Off", area, juce::Justification::centredRight);
            return;
        }
        const auto picture = area.reduced(0, pictureMargin).toFloat();
        g.strokePath(waveShape(shown->wave, picture).line,
                     juce::PathStrokeType{pictureLine, juce::PathStrokeType::curved});
    }

private:
    struct Shown {
        bool isOn, isInNote;
        WaveLook wave;
        juce::String nameOfWave;

        bool operator==(const Shown&) const = default;
    };

    const OpenInstrument& instrument;
    const int oscillator;
    std::optional<Shown> shown;
};

// Says in words whether the open oscillator is on, with a lamp below them.
class OscillatorChoice::OnButton final : public juce::Button {
public:
    OnButton() : Button("On") {}

    void refresh(const OpenInstrument& sound)
    {
        const auto isOn = sound.isOscillatorOn(sound.oscillator());
        const auto isFirst = sound.oscillator() == 0;
        setEnabled(!sound.isEmptySlot() && !isFirst);
        setToggleState(isOn, juce::dontSendNotification);
        setButtonText(juce::String(sound.oscillator() + 1) + (isOn ? " is on" : " is off"));
        setTitle(nameOfOscillator(sound.oscillator()));
        setTooltip(isFirst ? "The first oscillator is always on"
                           : "Switches this oscillator on and off. It keeps its settings while it is off.");
        repaint();
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
        const auto area = getLocalBounds().toFloat();
        g.setColour(getToggleState() ? look::colour::active : look::colour::page);
        const auto lamp = area.withSizeKeepingCentre(lampWidth, lampHeight).translated(0, area.getHeight() * 0.18f);
        g.fillRoundedRectangle(lamp, lampHeight / 2);
        g.setColour(look::colour::text);
        g.setFont(look::font::label());
        g.drawText(getButtonText(), area.withHeight(area.getHeight() * 0.72f), juce::Justification::centred);
    }
};

OscillatorChoice::OscillatorChoice(OpenInstrument& openInstrument)
    : instrument(openInstrument), onOff(std::make_unique<OnButton>())
{
    setTitle("Oscillator");
    for (int oscillator = 0; oscillator < oscillatorCount; ++oscillator) {
        auto* button = numbers.add(std::make_unique<NumberButton>(instrument, oscillator));
        button->onClick = [this, oscillator] { open(oscillator); };
        button->rightClick.action = [this, oscillator] { return takeOutOfNote(oscillator); };
        addAndMakeVisible(button);
    }
    onOff->setToggleable(true);
    onOff->onClick = [this] {
        onLeave();
        const auto oscillator = instrument.oscillator();
        instrument.switchOscillator(oscillator, !instrument.isOscillatorOn(oscillator));
        onOff->refresh(instrument); // An accessibility toggle changes the lamp before Write can refuse it.
    };
    solo.setToggleable(true); // For screen readers.
    solo.setTooltip("You hear only the open oscillator of this instrument, for as long as its controls are in view. "
                    "The song and exports stay as they are.");
    solo.onClick = [this] {
        instrument.setSolo(!instrument.isSolo());
        refresh();
    };
    copyFrom.onClick = [this] { openCopyMenu(); };
    look::setSmallWords(solo);
    look::setSmallWords(copyFrom);
    addAndMakeVisible(*onOff);
    addAndMakeVisible(solo);
    addAndMakeVisible(copyFrom);
    refresh();
}

OscillatorChoice::~OscillatorChoice() = default;

void OscillatorChoice::followHeard()
{
    for (auto* button : numbers)
        button->refresh();
}

void OscillatorChoice::refresh()
{
    followHeard();
    onOff->refresh(instrument);
    solo.setEnabled(!instrument.isEmptySlot());
    solo.setToggleState(instrument.isSolo(), juce::dontSendNotification);
    solo.setTitle(nameOfOscillator(instrument.oscillator()) + " solo");
    const auto isOn = instrument.isOscillatorOn(instrument.oscillator());
    copyFrom.setEnabled(isOn && !othersThatAreOn().empty());
    copyFrom.setTooltip(isOn ? "Gives this oscillator all settings of another one that is on"
                             : "Switch this oscillator on first");
}

void OscillatorChoice::open(int oscillator)
{
    onLeave();
    instrument.openOscillator(oscillator);
    onOpen();
}

bool OscillatorChoice::takeOutOfNote(int oscillator)
{
    if (!instrument.isOscillatorInNote(oscillator))
        return false;
    beforeTakeOut();
    return instrument.takeOscillatorOutOfNote(oscillator);
}

std::vector<int> OscillatorChoice::othersThatAreOn() const
{
    std::vector<int> others;
    for (int oscillator = 0; oscillator < oscillatorCount; ++oscillator)
        if (oscillator != instrument.oscillator() && instrument.isOscillatorOn(oscillator))
            others.push_back(oscillator);
    return others;
}

void OscillatorChoice::openCopyMenu()
{
    juce::PopupMenu menu;
    for (const auto oscillator : othersThatAreOn())
        menu.addItem(oscillator + 1, nameOfOscillator(oscillator) + "   " + instrument.nameOfWave(oscillator));
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(copyFrom).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(
        options, [choice = SafePointer<OscillatorChoice>{this}, into = instrument.oscillatorHere()](int item) {
            if (choice == nullptr || item == 0 || !choice->instrument.isStillOn(into))
                return;
            choice->onLeave();
            choice->instrument.copyFromOscillator(item - 1);
        });
}

void OscillatorChoice::resized()
{
    auto area = getLocalBounds();
    auto left = area.removeFromLeft((area.getWidth() - buttonGap) / 2);
    area.removeFromLeft(buttonGap);
    const auto height = (left.getHeight() + buttonGap) / oscillatorCount;
    for (int oscillator = 0; oscillator < oscillatorCount; ++oscillator)
        numbers[oscillator]->setBounds(left.withHeight(height - buttonGap).translated(0, oscillator * height));
    const auto heightBeside = (area.getHeight() + buttonGap) / buttonsBesideNumbers;
    for (auto* button : std::initializer_list<juce::Component*>{onOff.get(), &solo, &copyFrom}) {
        button->setBounds(area.withHeight(heightBeside - buttonGap));
        area.removeFromTop(heightBeside);
    }
}

} // namespace iconsequence
