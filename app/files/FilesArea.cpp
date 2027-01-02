#include "FilesArea.h"
#include "ExportBox.h"
#include "UnsavedDot.h"
#if defined(__EMSCRIPTEN__)
#include "browser/desktop/song.h"
#endif

namespace iconsequence {

namespace {
constexpr int spaceBeside = 2; // The logo needs the width.
constexpr int titleTop = 4;
constexpr int titleHeight = 18;
constexpr int buttonTop = 29;
constexpr int buttonHeight = 26;
constexpr int logoTop = 63;
constexpr int logoHeight = 38;
constexpr int gapBetweenButtons = 4;
constexpr int gapBeforeSwitch = 8;
constexpr int switchWidth = 74;

constexpr auto command = juce::ModifierKeys::commandModifier; // Cmd on a Mac and Ctrl on Windows.

#if defined(__EMSCRIPTEN__)
extern "C" [[clang::import_name("canFullscreen")]] bool canFullscreen();
extern "C" [[clang::import_name("inFullscreen")]] bool inFullscreen();
extern "C" [[clang::import_name("toggleFullscreen")]] void toggleFullscreen();

class FullscreenButton final : public juce::TextButton {
public:
    FullscreenButton()
    {
        setName("Toggle fullscreen");
        setTooltip(getName());
        onClick = [] { toggleFullscreen(); };
    }

