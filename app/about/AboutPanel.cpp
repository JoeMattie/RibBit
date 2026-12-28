#include "AboutPanel.h"
#include "Build.h"

#include <LicenceData.h>

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {
constexpr int columnWidth = 300; // Wide enough for the longest version, below the buttons.
constexpr int buttonWidth = 190; // The second button in a row gets what is left of the column.
constexpr int buttonsInRow = 2;
constexpr int logoHeight = 44;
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
    addAndMakeVisible(logo);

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

    build.setText(describe(thisBuild()), juce::dontSendNotification);
    build.setFont(look::font::label());
    addAndMakeVisible(build);

    list.setRowHeight(rowHeight);
    look::setColour(list, juce::ListBox::backgroundColourId, &look::Skin::page);
    list.getViewport()->setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::all);
    addAndMakeVisible(list);
    texts.front().button.setToggleState(true, juce::dontSendNotification);
}

void AboutPanel::resized()
{
    auto area = getLocalBounds();
    auto column = area.removeFromLeft(columnWidth);
    build.setBounds(column.removeFromBottom(buildHeight));
    logo.setBounds(column.removeFromTop(logoHeight));
    column.removeFromTop(look::size::gap);

    juce::Rectangle<int> row;
    for (size_t index = 0; index < texts.size(); ++index) {
        if (index % buttonsInRow == 0) {
            row = column.removeFromTop(look::size::touchTarget);
            column.removeFromTop(look::size::gap);
        }
        texts[index].button.setBounds(row.removeFromLeft(buttonWidth));
        row.removeFromLeft(look::size::gap);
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

// Whoever has just clicked here does not mean the slot that is selected in the grid.
bool AboutPanel::keyPressed(const juce::KeyPress& key)
{
    return key.isKeyCode(juce::KeyPress::deleteKey) || key.isKeyCode(juce::KeyPress::backspaceKey);
}

bool AboutPanel::Lines::keyPressed(const juce::KeyPress& key)
{
    using juce::KeyPress;
    const std::array scrolling{KeyPress::upKey,       KeyPress::downKey, KeyPress::pageUpKey,
                               KeyPress::pageDownKey, KeyPress::homeKey, KeyPress::endKey};
    if (std::ranges::none_of(scrolling, [&key](int code) { return key.isKeyCode(code); }))
        return false;
    getVerticalScrollBar().keyPressed(KeyPress{key.getKeyCode()});
    return true; // Also at the end of the text, or the key would go on to the grid.
}

void AboutPanel::Lines::paintOverChildren(juce::Graphics& g)
{
    if (!hasKeyboardFocus(true))
        return;
    g.setColour(look::colour::focus);
    g.drawRect(getLocalBounds().toFloat(), look::size::focusRing);
}

void AboutPanel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool)
{
    g.setColour(look::colour::text);
    g.setFont(look::font::fixedWidth());
    g.drawText(shown->rows[row], look::size::gap, 0, width - look::size::gap, height, juce::Justification::centredLeft);
}

} // namespace iconsequence
