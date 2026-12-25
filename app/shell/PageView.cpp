#include "../controls/ButtonGrid.h"
#include "../controls/ControlsArea.h"
#include "../files/FilesArea.h"
#include "../grid/GridArea.h"
#include "../keyboard/KeyboardArea.h"
#include "../songs/SongsArea.h"
#include "../sound/OverloadLine.h"
#include "../sound/SoundBar.h"
#include "../synth/SynthArea.h"
#include "Drawer.h"
#include "LargePanel.h"
#include "songfile/storage/FileNames.h"

namespace iconsequence {

namespace {
bool isSongFile(const juce::String& path)
{
    return isNamedLike(songFile, path.toStdString());
}

// The system closes the app with these, but only when nothing in the window has used the key.
bool closesTheApp(const juce::KeyPress& key)
{
    constexpr auto command = juce::ModifierKeys::commandModifier;
    return key == juce::KeyPress{'q', command, 0} || key == juce::KeyPress{'w', command, 0} ||
           key == juce::KeyPress{juce::KeyPress::F4Key, juce::ModifierKeys::altModifier, 0};
}
} // namespace

class PageView::Page final : public juce::Component, public PanelHost, private juce::KeyListener {
public:
    explicit Page(AppModel& model)
        : context(model.contextWith(*this)), everyRefresh(this, [&model] { model.refreshHeardPlayhead(); })
    {
        const auto bounds = layout::areaBounds();
        place(files, bounds.files);
        place(songs, bounds.songs);
        place(grid, bounds.grid);
        place(controls, bounds.controls);
        place(buttons, bounds.buttons);
        place(synth, bounds.synth);
        place(keyboard, bounds.keyboard);
        place(soundBar, bounds.soundBar);
        overload.setBounds(bounds.overload);
        addChildComponent(overload);
        overload.announce = [](const juce::String& text) {
            juce::AccessibilityHandler::postAnnouncement(text,
                                                         juce::AccessibilityHandler::AnnouncementPriority::medium);
        };
        setSize(layout::pageWidth, layout::pageHeight);
    }

    ~Page() override { listenForKeys(nullptr); }

    void openPanel(const juce::String& title, std::unique_ptr<juce::Component> content) override
    {
        isWindowOpen = false;
        open(title, std::move(content), layout::areaBounds().largePanel);
        controls.showPlay(true);
    }

    void closePanel() override
    {
        panel.reset();
        controls.showPlay(false);
        if (std::exchange(isWindowOpen, false))
            uncovered = juce::Time::getMillisecondCounter();
        guardKeys();
    }

    void openWindow(const juce::String& title, std::unique_ptr<juce::Component> content) override
    {
        isWindowOpen = true;
        open(title, std::move(content), layout::areaBounds().window);
    }

    void openDrawer(juce::Button& button, std::unique_ptr<juce::Component> content) override
    {
        focusedBeforeDrawer = getCurrentlyFocusedComponent();
        drawer = std::make_unique<Drawer>(button, std::move(content));
        drawer->onEscape = [this] { closeDrawer(); };
        drawer->onClickOutside = [this] {
            uncovered = juce::Time::getMillisecondCounter();
            closeDrawer();
        };
        addAndMakeVisible(*drawer);
        drawer->setBounds(getLocalBounds());
        guardKeys();
        if (drawer->isShowing())
            drawer->grabKeyboardFocus();
    }

    void closeDrawer() override
    {
        const auto hadFocus = drawer != nullptr && drawer->hasKeyboardFocus(true);
        drawer.reset();
        guardKeys();
        if (hadFocus && focusedBeforeDrawer != nullptr)
            focusedBeforeDrawer->grabKeyboardFocus();
    }

    void showQuestion(std::unique_ptr<juce::Component> newQuestion) override { cover(std::move(newQuestion), false); }
    void showProgress(std::unique_ptr<juce::Component> progress) override { cover(std::move(progress), true); }

    void closeQuestion() override
    {
        question.reset();
        if (!isWindowOpen)
            uncovered = juce::Time::getMillisecondCounter();
        guardKeys();
        focusPanel();
    }

    // A click can close what covers the page. The next one of a double click would then land on what was behind it
    // and could change a note, so the page takes no clicks until that time is over.
    bool hitTest(int, int) override
    {
        constexpr int longest = 1000; // The system's own time can be several seconds.
        const auto doubleClick = std::min(juce::MouseEvent::getDoubleClickTimeout(), longest);
        return isWindowOpen || question != nullptr || drawer != nullptr ||
               juce::Time::getMillisecondCounter() - uncovered >= static_cast<juce::uint32>(doubleClick);
    }

private:
    void cover(std::unique_ptr<juce::Component> newQuestion, bool letsShortcutsPass)
    {
        closeDrawer();
        question = std::move(newQuestion);
        questionLetsShortcutsPass = letsShortcutsPass;
        place(*question, getLocalBounds());
        guardKeys();
    }

