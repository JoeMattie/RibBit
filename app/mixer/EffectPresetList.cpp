#include "EffectPresetList.h"

namespace iconsequence::mixer {

class EffectPresetList::PresetButton final : public juce::TextButton {
public:
    PresetButton(EffectPresetList& list, const EffectPreset& toChoose) : TextButton(toChoose.name), preset(toChoose)
    {
        setTooltip(preset.purpose);
        onClick = [this, &list] {
            if (!list.presets.isScrolling())
                list.onChoose(preset);
        };
    }

    const EffectPreset& preset;
};

EffectPresetList::EffectPresetList()
{
    setTitle("Presets");
    setFocusContainerType(FocusContainerType::focusContainer);
    heading.setFont(look::font::label());
    look::setColour(heading, juce::Label::textColourId, &look::Skin::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    heading.setBorderSize({});
    done.setTooltip("Shows the effects again");
    done.onClick = [this] { onDone(); };

    ButtonShelf::Buttons all;
    all.push_back(std::make_unique<juce::TextButton>("Defaults", "The presets that come with RibBit"));
    all.back()->setToggleState(true, juce::dontSendNotification);
    folders.fill(std::move(all));
    folders.setWords("FOLDERS", {});
    for (auto* part : std::initializer_list<juce::Component*>{&folders, &presets, &heading, &done})
        addAndMakeVisible(part);
}

void EffectPresetList::show(int place, const Effect& effect, const PresetInUse& now)
{
    const juce::String kind = kindOf(effect)->name;
    const auto& all = defaultPresetsFor(effect);
    const auto presetOn = [](const auto& button) { return &static_cast<const PresetButton&>(*button).preset; };
    const bool isOtherKind = presets.all().empty() || presetOn(presets.all().front()) != all.data();
    if (isOtherKind) {
        ButtonShelf::Buttons buttons;
        for (const auto& preset : all)
            buttons.push_back(std::make_unique<PresetButton>(*this, preset));
        presets.fill(std::move(buttons));
        presets.scrollToTop();
    }
    const auto count = juce::String(all.size()) + (all.size() == 1 ? " PRESET" : " PRESETS");
    presets.setWords("DEFAULTS, " + count + " FOR THE " + kind.toUpperCase(), {});
    for (const auto& button : presets.all())
        button->setToggleState(presetOn(button) == now.preset, juce::dontSendNotification);
    if (std::exchange(shownInUse, now.preset) != now.preset || isOtherKind)
        presets.showChosen();
    heading.setText("Preset for FX " + juce::String(place + 1) + " " + kind, juce::dontSendNotification);
}

void EffectPresetList::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromRight(ButtonShelf::sideWidth);
    area.removeFromRight(2 * look::size::gap);
    folders.setBounds(area.removeFromLeft(ButtonShelf::foldersWidth));
    area.removeFromLeft(ButtonShelf::gapBetweenShelves);
    presets.setBounds(area);

    heading.setBounds(side.removeFromTop(ButtonShelf::headingHeight));
    const auto rowHeight = side.getHeight() / ButtonShelf::rowsInView;
    done.setBounds(side.removeFromTop(rowHeight).withTrimmedBottom(ButtonShelf::gapBetweenButtons));
}

} // namespace iconsequence::mixer
