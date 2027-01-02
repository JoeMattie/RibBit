#include "../about/Build.h"
#include "../about/Logo.h"
#include "../controls/ControlsArea.h"
#include "../controls/LeftShelf.h"
#include "../controls/ShortMessage.h"
#include "../controls/Tooltips.h"
#include "../controls/WindowKeys.h"
#include "../files/FilesArea.h"
#include "../files/OwnSkins.h"
#include "../grid/GridArea.h"
#include "../grid/GridKeys.h"
#include "../keyboard/KeyboardArea.h"
#include "../look/Skins.h"
#include "../mixer/ListeningVolumeControl.h"
#include "../options/LeavingSkin.h"
#include "../options/SettingsPage.h"
#include "../songs/SongsArea.h"
#include "../sound/OverloadLine.h"
#include "../synth/OwnPresets.h"
#include "../synth/SynthArea.h"
#include "Drawer.h"
#include "KeyGuide.h"
#include "LargePanel.h"
#include "LastInput.h"
#include "songfile/storage/FileNames.h"

namespace iconsequence {

namespace {
bool isSongFile(const juce::String& path)
{
    return isNamedLike(songFile, path.toStdString());
}

bool isSkinFile(const juce::String& path)
{
    return isNamedLike(look::skinFile, path.toStdString());
}

// The system or the window closes the app with these, but only when nothing on the page has used the key.
bool closesTheApp(const juce::KeyPress& key)
{
    constexpr auto command = juce::ModifierKeys::commandModifier;
    return key == juce::KeyPress{'q', command, 0} || key == juce::KeyPress{'w', command, 0} ||
           key == juce::KeyPress{juce::KeyPress::F4Key, juce::ModifierKeys::altModifier, 0};
}

// For Tab and Shift+Tab. Once something inside has the focus, JUCE goes round in there by itself.
bool tabInto(juce::Component& inFront, bool isBackwards)
{
    if (inFront.isParentOf(juce::Component::getCurrentlyFocusedComponent()))
        return false;
    const auto inside = juce::KeyboardFocusTraverser{}.getAllComponents(&inFront);
    if (!inside.empty())
        (isBackwards ? inside.back() : inside.front())->grabKeyboardFocus();
    return true; // Or else JUCE would go to something that is covered.
}

class Transport final : public juce::Component, private Workspace::Listener, private juce::Slider::Listener {
public:
    Transport(AppContext& context, LeftShelf::TransportButtons buttons, SongsArea& songs, ViewButton& write)
        : workspace(context.workspace), volume(context.listeningVolume, context.heard)
    {
        setTitle("Transport");
        setInterceptsMouseClicks(false, true);
        setFocusContainerType(FocusContainerType::focusContainer);
        const auto cell = [](int column, int row) {
            return juce::Rectangle{8 + column * 56, 6 + row * 50, 52, 44};
        };
        const auto place = [this](ToolButton& button, juce::Rectangle<int> bounds) {
            button.setMargins({});
            button.setBounds(bounds);
            addAndMakeVisible(button);
        };
        auto& group = songs.groupButton();
        group.setBounds(cell(0, 0));
        addAndMakeVisible(group);
        place(buttons.play, cell(1, 0));
        place(buttons.loop, cell(2, 0));
        place(follow, cell(3, 0));
        write.showPicture(ViewButton::Picture::write);
        write.setToggleable(true);
        place(write, cell(4, 0));
        const juce::Rectangle pad{291, 6, 94, 94};
        using Direction = StepButton::Direction;
        buttons.stepBack.placeInPad(pad, Direction::left);
        buttons.stepForward.placeInPad(pad, Direction::right);
        up.placeInPad(pad, Direction::up);
        down.placeInPad(pad, Direction::down);
        for (auto* button : {&up, &buttons.stepBack, &buttons.stepForward, &down})
            addAndMakeVisible(button);
        const auto vertical = [this, &songs](int tracks) {
            if (targetsPatterns)
                songs.moveSelector({.tracks = tracks});
            else if (!workspace.isDragging() || workspace.isSelecting())
                grid::handleKey(juce::KeyPress{tracks < 0 ? juce::KeyPress::upKey : juce::KeyPress::downKey}, workspace);
        };
        up.onClick = [vertical] { vertical(-1); };
        down.onClick = [vertical] { vertical(1); };
        volume.setBounds(cell(0, 1).getUnion(cell(2, 1)));
        addAndMakeVisible(volume);
        for (auto* child : volume.getChildren())
            if (auto* fader = dynamic_cast<juce::Slider*>(child)) {
                sliderValueChanged(fader);
                fader->addListener(this);
            }
        readout.setTitle("Playback volume value");
        readout.setAccessible(false); // The fader already announces its value.
        readout.setInterceptsMouseClicks(false, false);
        readout.setJustificationType(juce::Justification::centredRight);
        readout.setFont(look::font::label());
        readout.setBorderSize({});
        readout.setBounds(volume.getLocalBounds().removeFromRight(36).withHeight(NumberControl::captionHeight));
        volume.addAndMakeVisible(readout);
        place(buttons.undo, cell(3, 1));
        place(buttons.redo, cell(4, 1));

        follow.onClick = [this] { workspace.setRecordOn(!workspace.isRecordOn()); };
        workspace.addListener(this);
        modeChanged();
    }

    void setPatternTarget(bool patterns)
    {
        targetsPatterns = patterns;
        for (auto* button : {&up, &down}) {
            button->setEnabled(patterns || (!workspace.isGridCovered() && !workspace.isCloning()));
            button->setNeededFirst(patterns ? juce::String{} : neededToReachNotes(workspace));
        }
    }

