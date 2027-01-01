#include "ExportChoices.h"
#include "../synth/ToText.h"

namespace iconsequence {

namespace {
constexpr int choiceLabelHeight = 24;
constexpr int rowHeight = choiceLabelHeight + look::size::touchTarget;
constexpr int gapBetweenRows = 2 * look::size::gap;
constexpr int helpWidth = 200;
#if JUCE_WINDOWS
constexpr auto mediaFeaturePack = "https://support.microsoft.com/en-us/windows/experience/platform-variants/"
                                  "media-feature-pack-for-windows-n";
#endif
constexpr int anyRadioGroup = 1; // Each row has its own, because only buttons in the same component belong together.

template <typename Value>
struct Option {
    Value value;
    const char* word; // For the settings file. Never change it once a release has used it.
    const char* label;
};

template <typename Value, std::size_t count>
struct Choice {
    const char* key; // In the settings file. Never change it once a release has used it.
    const char* label;
    Value ExportChoices::* chosen;
    std::array<Option<Value>, count> options;
};

constexpr Choice<ExportFormat, 3> exportFormat{.key = "files.soundFormat",
                                               .label = "Kind of file",
                                               .chosen = &ExportChoices::format,
                                               .options = {{{ExportFormat::wav, "wav", "WAV"},
                                                            {ExportFormat::mp3, "mp3", "MP3, a much smaller file"},
                                                            {ExportFormat::midi, "midi", "MIDI, only the notes"}}}};

constexpr Choice<WavQuality, 2> qualityOfWav{
    .key = "files.wavQuality",
    .label = "Quality",
    .chosen = &ExportChoices::wavQuality,
    .options = {{{WavQuality::bits16, "16-bit", "16-bit"},
                 {WavQuality::bits24, "24-bit", "24-bit, for editing in another program"}}}};

constexpr Choice<Mp3Quality, 3> qualityOfMp3{.key = "files.mp3Quality",
                                             .label = "Quality",
                                             .chosen = &ExportChoices::mp3Quality,
                                             .options = {{{Mp3Quality::high, "high", "High, 320 kbps"},
                                                          {Mp3Quality::medium, "medium", "Medium, 192 kbps"},
                                                          {Mp3Quality::smallFile, "small", "Small file, 128 kbps"}}}};

constexpr Choice<SongEnd, 2> endOfSong{
    .key = "files.songEnd",
    .label = "When the song ends. For a loop, take WAV and stop exactly at the last step.",
    .chosen = &ExportChoices::songEnd,
    .options = {{{SongEnd::soundsFadeOut, "fade out", "Let the last sounds fade out"},
                 {SongEnd::stopAtLastStep, "last step", "Stop exactly at the last step"}}}};

template <typename Value, std::size_t count>
void load(const Choice<Value, count>& choice, const juce::PropertySet& settings, ExportChoices& choices)
{
    const auto word = settings.getValue(choice.key);
    for (const auto& option : choice.options)
        if (word == option.word)
            choices.*choice.chosen = option.value;
}

template <typename Value, std::size_t count>
void store(const Choice<Value, count>& choice, const ExportChoices& offered, const ExportChoices& chosen,
           juce::PropertySet& settings)
{
    if (chosen.*choice.chosen == offered.*choice.chosen)
        return;
    for (const auto& option : choice.options)
        if (chosen.*choice.chosen == option.value)
            settings.setValue(choice.key, option.word);
}
} // namespace

ExportChoices rememberedExportChoices(const juce::PropertySet& settings)
{
    ExportChoices choices;
    load(exportFormat, settings, choices);
    load(qualityOfWav, settings, choices);
    load(qualityOfMp3, settings, choices);
    load(endOfSong, settings, choices);
    return choices;
}

void rememberExportChoices(const ExportChoices& offered, const ExportChoices& chosen, juce::PropertySet& settings)
{
    store(exportFormat, offered, chosen, settings);
    store(qualityOfWav, offered, chosen, settings);
    store(qualityOfMp3, offered, chosen, settings);
    store(endOfSong, offered, chosen, settings);
}

ExportOffer::ExportOffer(const ExportChoices& toBeginWith, const std::optional<Error>& noMp3Encoder)
    : choices(toBeginWith)
{
    if (!noMp3Encoder)
        return;
    if (choices.format == ExportFormat::mp3)
        choices.format = ExportFormat::wav;
    whyNoMp3 = toText(noMp3Encoder->message);
#if JUCE_WINDOWS
    if (noMp3Encoder->kind == ErrorKind::encoderMissing)
        mp3Help = juce::URL{mediaFeaturePack};
#endif
}

// The options of one choice side by side. Tab goes to the row as a whole, and the arrow keys walk through it. A click
// leaves the focus where it is, on Export, so that everybody sees what Return does.
class ExportChoicesView::Row final : public juce::Component {
public:
    template <typename Value, std::size_t count>
    Row(const Choice<Value, count>& choice, ExportChoices& choices)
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
                if (onPick)
                    onPick();
            };
            addAndMakeVisible(button);
        }
        refresh();
    }

    void disable(int option, const juce::String& why)
    {
        buttons[option]->setEnabled(false);
        setDescription(why);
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
        const auto step = isBack ? -1 : 1;
        auto next = chosen() + step;
        while (juce::isPositiveAndBelow(next, buttons.size()) && !buttons[next]->isEnabled())
            next += step;
        if (juce::isPositiveAndBelow(next, buttons.size()))
            buttons[next]->onClick();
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

    std::function<void()> onPick;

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

ExportChoicesView::ExportChoicesView(ExportOffer& toFill)
    : offer(toFill),
      format(std::make_unique<Row>(exportFormat, offer.choices)),
      wavQuality(std::make_unique<Row>(qualityOfWav, offer.choices)),
      mp3Quality(std::make_unique<Row>(qualityOfMp3, offer.choices)),
      songEnd(std::make_unique<Row>(endOfSong, offer.choices))
{
    for (auto* row : {format.get(), wavQuality.get(), mp3Quality.get(), songEnd.get()})
        addAndMakeVisible(row);
    midiNote.setText("MIDI carries the notes, not the sounds.", juce::dontSendNotification);
    midiNote.setFont(look::font::body());
    look::setColour(midiNote, juce::Label::textColourId, &look::Skin::text);
    midiNote.setBorderSize({});
    midiNote.setJustificationType(juce::Justification::topLeft);
    addChildComponent(midiNote);
    format->onPick = [this] { showChoicesOfFormat(); };
    showChoicesOfFormat();

    if (offer.whyNoMp3.isNotEmpty())
        format->disable(1, offer.whyNoMp3);
    reason.setWordWrap(juce::AttributedString::byWord);
    reason.append(offer.whyNoMp3, look::font::body(), look::colour::text);
#if !defined(__EMSCRIPTEN__)
    addChildComponent(help);
    help.setVisible(!offer.mp3Help.isEmpty());
    help.setMouseClickGrabsKeyboardFocus(false); // Or Return would open the page once more.
    help.setTooltip(offer.mp3Help.toString(true));
    help.onClick = [this] { OtherPrograms::openPage(offer.mp3Help); };
#endif
}

ExportChoicesView::~ExportChoicesView() = default;

void ExportChoicesView::showChoicesOfFormat()
{
    const auto chosen = offer.choices.format;
    wavQuality->setVisible(chosen == ExportFormat::wav);
    mp3Quality->setVisible(chosen == ExportFormat::mp3);
    songEnd->setVisible(chosen != ExportFormat::midi);
    midiNote.setVisible(chosen == ExportFormat::midi);
}

int ExportChoicesView::reasonHeight(int width) const
{
    if (offer.whyNoMp3.isEmpty())
        return 0;
    juce::TextLayout layout;
    layout.createLayout(reason, static_cast<float>(width));
    return juce::roundToInt(std::ceil(layout.getHeight()));
}

int ExportChoicesView::neededHeight(int width) const
{
    const auto reasonAndHelp = (offer.whyNoMp3.isEmpty() ? 0 : look::size::gap + reasonHeight(width)) +
                               (help.isVisible() ? look::size::gap + look::size::touchTarget : 0);
    return 3 * rowHeight + 2 * gapBetweenRows + reasonAndHelp;
}

void ExportChoicesView::lookAndFeelChanged()
{
    reason.setColour(look::colour::text);
}

void ExportChoicesView::paint(juce::Graphics& g)
{
    reason.draw(g, reasonBounds.toFloat());
}

void ExportChoicesView::resized()
{
    auto area = getLocalBounds();
    format->setBounds(area.removeFromTop(rowHeight));
    if (offer.whyNoMp3.isNotEmpty()) {
        area.removeFromTop(look::size::gap);
        reasonBounds = area.removeFromTop(reasonHeight(getWidth()));
    }
    if (help.isVisible()) {
        area.removeFromTop(look::size::gap);
        help.setBounds(area.removeFromTop(look::size::touchTarget).withWidth(helpWidth));
    }
    area.removeFromTop(gapBetweenRows);
    const auto quality = area.removeFromTop(rowHeight);
    wavQuality->setBounds(quality);
    mp3Quality->setBounds(quality);
    midiNote.setBounds(quality);
    area.removeFromTop(gapBetweenRows);
    songEnd->setBounds(area.removeFromTop(rowHeight));
}

} // namespace iconsequence
