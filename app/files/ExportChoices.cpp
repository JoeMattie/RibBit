#include "ExportChoices.h"

namespace iconsequence {

namespace {
constexpr int choiceLabelHeight = 24;
constexpr int rowHeight = choiceLabelHeight + look::size::touchTarget;
constexpr int gapBetweenRows = 2 * look::size::gap;
constexpr int anyRadioGroup = 1; // Each row has its own, because only buttons in the same component belong together.

template <typename Value>
struct Option {
    Value value;
    const char* word; // For the settings file. Never change it once a release has used it.
    const char* label;
};

template <typename Value>
struct Choice {
    const char* key; // In the settings file. Never change it once a release has used it.
    const char* label;
    Value ExportChoices::* chosen;
    std::array<Option<Value>, 2> options;
};

constexpr Choice<WavQuality> wavQuality{
    .key = "files.wavQuality",
    .label = "Quality",
    .chosen = &ExportChoices::wavQuality,
    .options = {{{WavQuality::bits16, "16-bit", "16-bit"},
                 {WavQuality::bits24, "24-bit", "24-bit, for editing in another program"}}}};

constexpr Choice<SongEnd> songEnd{
    .key = "files.songEnd",
    .label = "When the song ends. For a loop, stop exactly at the last step.",
    .chosen = &ExportChoices::songEnd,
    .options = {{{SongEnd::soundsFadeOut, "fade out", "Let the last sounds fade out"},
                 {SongEnd::stopAtLastStep, "last step", "Stop exactly at the last step"}}}};

template <typename Value>
void load(const Choice<Value>& choice, const juce::PropertySet& settings, ExportChoices& choices)
{
    const auto word = settings.getValue(choice.key);
    for (const auto& option : choice.options)
        if (word == option.word)
            choices.*choice.chosen = option.value;
}

template <typename Value>
void store(const Choice<Value>& choice, const ExportChoices& choices, juce::PropertySet& settings)
{
    for (const auto& option : choice.options)
        if (choices.*choice.chosen == option.value)
            settings.setValue(choice.key, option.word);
}
} // namespace

ExportChoices rememberedExportChoices(const juce::PropertySet& settings)
{
    ExportChoices choices;
    load(wavQuality, settings, choices);
    load(songEnd, settings, choices);
    return choices;
}

void rememberExportChoices(const ExportChoices& choices, juce::PropertySet& settings)
{
    store(wavQuality, choices, settings);
    store(songEnd, choices, settings);
}

// The options of one choice side by side. Tab goes to the row as a whole, and the arrow keys walk through it. A click
// leaves the focus where it is, on Export, so that everybody sees what Return does.
class ExportChoicesView::Row final : public juce::Component {
public:
    template <typename Value>
    Row(const Choice<Value>& choice, ExportChoices& choices)
        : isChosen([&options = choice.options, &chosen = choices.*choice.chosen](int option) {
              return options[static_cast<std::size_t>(option)].value == chosen;
          })
    {
        setTitle(choice.label);
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        for (const auto& option : choice.options) {
            auto* button = buttons.add(std::make_unique<juce::TextButton>(option.label));
            button->setRadioGroupId(anyRadioGroup);
            button->setToggleable(true);
            button->setWantsKeyboardFocus(false);
            button->setMouseClickGrabsKeyboardFocus(false);
            button->onClick = [this, &chosen = choices.*choice.chosen, value = option.value] {
                chosen = value;
                refresh();
            };
            addAndMakeVisible(button);
        }
        refresh();
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::body());
        g.drawText(getTitle(), getLocalBounds().removeFromTop(choiceLabelHeight), juce::Justification::topLeft);
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (!hasKeyboardFocus(false))
            return;
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(buttons[chosen()]->getBounds().toFloat().reduced(look::size::focusRing / 2),
                               look::size::corner, look::size::focusRing);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedTop(choiceLabelHeight);
        const auto width = (area.getWidth() - (buttons.size() - 1) * look::size::gap) / buttons.size();
        for (auto* button : buttons) {
            button->setBounds(area.removeFromLeft(width));
            area.removeFromLeft(look::size::gap);
        }
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        using juce::KeyPress;
        const auto isBack = key == KeyPress::leftKey || key == KeyPress::upKey;
        if (!isBack && key != KeyPress::rightKey && key != KeyPress::downKey)
            return false;
        buttons[juce::jlimit(0, buttons.size() - 1, chosen() + (isBack ? -1 : 1))]->onClick();
        return true;
    }

    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler>(
            *this, juce::AccessibilityRole::group, juce::AccessibilityActions{},
            juce::AccessibilityHandler::Interfaces{std::make_unique<ChosenOption>(*this)});
    }

private:
    // The arrow keys change what is chosen while the row has the focus, so a screen reader asks the row.
    class ChosenOption final : public juce::AccessibilityTextValueInterface {
    public:
        explicit ChosenOption(const Row& toRead) : row(toRead) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return row.buttons[row.chosen()]->getButtonText(); }
        void setValueAsString(const juce::String&) override {}

    private:
        const Row& row;
    };

    // Every button, because JUCE also clicks the one that goes off when a screen reader picks another one.
    void refresh()
    {
        for (int option = 0; option < buttons.size(); ++option)
            buttons[option]->setToggleState(isChosen(option), juce::dontSendNotification);
        repaint();
        if (auto* handler = getAccessibilityHandler())
            handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    }

    // Not from the buttons: while they change, there is a moment in which none of them is on.
    int chosen() const
    {
        int option = 0;
        while (option < buttons.size() - 1 && !isChosen(option))
            ++option;
        return option;
    }

    const std::function<bool(int option)> isChosen;
    juce::OwnedArray<juce::TextButton> buttons;
};

ExportChoicesView::ExportChoicesView(ExportChoices& choices)
{
    rows.add(std::make_unique<Row>(wavQuality, choices));
    rows.add(std::make_unique<Row>(songEnd, choices));
    for (auto* row : rows)
        addAndMakeVisible(row);
}

ExportChoicesView::~ExportChoicesView() = default;

int ExportChoicesView::neededHeight() const
{
    return rows.size() * (rowHeight + gapBetweenRows) - gapBetweenRows;
}

void ExportChoicesView::resized()
{
    auto area = getLocalBounds();
    for (auto* row : rows) {
        row->setBounds(area.removeFromTop(rowHeight));
        area.removeFromTop(gapBetweenRows);
    }
}

} // namespace iconsequence
