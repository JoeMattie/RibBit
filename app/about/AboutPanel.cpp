#include "AboutPanel.h"

#include <BuildInfo.h>
#include <LicenceData.h>

namespace iconsequence {

namespace {
constexpr int buttonWidth = 260;
constexpr int rowHeight = 18;
constexpr int buildHeight = 20;
constexpr int textButtons = 1; // The radio group.
constexpr int lettersPerRow = 118;

juce::StringArray rowsOf(const juce::String& text)
{
    juce::StringArray rows;
    for (auto line : juce::StringArray::fromLines(text)) {
        while (line.length() > lettersPerRow) {
            const auto space = line.substring(0, lettersPerRow).lastIndexOfChar(' ');
            const auto end = space > 0 ? space : lettersPerRow;
            rows.add(line.substring(0, end));
            line = line.substring(end).trimStart();
        }
        rows.add(line);
    }
    return rows;
}
} // namespace

AboutPanel::AboutPanel()
{
    const std::array<std::tuple<const char*, const char*, int>, 3> sources{{
        {"Licence of our code", LicenceData::LICENSE_txt, LicenceData::LICENSE_txtSize},
        {"Notice", LicenceData::NOTICE_txt, LicenceData::NOTICE_txtSize},
        {"Other people's code", LicenceData::THIRDPARTYNOTICES_txt, LicenceData::THIRDPARTYNOTICES_txtSize},
    }};
    for (size_t index = 0; index < texts.size(); ++index) {
        const auto& [title, data, size] = sources[index];
        auto& text = texts[index];
        text.rows = rowsOf(juce::String::fromUTF8(data, size));
        text.button.setButtonText(title);
        text.button.setRadioGroupId(textButtons);
        text.button.setClickingTogglesState(true);
        text.button.onClick = [this, &text] {
            if (text.button.getToggleState())
                show(text);
        };
        addAndMakeVisible(text.button);
    }

    build.setText(juce::String{"Version "} + buildinfo::version + ", commit " + buildinfo::commit,
                  juce::dontSendNotification);
    build.setFont(look::font::label());
    addAndMakeVisible(build);

    list.setRowHeight(rowHeight);
    list.setColour(juce::ListBox::backgroundColourId, look::colour::page);
    list.getViewport()->setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::all);
    addAndMakeVisible(list);
    texts.front().button.setToggleState(true, juce::dontSendNotification);
}

void AboutPanel::resized()
{
    auto area = getLocalBounds();
    auto buttons = area.removeFromLeft(buttonWidth);
    build.setBounds(buttons.removeFromBottom(buildHeight));
    for (auto& text : texts) {
        text.button.setBounds(buttons.removeFromTop(look::size::touchTarget));
        buttons.removeFromTop(look::size::gap);
    }
    area.removeFromLeft(look::size::gap);
    list.setBounds(area);
}

void AboutPanel::show(const Text& text)
{
    shown = &text;
    list.deselectAllRows();
    list.updateContent();
    list.scrollToEnsureRowIsOnscreen(0);
    list.repaint();
}

void AboutPanel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool)
{
    g.setColour(look::colour::text);
    g.setFont(look::font::fixedWidth());
    g.drawText(shown->rows[row], look::size::gap, 0, width - look::size::gap, height, juce::Justification::centredLeft);
}

} // namespace iconsequence
