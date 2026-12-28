#pragma once

#include "../shell/PanelHost.h"

namespace iconsequence {

class MidiKeyboards;
class OwnSkins;
class SongDesk;
class SoundOutput;

// The large panel for what somebody sets once. It has several sections and shows one of them, at first the one about
// the sound. The buttons that choose the section stand in the title row.
//
// To add a section, add it to the list in the constructor. There is room for eight.
class SettingsPage final : public juce::Component, public PanelTitleRow {
public:
    SettingsPage(SoundOutput&, MidiKeyboards&, SongDesk&, juce::PropertySet&, OwnSkins&);
    ~SettingsPage() override;

    juce::Component& titleRow() override;

    void resized() override;

private:
    struct Section {
        juce::String name, explanation;
        std::function<std::unique_ptr<juce::Component>()> make;
    };
    class TitleRow;

    void show(const Section&);

    const std::vector<Section> sections;
    std::unique_ptr<TitleRow> title;
    std::unique_ptr<juce::Component> shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsPage)
};

} // namespace iconsequence