    void open(const juce::String& title, std::unique_ptr<juce::Component> content, juce::Rectangle<int> bounds)
    {
        closeDrawer();
        panel = std::make_unique<LargePanel>(title, std::move(content));
        panel->onClose = [this] { closePanel(); };
        place(*panel, bounds);
        guardKeys();
        if (question != nullptr)
            question->toFront(false);
        else
            focusPanel();
    }

    void focusPanel()
    {
        if (panel != nullptr && panel->isShowing()) // Not while a picture is drawn or a test runs.
            panel->grabKeyboardFocus();
    }

    // Keys must not reach what is behind a window or a question. The transport and the piano listen to the
    // program's whole window, wherever the focus is. The listener that came last is asked first, so this joins
    // them anew each time.
    void guardKeys()
    {
        listenForKeys(nullptr);
        if (question != nullptr || isWindowOpen || drawer != nullptr)
            listenForKeys(getTopLevelComponent());
    }

    void listenForKeys(juce::Component* window)
    {
        if (guarded != nullptr)
            guarded->removeKeyListener(this);
        guarded = window;
        if (guarded != nullptr)
            guarded->addKeyListener(this);
    }

    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        if (key.isKeyCode(juce::KeyPress::tabKey)) // Goes from one control to the next.
            return false;
        // The focus can be nowhere, and Escape has to work all the same.
        if (drawer != nullptr)
            return drawer->keyPressed(key);
        auto& inFront = question != nullptr ? *question : *panel;
        const auto mayPass =
            (question == nullptr || questionLetsShortcutsPass) && (FilesArea::isShortcut(key) || closesTheApp(key));
        return inFront.keyPressed(key) || !mayPass;
    }

    void place(juce::Component& area, juce::Rectangle<int> bounds)
    {
        area.setBounds(bounds);
        addAndMakeVisible(area);
    }

    AppContext context;
    FilesArea files{context};
    SongsArea songs{context};
    GridArea grid{context};
    ControlsArea controls{context};
    ButtonGrid buttons{context};
    SynthArea synth{context};
    KeyboardArea keyboard{context};
    SoundBar soundBar{context};
    OverloadLine overload{context.sound};
    std::unique_ptr<LargePanel> panel;
    bool isWindowOpen = false;                 // The panel is one that covers the grid and the controls.
    std::unique_ptr<juce::Component> question; // Or the progress of something.
    bool questionLetsShortcutsPass = false;
    SafePointer<juce::Component> guarded;
    std::unique_ptr<Drawer> drawer; // Never open together with a window or a question.
    SafePointer<juce::Component> focusedBeforeDrawer;
    juce::uint32 uncovered = 0; // When the last window or question went away, in JUCE's milliseconds.
    juce::VBlankAttachment everyRefresh;
    juce::TooltipWindow tooltips{this};
};

PageView::PageView(AppModel& model) : desk(model.songDesk()), page(std::make_unique<Page>(model))
{
    setOpaque(true);
    addAndMakeVisible(*page);
    setSize(layout::pageWidth, layout::pageHeight);
}

PageView::~PageView() = default;

void PageView::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
}

void PageView::paintOverChildren(juce::Graphics& g)
{
    if (!hasDropHint)
        return;
    g.fillAll(look::colour::page.withAlpha(0.7f));
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText("Drop the song here to open it", getLocalBounds(), juce::Justification::centred);
}

bool PageView::isInterestedInFileDrag(const juce::StringArray& files)
{
    return std::ranges::any_of(files, isSongFile);
}

void PageView::filesDropped(const juce::StringArray& files, int, int)
{
    showDropHint(false);
    if (const auto song = std::ranges::find_if(files, isSongFile); song != files.end())
        desk.open(juce::File{*song});
}

void PageView::showDropHint(bool isShown)
{
    hasDropHint = isShown;
    repaint();
}

void PageView::resized()
{
    const juce::RectanglePlacement centred{juce::RectanglePlacement::centred};
    page->setTransform(centred.getTransformToFit(page->getLocalBounds().toFloat(), getLocalBounds().toFloat()));
}

} // namespace iconsequence