    ~Transport() override { workspace.removeListener(this); }
    void paint(juce::Graphics& g) override
    {
        const auto top = getLocalBounds().withHeight(106);
        g.reduceClipRegion(top);
        look::drawPanel(g, top);
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        constexpr float k = 4.41828f; // Cubic control distance for an 8 px quarter circle.
        juce::Path panel;
        panel.startNewSubPath(9, 1);
        panel.lineTo(384, 1);
        panel.cubicTo(384 + k, 1, 392, 9 - k, 392, 9);
        panel.lineTo(392, 97);
        panel.cubicTo(392, 97 + k, 384 + k, 105, 384, 105);
        panel.lineTo(221, 105);
        panel.cubicTo(221 - k, 105, 213, 113 - k, 213, 113);
        panel.lineTo(213, 155);
        panel.cubicTo(213, 155 + k, 205 + k, 163, 205, 163);
        panel.lineTo(9, 163);
        panel.cubicTo(9 - k, 163, 1, 155 + k, 1, 155);
        panel.lineTo(1, 9);
        panel.cubicTo(1, 9 - k, 9 - k, 1, 9, 1);
        panel.closeSubPath();
        {
            juce::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(getLocalBounds().withTop(100));
            g.setColour(look::colour::panel);
            g.fillPath(panel);
        }
        g.setColour(juce::Colour{0xff97a3b3});
        g.strokePath(panel, juce::PathStrokeType{2});
    }

private:
    void sliderValueChanged(juce::Slider* fader) override
    {
        readout.setText(fader->getTextFromValue(fader->getValue()), juce::dontSendNotification);
    }

    void modeChanged() override
    {
        follow.setOn(workspace.isRecordOn());
    }

    Workspace& workspace;
    bool targetsPatterns = false;
    StepButton up{"", "", "Step up", "Moves the selector one row up"};
    StepButton down{"", "", "Step down", "Moves the selector one row down"};
    ToolButton follow{Icon::playheadLine, "Follow", "Follow",
                      "During playback, Write records keys or control changes at the playhead"};
    ListeningVolumeControl volume;
    juce::Label readout;
};

class EditBar final : public juce::Component {
public:
    explicit EditBar(SongsArea::EditButtons patterns)
    {
        setTitle("Edit target");
        setInterceptsMouseClicks(false, true);
        const auto add = [this](songs::SongButton& button, Icon icon) {
            button.footerIcon = icon;
            look::setSmallWords(button);
            addChildComponent(button);
        };
        add(patterns.addNew, Icon::automationNote);
        add(patterns.clone, Icon::clone);
        add(patterns.repeat, Icon::cloneToTheRight);
        add(patterns.remove, Icon::clear);
        add(patterns.copy, Icon::copy);
        add(patterns.pasteClones, Icon::paste);
        add(patterns.pasteRepeats, Icon::paste);
    }

    void showTarget(bool patterns, PatternSide side)
    {
        setDescription(patterns ? "Patterns" : side == PatternSide::notes ? "Notes" : "Automation");
    }
};

enum class Footer { play, instrument, effects };

class ViewButtonRow : public juce::Component {
public:
    explicit ViewButtonRow(juce::Colour outlineColour = juce::Colour{0xff42eb96}) : outline(outlineColour)
    {
        setFocusContainerType(FocusContainerType::focusContainer);
    }

    void paint(juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour{0xff101822});
        g.fillRoundedRectangle(box, 8);
        g.setColour(frameColour());
        g.drawRoundedRectangle(box, 8, 2);
    }

    void addButton(ToolButton& button, int x)
    {
        button.setBounds(x, 4, buttonWidth, look::size::touchTarget);
        addAndMakeVisible(button);
    }

    static constexpr int buttonWidth = 49;

private:
    virtual juce::Colour frameColour() const { return outline; }
    juce::Colour outline;
};

class SwitchRow final : public ViewButtonRow {
public:
    explicit SwitchRow(const bool& patterns) : editingPatterns(patterns) {}

private:
    juce::Colour frameColour() const override { return gridArrowColour(editingPatterns); }
    const bool& editingPatterns;
};

class ViewButtons final : public ViewButtonRow {
public:
    ViewButtons(ControlsArea& controls, SynthArea& synth)
        : automation(controls.automationButton()),
          mixer(controls.mixerButton()),
          edit(synth.editButton())
    {
        using Picture = ViewButton::Picture;
        const auto place = [](ViewButtonRow& row, ViewButton& button, Picture picture, int x) {
            button.showPicture(picture);
            button.setToggleable(true);
            row.addButton(button, x);
        };
        place(gridRow, automation, Picture::curve, 5);
        place(gridRow, controls.mixerButton().rack, Picture::rack, 58);
        place(gridRow, mixer, Picture::faders, 111);
        place(*this, piano, Picture::piano, 5);
        place(*this, edit, Picture::instrument, 58);
        place(*this, fx, Picture::frog, 111);
    }

    void showFooter(Footer footer, bool showsPiano)
    {
        piano.setOn(footer == Footer::play && showsPiano);
        edit.setOn(footer == Footer::instrument);
        fx.setOn(footer == Footer::effects);
    }

    ViewButtonRow gridRow;
    ViewButton &automation, &mixer, &edit;
    ViewButton piano{"", "Piano", "Piano", "Show the piano keys"};
    ViewButton fx{"", "FX Shelf", "FX Shelf", "Show or hide the pedal shelf"};
};
} // namespace

class PageView::Page final : public juce::Component,
                             public PanelHost,
#if !defined(__EMSCRIPTEN__)
                             private mcp::ViewControl,
