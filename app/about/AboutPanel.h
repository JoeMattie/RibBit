#pragma once

#include "Logo.h"

namespace iconsequence {

// The large panel that says which build this is, for reports of a problem, and shows the licences of
// the app and of everyone else's code inside it. The same texts travel beside the app as files, but on
// some systems people only ever see the app itself.
class AboutPanel final : public juce::Component, private juce::ListBoxModel {
public:
    AboutPanel();

    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    struct Text {
        juce::TextButton button;
        juce::StringArray rows;
    };

    // Nobody chooses a line in here, so the keys that go through a list scroll the text. A frame shows the focus.
    class Lines final : public juce::ListBox {
    public:
        using juce::ListBox::ListBox;

        bool keyPressed(const juce::KeyPress&) override;
        void paintOverChildren(juce::Graphics&) override;
        void focusGained(FocusChangeType) override { repaint(); }
        void focusLost(FocusChangeType) override { repaint(); }
    };

    void show(const Text&);

    int getNumRows() override { return shown->rows.size(); }
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool isSelected) override;
    juce::String getNameForRow(int row) override { return shown->rows[row]; }

    Logo logo;
    std::array<Text, 3> texts;
    const Text* shown = &texts.front();
    juce::Label build;
    Lines list{"Licence text", this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AboutPanel)
};

} // namespace iconsequence
