#include "EqBands.h"
#include "EqCurve.h"
#include "EqSettings.h"

#include <algorithm>

namespace iconsequence::mixer {

class EqBands::Band final : public juce::Component, private juce::Slider::Listener {
public:
    Band(EqBands& ownerToTell, int numberToShow)
        : owner(ownerToTell),
          number(numberToShow),
          title("Band " + juce::String(number + 1)),
          types(eqBandSettings()[static_cast<size_t>(number)].types, title, 1),
          amounts(eqBandSettings()[static_cast<size_t>(number)].amounts, title, 3)
    {
        setTitle(title);
        setFocusContainerType(FocusContainerType::focusContainer);
        for (auto* part : {&types, &amounts}) {
            part->onPress = [this](const EffectButton& button) { owner.onPress(button); };
            part->beforePress = [this] { owner.beforePress(); };
            addChildComponent(part);
        }
        for (const auto& each : boxes())
            each.box.addListener(this);
        addMouseListener(this, true);
    }

    void show(const Effect& effect)
    {
        types.show(effect);
        amounts.show(effect);
    }

    void choose(bool isChosenNow)
    {
        if (std::exchange(isChosen, isChosenNow) != isChosenNow)
            repaint();
    }

    void forgetInput() { amounts.forgetInput(); }

    std::vector<BoxOfSetting> boxes() const { return amounts.boxes(); }

    // Also for all parts of it.
    void mouseDown(const juce::MouseEvent&) override { owner.onTouch(number); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(isChosen ? look::colour::active : look::colour::divider);
        const auto thickness = isChosen ? look::size::outline : 1.0f;
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(thickness / 2), look::size::corner, thickness);
        drawBandNumber(g, number, header().removeFromLeft(besideNumber).toFloat().withTrimmedRight(8).getCentre(),
                       isChosen);
        if (hasChoice())
            return;
        g.setColour(look::colour::text);
        g.setFont(look::font::label());
        g.drawText(nameOf(EqBand::Type::bell), header().withTrimmedLeft(besideNumber), juce::Justification::centredLeft,
                   false);
    }

    void resized() override
    {
        types.setBounds(header().withTrimmedLeft(besideNumber));
        amounts.setBounds(getLocalBounds().reduced(insideEdge).withTop(header().getBottom()));
    }

private:
    // By a hand, the wheel or the keyboard.
    void sliderValueChanged(juce::Slider*) override { owner.onTouch(number); }

    static constexpr int insideEdge = 6;
    static constexpr int besideNumber = 30;

    juce::Rectangle<int> header() const { return getLocalBounds().reduced(insideEdge).removeFromTop(27); }
    bool hasChoice() const { return number == 0 || number + 1 == Eq::bandCount; }

    EqBands& owner;
    const int number;
    const juce::String title;
    EffectControls types;
    EffectControls amounts;
    bool isChosen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Band)
};

EqBands::EqBands()
{
    setTitle("Bands");
    for (int number = 0; number < Eq::bandCount; ++number)
        addAndMakeVisible(bands.add(new Band(*this, number)));
}

EqBands::~EqBands() = default;

void EqBands::show(const Effect& effect)
{
    for (auto* band : bands)
        band->show(effect);
}

void EqBands::choose(int chosen)
{
    for (int number = 0; number < bands.size(); ++number)
        bands[number]->choose(number == chosen);
}

void EqBands::forgetInput()
{
    for (auto* band : bands)
        band->forgetInput();
}

std::vector<BoxOfSetting> EqBands::boxes() const
{
    std::vector<BoxOfSetting> all;
    for (const auto* band : bands)
        for (const auto& each : band->boxes())
            all.push_back(each);
    return all;
}

bool EqBands::isInNote(int band) const
{
    return std::ranges::any_of(bands[band]->boxes(), [](const auto& each) { return each.box.isInNote(); });
}

void EqBands::resized()
{
    constexpr int spaceBetween = 5;
    auto area = getLocalBounds();
    for (int left = bands.size(); left > 0; --left) {
        bands[bands.size() - left]->setBounds(
            area.removeFromLeft((area.getWidth() - (left - 1) * spaceBetween) / left));
        area.removeFromLeft(spaceBetween);
    }
}

} // namespace iconsequence::mixer