#endif
                             private Workspace::Listener,
                             private juce::ChangeListener,
                             private Toggles::Listener,
                             private juce::AsyncUpdater,
                             private juce::Timer,
                             private juce::KeyListener {
public:
    AppContext& appContext() { return context; }

    explicit Page(AppModel& model)
        : context(model.contextWith(*this)), everyRefresh(this, [&model] { model.refreshHeardPlayhead(); })
    {
        const auto bounds = layout::areaBounds();
        controls.mixerButton().graph.onClick = [this] {
            const bool restore = !gridView.getViewedComponent() && graphScroll.has_value();
            controls.mixerButton().toggleGraph(grid);
            if (restore)
                gridView.setViewPosition(0, *graphScroll);
        };
        grid.isRotateOn = [this] { return shelf.selectionButtons().rotate.getToggleState(); };
        songs.setRotateMode(grid.isRotateOn);
        shelf.canRotatePatterns = [this] { return songs.canRotatePatterns(); };
        grid.openAutomationGraph = [this] {
            auto& mixerButton = controls.mixerButton();
            if (!mixerButton.graph.getToggleState())
                mixerButton.toggleGraph(grid);
        };
        grid.deleteIfEditingPatterns = [this] {
            if (!editingPatterns)
                return false;
            if (!keys.isRepeat())
                songs.deleteSelection();
            return true;
        };
        songs.onShelfButtonsChanged = [this] { shelf.refresh(); };
        shelf.selectPatterns = [this] { songs.pressSelect(); };
        shelf.stepPattern = [this](int steps) { songs.moveSelector({.steps = steps}); };
        shelf.changePatternNumber = [this](int step) { songs.changePatternNumber(step); };
        shelf.canChangePatternNumber = [this](int step) { return songs.canChangePatternNumber(step); };
        files.placeOptions(controls.optionsButton());
        place(files, bounds.files);
        place(songs, bounds.songs);
        place(transport, bounds.transport.withBottom(bounds.gridViews.getBottom()));
        place(grid, bounds.grid);
        addChildComponent(gridView);
        gridView.setScrollBarsShown(true, false);
        gridView.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
        const auto selection = shelf.selectionButtons();
        const auto playback = synth.playbackButtons();
        const auto notes = shelf.editButtons();
        const auto surfaces = keyboard.surfaceButtons();
        shelf.setNewAutomationButton(controls.newAutomationButton());
        shelf.addPlayingColumn(controls.setNotesButton(), surfaces.pads, surfaces.computer, surfaces.keytar,
                               playback.metronome);
        place(shelf, bounds.shelf);
        auto commands = bounds.controls;
        constexpr int inset = 5;
        switchRow.addButton(switchGrid, inset);
        place(switchRow, commands.removeFromLeft(ViewButtonRow::buttonWidth + 2 * inset)
                             .withHeight(bounds.gridViews.getHeight()));
        commands.removeFromLeft(6);
        commands.setRight(bounds.gridViews.getX() - 11);
        place(controls, commands);
        place(edits, commands);
        const auto patterns = songs.editButtons();
        switchGrid.onClick = [this] { targetPatterns(!editingPatterns); };
        controls.placeFooter({notes.toStart, notes.clear, notes.clone, notes.cloneToTheRight,
                              selection.select, selection.rotate, playback.halfSpeed, playback.reverse},
                             {patterns.addNew, patterns.clone, patterns.repeat, patterns.remove, patterns.copy,
                              patterns.pasteClones, patterns.pasteRepeats},
                             [this] { refreshHotkeys(); });
        addMouseListener(&wheel, true);
        songs.addMouseListener(this, true);
        songs.groupButton().addMouseListener(this, false);
        grid.addMouseListener(this, true);
        targetPatterns(false);
        synth.addEntryButtons(octaveButtons);
        place(synth, bounds.synth);
        place(keyboard, bounds.keyboard);
        place(views.gridRow, bounds.gridViews);
        place(views, bounds.footerViews);
        views.piano.onClick = [this] {
            if (footer == Footer::instrument)
                return returnToPlaying(Exit::set);
            keyboard.showPiano();
            if (footer == Footer::effects)
                showMixer(mixerLayout, false);
        };
        views.fx.onClick = [this] { toggleShelf(); };
        keyboard.onSurfaceChange = [this] { refreshFooter(); };
        refreshFooter();
        place(logo, bounds.logo);
        logo.setInterceptsMouseClicks(true, false);
        logo.setMouseClickGrabsKeyboardFocus(false);
        logo.setTooltip("Keyboard shortcuts. For the manual, choose Help in Options.");
        logo.addMouseListener(this, false);
        soundWarning.setBounds(bounds.soundWarning);
        addChildComponent(soundWarning);
        soundWarning.announce = [](const juce::String& text) {
            juce::AccessibilityHandler::postAnnouncement(text,
                                                         juce::AccessibilityHandler::AnnouncementPriority::medium);
        };
        message.setBounds(bounds.message);
        addChildComponent(message);
        // Right after the start the window itself has the focus, and when a button goes grey, JUCE takes the focus from
        // it and gives it to nobody. Tab would do nothing then.
        keys.onDown = [this](const juce::KeyPress& key) {
            if (key == juce::KeyPress{juce::KeyPress::escapeKey})
                return escapeHadNothingToEnd(key);
            if (key.isKeyCode(juce::KeyPress::tabKey)) {
                if (!isParentOf(getCurrentlyFocusedComponent()))
                    grid.grabKeyboardFocus();
                else if (tabBetweenGrids(key.getModifiers().isShiftDown()))
                    return true;
            }
            return false; // So that JUCE goes on from the grid.
        };
        keys.onRelease = [this] { lastInput.keyWentUp(); };
        lastInput.onReturn = [this] { context.ownPresets.refreshFromDisk(); };
        files.onSongsShown = [this] { refreshHotkeys(); };
        context.workspace.addListener(this);
        context.songChanges.addChangeListener(this);
        context.toggles.addListener(this);
#if !defined(__EMSCRIPTEN__)
        context.mcp.setViewControl(this);
#endif
        setSize(layout::pageWidth, layout::pageHeight);
    }

    ~Page() override
    {
#if !defined(__EMSCRIPTEN__)
        context.mcp.setViewControl(nullptr);
#endif
        cancelPendingUpdate();
        removeMouseListener(&wheel);
        context.toggles.removeListener(this);
        context.songChanges.removeChangeListener(this);
        context.workspace.removeListener(this);
        listenForKeys(nullptr);
    }

    void openPanel(const juce::String& title, std::unique_ptr<juce::Component> content) override
    {
        isWindowOpen = false;
        open(title, std::move(content), layout::areaBounds().panelTitle, layout::areaBounds().largePanel);
    }

    void returnToPlaying(Exit choice) override
    {
        const auto& song = context.editor.song();
        const auto chosen = context.workspace.instrumentForEditing();
        if (choice == Exit::set && song.findInstrument(chosen) && !song.trackLock &&
            (!beforeEdit.pad || song.padInstrument(*beforeEdit.pad) != chosen)) {
            beforeEdit.pad.reset();
            beforeEdit.instrument = chosen;
        }
        keyboard.restorePlayingState(beforeEdit);
        closePanel();
    }

    void closePanel() override
    {
        auto* panel = frontPanel();
        if (drawer != nullptr && panel != nullptr && panel->isParentOf(&drawer->openedBy()))
            closeDrawer(); // Its button goes with the panel.
        const bool keepMixer = other != nullptr && mixer != nullptr;
        // Removing the grid from the viewport takes away its focus.
        if (!keepMixer)
            layoutGrid(MixerLayout::hidden);
        giveFocusBack(panel, focusedBeforePanel);
        if (panel != nullptr && panel->isParentOf(focusedBeforeQuestion.get()))
            focusedBeforeQuestion = focusedBeforePanel; // The question that is in front stays.
        other.reset();
        footer = Footer::play;
        if (keepMixer) {
            showMixer(mixerLayout, false);
            return;
        }
        mixer.reset();
        refreshFooter();
        files.refreshButtons();
        const bool wasWindow = std::exchange(isWindowOpen, false);
        if (wasWindow)
            pauseClicks();
        guardKeys();
        if (wasWindow)
            keyboard.coverClosed();
    }

    void openWindow(const juce::String& title, std::unique_ptr<juce::Component> content) override
    {
        isWindowOpen = true;
        open(title, std::move(content), layout::areaBounds().windowTitle, layout::areaBounds().window);
    }

    void openDrawer(juce::Button& button, std::unique_ptr<juce::Component> content) override
    {
        context.workspace.cancelHalfDone();
        focusedBeforeDrawer = getCurrentlyFocusedComponent();
        drawer = std::make_unique<Drawer>(button, std::move(content));
        auto* panel = frontPanel();
        drawer->isButtonCovered = panel != nullptr && !panel->isParentOf(&button) &&
                                  panel->covers(getLocalArea(&button, button.getLocalBounds()));
        drawer->onEscape = [this] { closeDrawer(); };
        drawer->onClickOutside = [this] {
            pauseClicks();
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
        giveFocusBack(drawer.get(), focusedBeforeDrawer);
        drawer.reset();
        guardKeys();
    }

    bool isDrawerOpen() const override { return drawer != nullptr; }

    void showQuestion(std::unique_ptr<juce::Component> newQuestion) override { cover(std::move(newQuestion), false); }
    void showProgress(std::unique_ptr<juce::Component> progress) override { cover(std::move(progress), true); }

    void closeQuestion() override
    {
        const bool wasCovered = question != nullptr;
        giveFocusBack(question.get(), focusedBeforeQuestion);
        question.reset();
        pauseClicks();
        guardKeys();
        if (getCurrentlyFocusedComponent() == nullptr)
            focusPanel();
        lastInput.followFocus();
        lastInput.questionWent(); // Or Return would also press the button that has the keyboard again.
        if (wasCovered)
            keyboard.coverClosed();
    }

    void showHotkeys(bool areShown) override
    {
        setGuideMode(areShown ? GuideMode::temporary : GuideMode::hidden);
    }

#if !defined(__EMSCRIPTEN__)
    void takeSkin(const juce::File& file)
    {
        context.ownSkins.bring(file, [here = SafePointer<Page>{this}](const std::filesystem::path& brought) {
            if (here != nullptr)
                beforeLeavingSkin(here->context, [here, brought] {
                    if (here == nullptr)
                        return;
                    auto& ownSkins = here->context.ownSkins;
                    const auto* kept = ownSkins.find(brought); // Saving the old one can have changed this very file.
                    if (kept == nullptr)
                        return;
                    look::choose(kept->withFile(), here->context.settings, *here->getTopLevelComponent());
                    ownSkins.changes.sendChangeMessage(); // The settings can be open.
                });
        });
    }

#endif
    // A frame around slots at the edge of the grid reaches a little outside it. When only that part has to be drawn,
    // JUCE leaves the grid out. A Mac draws each changed place alone, so this happens often there.
    void paint(juce::Graphics& g) override
    {
        const auto place = g.getClipBounds();
        if (gridView.getViewedComponent())
            return;
        const auto inside = grid.getBounds();
        if (place.intersects(inside) || !place.intersects(inside.expanded(static_cast<int>(grid::outlineReach))))
            return;
        g.setOrigin(inside.getPosition());
        grid.paint(g);
    }

    bool isPageInReach() const override { return drawer != nullptr || (question == nullptr && !isWindowOpen); }

#if !defined(__EMSCRIPTEN__)
    mcp::ViewSnapshot currentView() override
    {
        mcp::ViewSnapshot snapshot;
        snapshot.hasLiveUi = true;
        snapshot.songWindowOpen = isWindowOpen && files.isSongWindowOpen();
        snapshot.instrumentsOpen = footer == Footer::instrument;
        snapshot.fxShelfOpen = footer == Footer::effects;
        snapshot.rackOpen = controls.mixerButton().showsRack();
        snapshot.mixerOpen = mixer != nullptr && (mixerLayout == MixerLayout::faders || mixerLayout == MixerLayout::full);
        snapshot.automationSide = context.workspace.side() == PatternSide::automation;
        snapshot.pianoVisible = footer == Footer::play && keyboard.showsPiano() && !isWindowOpen;

        if (snapshot.songWindowOpen)
            snapshot.activeView = mcp::ViewPanel::song;
        else if (snapshot.instrumentsOpen)
            snapshot.activeView = mcp::ViewPanel::instruments;
        else if (snapshot.fxShelfOpen)
            snapshot.activeView = mcp::ViewPanel::fxShelf;
        else if (snapshot.rackOpen)
            snapshot.activeView = mcp::ViewPanel::rack;
        else if (snapshot.mixerOpen)
            snapshot.activeView = mcp::ViewPanel::mixer;
        else if (snapshot.automationSide)
            snapshot.activeView = mcp::ViewPanel::automation;
        else
            snapshot.activeView = mcp::ViewPanel::piano;
        return snapshot;
    }

    bool showView(mcp::ViewPanel target) override
    {
        if (question != nullptr)
            return false;
        closeDrawer();

        const auto closeAllOverlays = [this](Exit choice) {
            if (isWindowOpen)
                closePanel();
            if (footer == Footer::instrument)
                returnToPlaying(choice);
            if (other != nullptr)
                closePanel();
            if (mixer != nullptr)
                closePanel();
        };

        switch (target) {
        case mcp::ViewPanel::song:
            if (!files.isSongWindowOpen())
                files.openSongWindow();
            return files.isSongWindowOpen();
        case mcp::ViewPanel::piano:
            closeAllOverlays(Exit::set);
            keyboard.showPiano();
            context.workspace.showSide(PatternSide::notes);
            refreshFooter();
            files.refreshButtons();
            return true;
        case mcp::ViewPanel::automation:
            closeAllOverlays(Exit::cancel);
            context.workspace.showSide(PatternSide::automation);
            return context.workspace.side() == PatternSide::automation;
        case mcp::ViewPanel::instruments:
            if (isWindowOpen)
                closePanel();
            if (footer != Footer::instrument) {
                if (!views.edit.isEnabled())
                    return false;
                views.edit.onClick();
            }
            return footer == Footer::instrument;
        case mcp::ViewPanel::fxShelf:
            if (isWindowOpen)
                closePanel();
            if (footer != Footer::effects) {
                if (mixer == nullptr) {
                    footer = Footer::effects;
                    views.mixer.onClick();
                } else {
                    showMixer(mixerLayout, true);
                }
            }
            return footer == Footer::effects;
        case mcp::ViewPanel::mixer:
            if (isWindowOpen)
                closePanel();
            if (footer == Footer::instrument)
                returnToPlaying(Exit::cancel);
            if (mixer == nullptr) {
                footer = Footer::play;
                views.mixer.onClick();
            } else {
                showMixer(MixerLayout::faders, false);
            }
            return mixer != nullptr && (mixerLayout == MixerLayout::faders || mixerLayout == MixerLayout::full);
        case mcp::ViewPanel::rack:
            if (isWindowOpen)
                closePanel();
            if (footer == Footer::instrument)
                returnToPlaying(Exit::cancel);
            if (footer == Footer::effects && mixer != nullptr)
                showMixer(mixerLayout, false);
            if (!controls.mixerButton().showsRack())
                controls.mixerButton().rack.onClick();
            return controls.mixerButton().showsRack();
        }
        return false;
    }
#endif

    bool hitTest(int x, int y) override
    {
        // Zero means no pause. In a browser the clock starts at navigation.
        return (clicksPausedAt == 0 || !isWithinDoubleClick(clicksPausedAt)) &&
               !lastInput.wouldMissItsTarget(juce::Point{x, y}.toFloat());
    }

private:
    // Everything on the page has been asked before, and nothing lies over it. Always uses the key, or a Mac would beep.
    bool escapeHadNothingToEnd(const juce::KeyPress& key)
    {
        const auto isHeld = lastInput.isHeldEscape(key);
        const auto isPressed = juce::Desktop::getInstance().getNumDraggingMouseSources() > 0; // Or a finger is down.
        if (!isHeld && !isPressed && !context.workspace.isDragging())
            files.openSongWindow();
        return true;
    }

    // A click can close a window, a question or the drawer. The next one of a double click would then land on what
    // comes to the front, and could change a note, open a song or answer the next question. So nothing takes clicks
    // until that time is over. After a key, there is no such click to come.
    void pauseClicks() { clicksPausedAt = lastInput.wasClick() ? juce::Time::getMillisecondCounter() : 0; }

    void cover(std::unique_ptr<juce::Component> newQuestion, bool letsShortcutsPass)
    {
        context.workspace.cancelHalfDone();
        closeDrawer();
        if (question != nullptr)
            pauseClicks();
        else
            focusedBeforeQuestion = focusedPart(); // Before the first one, when several follow each other.
        question = std::move(newQuestion);
        questionLetsShortcutsPass = letsShortcutsPass;
        place(*question, getLocalBounds());
        lastInput.questionCame();
        guardKeys();
    }

    MixerLayout mixerLayout = MixerLayout::hidden;

    void showMixerLayout(MixerLayout next) override
    {
        showMixer(next, footer == Footer::effects);
    }

    void showEffectShelf() override
    {
        if (footer != Footer::effects)
            showMixer(mixerLayout, true);
    }

    void toggleShelf()
    {
        if (mixer == nullptr) {
            footer = Footer::effects;
            views.mixer.onClick();
            return;
        }
        showMixer(mixerLayout, footer != Footer::effects);
    }

    void showMixer(MixerLayout board, bool effects)
    {
        if (effects) {
            other.reset();
            footer = Footer::effects;
        } else if (footer == Footer::effects) {
            footer = Footer::play;
        }
        if (board == MixerLayout::hidden && !effects) {
            if (other == nullptr)
                return closePanel();
            mixer.reset();
        }
        const auto boardArea = layoutGrid(board);
        if (mixer)
            mixer->showMixerParts(board, effects, boardArea);
        controls.mixerButton().refreshRack();
        views.mixer.setOn(board == MixerLayout::faders || board == MixerLayout::full);
        present();
    }

    void open(const juce::String& title, std::unique_ptr<juce::Component> content, juce::Rectangle<int> titlePart,
              juce::Rectangle<int> contentPart)
    {
        context.workspace.cancelHalfDone();
        closeDrawer();
        auto* panel = frontPanel();
        if (panel == nullptr || !panel->hasKeyboardFocus(true))
            focusedBeforePanel = getCurrentlyFocusedComponent();
#if defined(__EMSCRIPTEN__)
        if (dynamic_cast<SettingsPage*>(content.get()) != nullptr)
            focusedBeforePanel = &grid;
#endif
        const bool isMixer = dynamic_cast<PanelOverGrid*>(content.get()) != nullptr;
        const bool isInstrument = dynamic_cast<SynthPage*>(content.get()) != nullptr;
        auto frame = std::make_unique<LargePanel>(title, std::move(content), !isInstrument);
        if (isInstrument && footer != Footer::instrument)
            beforeEdit = keyboard.playingState();
        frame->onClose = [this, isInstrument] {
            if (isInstrument)
                returnToPlaying(Exit::cancel);
            else
                closePanel();
        };
        // Shift with an arrow key works beside a panel that leaves the grid free, and a screen reader can press Clone.
        frame->onEscape = [&workspace = context.workspace] {
            const bool wasBusy = workspace.isHalfDone() || workspace.isCarrying();
            workspace.cancelHalfDone();
            workspace.putCarriedBack();
            return wasBusy;
        };
        if (isInstrument)
            titlePart.setRight(getLocalArea(&octaveButtons, octaveButtons.getLocalBounds()).getX() - look::size::gap);
        frame->place(titlePart, contentPart, layout::areaBounds().grid, layout::areaBounds().panelRow);
        addAndMakeVisible(*frame);
        if (isMixer) {
            mixer = std::move(frame);
            const bool effects = footer == Footer::effects;
            if (footer != Footer::instrument)
                other.reset();
            return showMixer(effects ? MixerLayout::hidden : MixerLayout::faders, effects);
        }
        other = std::move(frame);
        footer = isInstrument ? Footer::instrument : Footer::play;
        if (isInstrument && mixer != nullptr && mixer->showsBoard())
            return showMixer(mixerLayout, false);
        mixer.reset();
        layoutGrid(MixerLayout::hidden);
        present();
    }

    juce::Rectangle<int> layoutGrid(MixerLayout board)
    {
        mixerLayout = board;
        const auto area = layout::areaBounds().grid;
        context.workspace.setGridCovered(board == MixerLayout::full);
        if (board == MixerLayout::hidden) {
            if (gridView.getViewedComponent()) {
                graphScroll = gridView.getViewPositionY();
                gridView.setVisible(false);
                gridView.setViewedComponent(nullptr);
                grid.setBounds(area);
                addAndMakeVisible(grid, getIndexOfChildComponent(&gridView));
            }
            return {};
        }

        gridView.setVisible(board != MixerLayout::full);
        if (board == MixerLayout::full)
            return area;

        const auto height = juce::roundToInt(grid.slotPlaces().slot({trackCount / 2 - 1, 0}).getBottom());
        auto boardArea = area;
        gridView.setBounds(board == MixerLayout::faders ? boardArea.removeFromTop(height)
                                                       : boardArea.removeFromBottom(height));
        if (!gridView.getViewedComponent()) {
            grid.setSize(area.getWidth() - gridView.getScrollBarThickness(), area.getHeight());
            gridView.setViewedComponent(&grid, false);
            revealTrack();
        }
        return boardArea;
    }

    void revealTrack()
    {
        if (!gridView.isVisible())
            return;
        const auto row = grid.slotPlaces().trackLabel(context.workspace.cursor().track).toNearestInt();
        const auto visible = gridView.getViewArea();
        if (row.getY() < visible.getY())
            gridView.setViewPosition(0, row.getY());
        else if (row.getBottom() > visible.getBottom())
            gridView.setViewPosition(0, row.getBottom() - visible.getHeight());
    }

    void refreshFooter()
    {
        views.showFooter(footer, keyboard.showsPiano());
        auto* panel = frontPanel();
        for (auto* control : shelf.getChildren())
            control->setAccessible(panel == nullptr || !panel->covers(getLocalArea(control, control->getLocalBounds())));
    }

    void present()
    {
        refreshFooter();
        files.refreshButtons();
        guardKeys();
        if (question == nullptr)
            return focusPanel();
        focusedBeforeQuestion = frontPanel();
        question->toFront(false);
    }

    void focusPanel()
    {
        auto* panel = frontPanel();
        if (panel == nullptr || !panel->isShowing()) // Not while a picture is drawn or a test runs.
            return;
        // Closing a pedal display can already have given the keyboard back to Edit.
        if (panel != mixer.get() || !panel->hasKeyboardFocus(true))
            panel->grabKeyboardFocus();
        lastInput.followFocus();
    }

    // An export can end while another program is in front, and JUCE says then that nothing has the focus.
    juce::Component* focusedPart() const
    {
        const auto* window = getPeer();
        const auto isBehind = window != nullptr && !window->isFocused();
        return isBehind ? window->getLastFocusedSubcomponent() : getCurrentlyFocusedComponent();
    }

    // Not when somebody has clicked beside what closes. The focus can also have been nowhere before. What had it can be
    // gone, hidden or off by now. JUCE would then give it to some other button, or to none, and Tab would do nothing.
    void giveFocusBack(juce::Component* closing, const juce::WeakReference<juce::Component>& before)
    {
        if (closing == nullptr || !closing->hasKeyboardFocus(true))
            return;
        closing->giveAwayKeyboardFocus();
        if (before != nullptr && mayHaveFocus(*before))
            before->grabKeyboardFocus();
        else if (closing != frontPanel() && frontPanel() != nullptr)
            focusPanel();
        else if (before != nullptr || before.wasObjectDeleted())
            grid.grabKeyboardFocus();
    }

    // A button can have turned into a question, such as Replace, while Options lay over it. Return must not answer that
    // before somebody has gone there.
    static bool mayHaveFocus(const juce::Component& part)
    {
        const auto* button = dynamic_cast<const juce::Button*>(&part);
        return part.isShowing() && part.isEnabled() && (button == nullptr || !look::hasWarning(*button));
    }

    // Keys must not reach what is behind a window or a question, and beside a panel, Tab and Escape are for the panel.
    // The transport and the piano listen to the program's whole window, wherever the focus is. The listener that came
    // last is asked first, so this joins them anew each time.
    void guardKeys()
    {
        showHotkeys(false); // They are for what could be seen until now.
        listenForKeys(nullptr);
        if (question != nullptr || frontPanel() != nullptr || drawer != nullptr)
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

    juce::Component& partInFront() const
    {
        if (drawer != nullptr)
            return *drawer;
        return question != nullptr ? *question : *frontPanel();
    }

    // Keep the pattern edits in the header's Tab order even though they share the note buttons' places.
    bool tabBetweenGrids(bool backwards)
    {
        if (context.workspace.isHalfDone())
            return false;
        auto* focused = getCurrentlyFocusedComponent();
        juce::KeyboardFocusTraverser order;
        auto* group = &songs.groupButton();
        if (backwards ? order.getPreviousComponent(focused) == group : focused == group) {
            targetPatterns(true);
            return tabInto(edits, backwards);
        }
        if (editingPatterns && edits.hasKeyboardFocus(true)) {
            const auto buttons = order.getAllComponents(&edits);
            if (focused == (backwards ? buttons.front() : buttons.back())) {
                group->grabKeyboardFocus();
                if (!backwards)
                    group->moveKeyboardFocusToSibling(true);
                targetPatterns(false);
                return true;
            }
        }
        return false;
    }

    void targetPatterns(bool patterns)
    {
        lastSide = context.workspace.side();
        if (editingPatterns != patterns)
            switchGrid.change(patterns ? Icon::patternGrid : Icon::noteGrid, "", "Switch grid focus", switchExplanation);
        editingPatterns = patterns;
        switchRow.repaint();
        songs.setSelectorColour(patterns ? &look::Skin::active : &look::Skin::outline);
        grid.setSelectorColour(patterns ? &look::Skin::outline : &look::Skin::active);
        switchGrid.setEnabled(context.workspace.canEditNotes());
        switchGrid.setNeededFirst(neededToReachNotes(context.workspace));
        edits.showTarget(patterns, lastSide);
        controls.setPatternTarget(patterns);
        shelf.setPatternTarget(patterns);
        transport.setPatternTarget(patterns);
        refreshHotkeys();
    }

    void refreshHotkeys()
    {
        if (keyGuide != nullptr)
            triggerAsyncUpdate();
    }

    enum class GuideMode { hidden, waiting, temporary, pinned };
    static constexpr int hoverDelayMs = 1000;

    void setGuideMode(GuideMode mode)
    {
        stopTimer();
        guideMode = isPageInReach() ? mode : GuideMode::hidden;
        if (guideMode == GuideMode::waiting) {
            hoverStarted = juce::Time::getMillisecondCounter();
            startTimer(hoverDelayMs);
        }
        cancelPendingUpdate();
        keyGuide.reset();
        if (guideMode == GuideMode::hidden || guideMode == GuideMode::waiting)
            return;
        keyGuide = std::make_unique<KeyGuide>(*this, [](char place) { return systemLetterAt(place); });
        addAndMakeVisible(*keyGuide);
    }

    void timerCallback() override
    {
        // JUCE can count time before startTimer in the first tick.
        const auto elapsed = juce::Time::getMillisecondCounter() - hoverStarted;
        if (elapsed < hoverDelayMs)
            startTimer(hoverDelayMs - static_cast<int>(elapsed));
        else
            setGuideMode(GuideMode::temporary);
    }

    void handleAsyncUpdate() override
    {
        if (keyGuide != nullptr)
            setGuideMode(guideMode);
    }

    void mouseEnter(const juce::MouseEvent& event) override
    {
        if (event.originalComponent == &logo && guideMode != GuideMode::pinned)
            setGuideMode(event.source.isMouse() ? GuideMode::waiting : GuideMode::temporary);
    }

    void mouseExit(const juce::MouseEvent& event) override
    {
        if (event.originalComponent == &logo && guideMode != GuideMode::pinned)
            setGuideMode(GuideMode::hidden);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        auto* part = event.originalComponent;
        if (part == &logo && event.source.isMouse() && event.mods.isLeftButtonDown())
            setGuideMode(guideMode == GuideMode::pinned ? GuideMode::hidden : GuideMode::pinned);
        const bool patterns = part == &songs || part == &songs.groupButton() || songs.isParentOf(part);
        if (patterns || part == &grid || grid.isParentOf(part)) {
            if (context.workspace.openPatternSelection())
                context.workspace.cancelHalfDone();
            targetPatterns(patterns);
        }
    }

    void selectionChanged() override
    {
        graphScroll.reset();
        revealTrack();
        // A pattern tap can move the write track while the note grid still has keyboard focus.
        if (editingPatterns && grid.hasKeyboardFocus(true) && !songs.isTappingSlot())
            targetPatterns(false);
        else
            refreshHotkeys();
    }

    void shownPlaceChanged() override { refreshHotkeys(); }

    void modeChanged() override
    {
        files.refreshButtons();
        views.gridRow.repaint();
        views.repaint();
        const bool hiddenSwitch = context.workspace.isGridCovered() && controls.mixerButton().showsRack();
        const bool keepTarget = hiddenSwitch || lastSide == context.workspace.side();
        targetPatterns(context.workspace.openPatternSelection() ||
                       (editingPatterns && keepTarget && !context.workspace.isHalfDone()));
    }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshHotkeys(); }
    void togglesChanged() override { refreshHotkeys(); }
    void letGoOfSong() override { lastInput.endPresses(); }

    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        if (lastInput.isHeldEscape(key))
            return true;
        auto& inFront = partInFront();
        if (key.isKeyCode(juce::KeyPress::tabKey)) {
            if (&inFront == other.get() && mixer != nullptr && mixer->hasKeyboardFocus(true))
                return tabInto(*mixer, key.getModifiers().isShiftDown());
            return tabInto(inFront, key.getModifiers().isShiftDown());
        }
        // The focus can be nowhere or on the page, and Escape has to work all the same.
        if (isPageInReach())
            return inFront.keyPressed(key);
        // Closing does with a question what the close button of the window does, so those keys always pass.
        const auto mayPass =
            closesTheApp(key) || ((question == nullptr || questionLetsShortcutsPass) && files.isShortcut(key));
        return inFront.keyPressed(key) || !mayPass;
    }

    void place(juce::Component& area, juce::Rectangle<int> bounds)
    {
        area.setBounds(bounds);
        addAndMakeVisible(area);
    }

    AppContext context;
    ShortMessage message{context.workspace}; // Before the areas, so that it hears what they say when they begin.
    FilesArea files{context};
    SongsArea songs{context};
    GridArea grid{context};
    struct WheelListener final : juce::MouseListener {
        explicit WheelListener(Page& owner) : page(owner) {}

        void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails&) override
        {
            if (event.originalComponent != &page.grid && !page.grid.isParentOf(event.originalComponent))
                page.grid.ignoreWheelUntilRest();
            page.songs.wheelOutsideStrip(event);
        }

        Page& page;
    } wheel{*this};
    juce::Viewport gridView;
    std::optional<int> graphScroll;
    LeftShelf shelf{context};
    ControlsArea controls{context};
    Transport transport{context, shelf.transportButtons(), songs, controls.writeButton()};
    static constexpr auto switchExplanation =
        "Switch the direction pad and edit buttons between the Pattern Grid and the Note Grid";
    ToolButton switchGrid{Icon::noteGrid, "", "Switch grid focus", switchExplanation};
    EditBar edits{songs.editButtons()};
    bool editingPatterns = false;
    SwitchRow switchRow{editingPatterns};
    PatternSide lastSide = PatternSide::notes;
    SynthArea synth{context};
    KeyboardArea keyboard{context};
    juce::Component& octaveButtons = keyboard.entryButtons();
    ViewButtons views{controls, synth};
    KeyboardArea::PlayingState beforeEdit = keyboard.playingState();
    Footer footer = Footer::play;
    Logo logo{juce::Justification::bottomLeft, thisBuild().version};
    OverloadLine soundWarning{context.sound, OverloadLine::Room::fewWords};
    WindowKeys keys{*this}; // What lies over the page gets them first.
    std::unique_ptr<LargePanel> mixer, other;
    LargePanel* frontPanel() const { return other != nullptr ? other.get() : mixer.get(); }
    bool isWindowOpen = false;                 // The panel is one that covers the grid and the controls.
    std::unique_ptr<juce::Component> question; // Or the progress of something.
    bool questionLetsShortcutsPass = false;
    SafePointer<juce::Component> guarded;
    GuideMode guideMode = GuideMode::hidden;
    juce::uint32 hoverStarted = 0;
    std::unique_ptr<KeyGuide> keyGuide;
    std::unique_ptr<Drawer> drawer; // Never open together with a window or a question.
    // They know if it was deleted.
    juce::WeakReference<juce::Component> focusedBeforeDrawer, focusedBeforePanel, focusedBeforeQuestion;
    LastInput lastInput{*this, [this] { return question.get(); }};
    juce::uint32 clicksPausedAt = 0; // In JUCE's milliseconds.
    juce::VBlankAttachment everyRefresh;
    Tooltips tooltips{this};
};