    void paintButton(juce::Graphics& g, bool hovered, bool pressed) override
    {
        juce::TextButton::paintButton(g, hovered, pressed);
        g.setColour(look::colour::text);
        const bool collapse = inFullscreen();
        for (int x : {5, 15})
            for (int y : {5, 15}) {
                const bool left = (x == 5) != collapse;
                const bool top = (y == 5) != collapse;
                g.fillRect(x, top ? y : y + 4, 6, 2);
                g.fillRect(left ? x : x + 4, y, 2, 6);
            }
    }
};
#endif

using Action = void (SongDesk::*)();

// Null when this key is no shortcut for the desk.
Action actionOf(const juce::KeyPress& key)
{
    using juce::KeyPress;
    if (key == KeyPress{'n', command, 0})
        return &SongDesk::newSong;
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
        if (hasDot)
            area = drawUnsavedDot(g, area);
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
    song.onClick = [this] {
        if (songWindow != nullptr)
            context.panels.closePanel();
        else
            openSongWindow();
    };
    song.keyNow = [this] { return cancel.isVisible() ? juce::String{} : juce::String{"Esc"}; };
    cancel.setTooltip("Cancels the unfinished edit (Esc)");
    cancel.keyNow = [] { return "Esc"; };
    cancel.onClick = [this] {
        context.workspace.cancelHalfDone();
        context.workspace.putCarriedBack();
    };
    songs.onSwitch = [this](WhichSong wanted) {
        desk.show(wanted);
        showSongs(); // At once, or a quick second press of the key would go to the same song.
    };
    keys.onDown = [this](const juce::KeyPress& key) { return useShortcut(key); };

    addAndMakeVisible(*title);
    addAndMakeVisible(song);
#if defined(__EMSCRIPTEN__)
    if (canFullscreen()) {
        fullscreen = std::make_unique<FullscreenButton>();
        addAndMakeVisible(*fullscreen);
        look::setSmallWords(cancel);
    }
#endif
    addChildComponent(cancel);
    refreshButtons();
    addAndMakeVisible(songs);
    desk.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    showTitle();
    showSongs();
    constexpr int millisecondsBetweenLooks = 100;
    refusals.startTimer(millisecondsBetweenLooks);
    desk.changes.sendChangeMessage(); // A question can be open already. It has to wait until the page is complete.
}

FilesArea::~FilesArea()
{
    context.songChanges.removeChangeListener(this);
    desk.changes.removeChangeListener(this);
}

juce::Rectangle<int> FilesArea::logoPlace(juce::Rectangle<int> area)
{
    return area.reduced(spaceBeside, 0).withTrimmedTop(logoTop).withHeight(logoHeight);
}

juce::Rectangle<int> FilesArea::titlePlace(juce::Rectangle<int> area)
{
    return area.reduced(spaceBeside, 0).withTrimmedTop(titleTop).withHeight(titleHeight);
}

juce::Rectangle<int> FilesArea::messagePlace(juce::Rectangle<int> area)
{
    return area.withTrimmedTop(buttonTop + buttonHeight).reduced(spaceBeside, 0);
}

bool FilesArea::isShortcut(const juce::KeyPress& key) const
{
    return actionOf(key) != nullptr || songs.isItsKey(key);
}

void FilesArea::openSongWindow()
{
#if defined(__EMSCRIPTEN__)
    offerSongFiles();
#else
    auto window = std::make_unique<SongWindow>(context, desk);
    songWindow = window.get();
    context.panels.openWindow("Song", std::move(window));
    if (songWindow != nullptr) // Some pages in tests have no windows.
        songWindow->focusSongs();
#endif
}

void FilesArea::refreshButtons()
{
    const bool isOpen = songWindow != nullptr;
    song.setButtonText(isOpen ? "Close" : "Song");
    song.setName(song.getButtonText());
    song.setTooltip(isOpen ? "Closes the Song window" : "Title, author and picture, your songs, New, Open and Save");
    const bool pending = context.workspace.isHalfDone() || context.workspace.isCarrying();
    if (cancel.isVisible() != pending) {
        cancel.setVisible(pending);
        resized();
    }
}

// Beside another song in the SONG window, nobody should take it for a way to save over that one.
void FilesArea::saveSong()
{
#if defined(__EMSCRIPTEN__)
    desk.save();
#else
    if (songWindow == nullptr || songWindow->canSave())
        desk.save();
#endif
}

bool FilesArea::useShortcut(const juce::KeyPress& key)
{
    if (songs.press(key))
        return true;
    const auto action = actionOf(key);
    if (action == &SongDesk::save)
        saveSong();
    else if (action != nullptr)
        (desk.*action)();
    return action != nullptr;
}

void FilesArea::showTitle()
{
    title->show(desk.title(), desk.hasUnsavedChanges(), desk.isSaving());
}

void FilesArea::showSongs()
{
    canChangeSongs = desk.canChangeSongs();
    songs.show({.inView = desk.songInView(),
                .playing = desk.songPlaying(),
                .isAUnsaved = desk.hasUnsavedChanges(WhichSong::a),
                .isBUnsaved = desk.hasUnsavedChanges(WhichSong::b),
                .canChange = canChangeSongs});
    onSongsShown();
}

void FilesArea::showQuestion()
{
    const auto* question = desk.question();
#if defined(__EMSCRIPTEN__)
    const std::pair now{desk.questionNumber(), false};
    if (std::exchange(shown, now) == now)
        return;
#else
    auto* running = question == nullptr ? desk.runningExport() : nullptr;
    const std::pair now{desk.questionNumber(), running != nullptr};
    if (std::exchange(shown, now) == now)
        return;
    if (running != nullptr)
        return context.panels.showProgress(std::make_unique<ExportBox>(*running));
#endif
    if (question == nullptr)
        return context.panels.closeQuestion();
    auto box = std::make_unique<QuestionBox>(*question);
    box->onAnswer = [&songDesk = desk, number = now.first](int answer) { songDesk.answer(answer, number); };
    questionBox = box.get();
    context.panels.showQuestion(std::move(box));
}

void FilesArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void FilesArea::resized()
{
    title->setBounds(titlePlace(getLocalBounds()));
    auto buttons = getLocalBounds().reduced(spaceBeside, 0).withTrimmedTop(buttonTop).withHeight(buttonHeight);
    songs.setBounds(buttons.removeFromRight(switchWidth));
    buttons.removeFromRight(gapBeforeSwitch);
    if (cancel.isVisible()) {
        auto widthForCancel = (buttons.getWidth() - gapBetweenButtons) / 2;
#if defined(__EMSCRIPTEN__)
        if (fullscreen)
            widthForCancel = 46;
#endif
        cancel.setBounds(buttons.removeFromRight(widthForCancel));
        buttons.removeFromRight(gapBetweenButtons);
    }
#if defined(__EMSCRIPTEN__)
    if (fullscreen) {
        look::setSmallWords(song, cancel.isVisible());
        fullscreen->setBounds(buttons.removeFromRight(buttonHeight));
        buttons.removeFromRight(gapBetweenButtons);
    }
#endif
    song.setBounds(buttons);
}

} // namespace iconsequence
