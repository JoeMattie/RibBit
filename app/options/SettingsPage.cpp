#include "SettingsPage.h"
#include "../files/FolderSettings.h"
#if !defined(__EMSCRIPTEN__)
#include "../mcp/McpSettings.h"
#endif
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

    void open(const juce::String& section)
    {
        for (auto* button : buttons)
            if (button->getButtonText() == section)
                button->onClick();
    }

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

SettingsPage::SettingsPage(AppContext& context, const juce::String& firstSection)
    : sections{{"Sound", "The sound device and its buffer",
                [&context] { return std::make_unique<SoundSettings>(context.sound); }},
               {"MIDI", "The MIDI keyboards, and what they send",
                [&context] { return std::make_unique<MidiSettings>(context.midi); }},
#if defined(__EMSCRIPTEN__)
               {"Folders", "Where downloads go", [] {
                    auto label = std::make_unique<juce::Label>(
                        "Folders", "Choose the download folder in your browser settings. RibBit cannot select a folder here.");
                    label->setFont(look::font::body());
                    look::setColour(*label, juce::Label::textColourId, &look::Skin::text);
                    return label;
                }},
#else
               {"Folders", "Where new files go", [&context] { return std::make_unique<FolderSettings>(context.desk); }},
#endif
               {"Skins", "The colours of the whole app",
                [&context] { return std::make_unique<SkinSettings>(context); }},
#if !defined(__EMSCRIPTEN__)
               {"MCP", "Local Model Context Protocol server (127.0.0.1 only)",
                [&context] { return std::make_unique<McpSettings>(context.mcp); }},
#endif
      },
      title(std::make_unique<TitleRow>(sections, [this](const Section& section) { show(section); }))
{
    title->open(firstSection);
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