PageView::PageView(AppModel& model) : desk(model.songDesk()), page(std::make_unique<Page>(model))
{
    setOpaque(true);
    addAndMakeVisible(refused); // Behind the page.
    addAndMakeVisible(*page);
    setSize(layout::pageWidth, layout::pageHeight);
}

PageView::~PageView() = default;

AppContext& PageView::appContext()
{
    return page->appContext();
}

void PageView::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
}

void PageView::paintOverChildren(juce::Graphics& g)
{
    if (dropHint.isEmpty())
        return;
    g.fillAll(look::colour::page.withAlpha(0.7f));
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(dropHint, getLocalBounds(), juce::Justification::centred);
}

bool PageView::isInterestedInFileDrag(const juce::StringArray& files)
{
#if defined(__EMSCRIPTEN__)
    juce::ignoreUnused(files);
    return false;
#else
    return std::ranges::any_of(files, isSongFile) || std::ranges::any_of(files, isSkinFile);
#endif
}

void PageView::fileDragEnter(const juce::StringArray& files, int, int)
{
#if defined(__EMSCRIPTEN__)
    juce::ignoreUnused(files);
#else
    showDropHint(std::ranges::any_of(files, isSongFile) ? "Drop the song here to open it"
                                                        : "Drop the skin here to give the app its colours");
#endif
}

void PageView::filesDropped(const juce::StringArray& files, int, int)
{
    showDropHint({});
#if defined(__EMSCRIPTEN__)
    juce::ignoreUnused(files);
#else
    if (const auto song = std::ranges::find_if(files, isSongFile); song != files.end())
        desk.open(juce::File{*song});
    else if (const auto skin = std::ranges::find_if(files, isSkinFile); skin != files.end())
        page->takeSkin(juce::File{*skin});
#endif
}

void PageView::showDropHint(const juce::String& text)
{
    dropHint = text;
    repaint();
}

void PageView::resized()
{
    const juce::RectanglePlacement centred{juce::RectanglePlacement::centred};
    page->setTransform(centred.getTransformToFit(page->getLocalBounds().toFloat(), getLocalBounds().toFloat()));
    refused.setBounds(page->getBoundsInParent()); // Not the margins, where a click still ends typing.
}

} // namespace iconsequence
