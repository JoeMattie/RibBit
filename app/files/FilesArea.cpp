#include "FilesArea.h"
#include "ExportBox.h"
#include "SongWindow.h"

namespace iconsequence {

namespace {
constexpr int spaceAbove = 5;
constexpr int logoHeight = 33; // Four pixels for each of its 8 rows, and three in the smallest window.
constexpr int titleTop = logoHeight;
// The letters are 15 high and need whole pixels at any size. One more than this, and the line about the sound, which
// has the same place, would paint over the upper edge of the buttons where that lies inside a pixel.
constexpr int titleHeight = 18;
constexpr int buttonHeight = 26;
constexpr int gapBetweenButtons = 4;
constexpr float dotSize = 10.0f;
constexpr int dotWidth = 18;

const juce::String shortcutKey =
#if JUCE_MAC
    "Cmd+";
#else
    "Ctrl+";
#endif

using Action = void (SongDesk::*)();

// Null when this key is no shortcut.
Action actionOf(const juce::KeyPress& key)
{
    using juce::KeyPress;
    constexpr auto command = juce::ModifierKeys::commandModifier; // Cmd on a Mac and Ctrl on Windows.
    if (key == KeyPress{'n', command, 0})
        return &SongDesk::newSong;
    if (key == KeyPress{'o', command, 0})
        return &SongDesk::chooseAndOpen;
    if (key == KeyPress{'s', command, 0})
        return &SongDesk::save;
    if (key == KeyPress{'s', command | juce::ModifierKeys::shiftModifier, 0})
        return &SongDesk::saveAs;
    return nullptr;
}
} // namespace

class FilesArea::SongTitle final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const juce::String& newName, bool isUnsaved, bool isBeingSaved)
    {
        const auto state = isBeingSaved ? "Saving" : (isUnsaved ? "Not saved" : "");
        if (name == newName && hasDot == isUnsaved && note == state)
            return;
        name = newName;
        hasDot = isUnsaved;
        note = state;
        setTitle("Song title: " + name + (hasDot ? ", not saved" : ""));
        setTooltip(name + (hasDot ? "\nThe dot means that there are changes to save." : ""));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        if (hasDot) {
            const auto dot = area.removeFromLeft(dotWidth).toFloat().withTrimmedRight(dotWidth - dotSize);
            g.setColour(look::colour::warning);
            g.fillEllipse(dot.withSizeKeepingCentre(dotSize, dotSize));
        }
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::label());
        const auto noteWidth = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), note);
        g.drawText(note, area.removeFromRight(noteWidth), juce::Justification::centredRight);
        area.removeFromRight(look::size::gap);
        g.setColour(look::colour::text);
        g.setFont(look::font::heading());
        g.drawText(name, area, juce::Justification::centredLeft);
    }

private:
    juce::String name, note;
    bool hasDot = false;
};

FilesArea::FilesArea(AppContext& appContext)
    : context(appContext), desk(appContext.desk), title(std::make_unique<SongTitle>())
{
    setTitle("Files");
    song.setTooltip("Title, author and comment, your songs, New and Open");
    save.setTooltip("Saves the song (" + shortcutKey + "S)");
    song.onClick = [this] { context.panels.openWindow("Song", std::make_unique<SongWindow>(context, desk)); };
    save.onClick = [this] { desk.save(); };
    keys.onDown = [this](const juce::KeyPress& key) { return useShortcut(key); };

    addAndMakeVisible(*title);
    addAndMakeVisible(song);
    addAndMakeVisible(save);
    desk.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    showTitle();
    desk.changes.sendChangeMessage(); // A question can be open already. It has to wait until the page is complete.
}

FilesArea::~FilesArea()
{
    context.songChanges.removeChangeListener(this);
    desk.changes.removeChangeListener(this);
}

juce::Rectangle<int> FilesArea::logoPlace(juce::Rectangle<int> area)
{
    return area.reduced(look::size::gap, 0).withHeight(logoHeight);
}

juce::Rectangle<int> FilesArea::titlePlace(juce::Rectangle<int> area)
{
    return area.reduced(look::size::gap, 0).withTrimmedTop(titleTop).withHeight(titleHeight);
}

bool FilesArea::isShortcut(const juce::KeyPress& key)
{
    return actionOf(key) != nullptr;
}

bool FilesArea::useShortcut(const juce::KeyPress& key)
{
    const auto action = actionOf(key);
    if (action != nullptr)
        (desk.*action)();
    return action != nullptr;
}

void FilesArea::showTitle()
{
    title->show(desk.title(), desk.hasUnsavedChanges(), desk.isSaving());
}

void FilesArea::showQuestion()
{
    const auto* question = desk.question();
    auto* running = question == nullptr ? desk.runningExport() : nullptr;
    const std::pair now{desk.questionNumber(), running != nullptr};
    if (std::exchange(shown, now) == now)
        return;
    if (running != nullptr)
        return context.panels.showProgress(std::make_unique<ExportBox>(*running));
    if (question == nullptr)
        return context.panels.closeQuestion();
    auto box = std::make_unique<QuestionBox>(*question);
    box->onAnswer = [&songDesk = desk](int answer) { songDesk.answer(answer); };
    context.panels.showQuestion(std::move(box));
}

void FilesArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void FilesArea::resized()
{
    title->setBounds(titlePlace(getLocalBounds()));
    auto buttons = getLocalBounds().reduced(look::size::gap, spaceAbove).removeFromBottom(buttonHeight);
    song.setBounds(buttons.removeFromLeft((buttons.getWidth() - gapBetweenButtons) / 2));
    buttons.removeFromLeft(gapBetweenButtons);
    save.setBounds(buttons);
}

} // namespace iconsequence
