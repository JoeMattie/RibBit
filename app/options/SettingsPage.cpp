#include "SettingsPage.h"
#include "../files/FolderSettings.h"
#include "../sound/MidiSettings.h"
#include "../sound/SoundSettings.h"
#include "SkinSettings.h"

namespace iconsequence {

namespace {
constexpr int headingWidth = 96;
constexpr int sectionWidth = 110;
constexpr int radioGroup = 1;
} // namespace

class SettingsPage::TitleRow final : public juce::Component {
public:
    TitleRow(const std::vector<Section>& sections, std::function<void(const Section&)> showSection)
        : show(std::move(showSection))
    {
        setTitle("Sections");
        for (const auto& section : sections) {
            auto* button = buttons.add(new juce::TextButton(section.name, section.explanation));
            const auto isFirst = &section == &sections.front(), isLast = &section == &sections.back();
            button->setConnectedEdges((isFirst ? 0 : juce::Button::ConnectedOnLeft) |
                                      (isLast ? 0 : juce::Button::ConnectedOnRight));
            button->setRadioGroupId(radioGroup, juce::dontSendNotification);
            button->onClick = [this, button, &section] { open(section, *button); };
            addAndMakeVisible(button);
        }
    }

    juce::Button& first() { return *buttons.getFirst(); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(look::colour::text);
        g.setFont(look::font::heading());
        g.drawText("Settings", getLocalBounds().withTrimmedLeft(look::size::gap), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto row = getLocalBounds().withTrimmedLeft(headingWidth);
        for (auto* button : buttons)
            button->setBounds(row.removeFromLeft(sectionWidth));
    }

private:
    // The lights do not tell which section is open. A screen reader changes them first and only then presses the
    // button, and it presses the one before as well.
    void open(const Section& section, const juce::Button& pressed)
    {
        if (std::exchange(opened, &section) != &section)
            show(section);
        for (auto* button : buttons)
            button->setToggleState(button == &pressed, juce::dontSendNotification);
    }

    const std::function<void(const Section&)> show;
    const Section* opened = nullptr;
    juce::OwnedArray<juce::TextButton> buttons;
};

SettingsPage::SettingsPage(SoundOutput& sound, MidiKeyboards& midi, SongDesk& desk, juce::PropertySet& settings,
                           OwnSkins& ownSkins)
    : sections{{"Sound", "The sound device and its buffer",
                [&sound] { return std::make_unique<SoundSettings>(sound); }},
               {"MIDI", "The MIDI keyboards, and what they send",
                [&midi] { return std::make_unique<MidiSettings>(midi); }},
               {"Folders", "Where new files go", [&desk] { return std::make_unique<FolderSettings>(desk); }},
               {"Skins", "The colours of the whole app",
                [&settings, &ownSkins] { return std::make_unique<SkinSettings>(settings, ownSkins); }}},
      title(std::make_unique<TitleRow>(sections, [this](const Section& section) { show(section); }))
{
    title->first().onClick();
}

SettingsPage::~SettingsPage() = default;

juce::Component& SettingsPage::titleRow()
{
    return *title;
}

void SettingsPage::resized()
{
    shown->setBounds(getLocalBounds());
}

void SettingsPage::show(const Section& section)
{
    shown = section.make();
    addAndMakeVisible(*shown);
    resized();
}

} // namespace iconsequence
