#include "MixerPanel.h"

namespace iconsequence {

namespace {
constexpr double longestWithoutSound = 0.3; // In seconds. Even large blocks come far sooner after each other.

bool isMakingSound(const LiveEngine& engine, LiveEngine::Clock::time_point now)
{
    const auto sound = engine.soundClock();
    return std::chrono::duration<double>(now - sound.began).count() < sound.secondsMade + longestWithoutSound;
}

ControlName ofTrack(int track, std::string setting)
{
    return {.owner = ControlName::Owner::track, .number = track + 1, .setting = std::move(setting)};
}

Volume volumeIn(const Song& song, const ControlName& name)
{
    const bool isOfTrack = name.owner == ControlName::Owner::track;
    return isOfTrack ? song.tracks.at(static_cast<size_t>(name.number - 1)).volume : song.masterVolume;
}
} // namespace

MixerPanel::MixerPanel(AppContext& contextToUse, mixer::ShelfPositions& positionsToUse)
    : context(contextToUse),
      positions(positionsToUse),
      shownSong(context.editor.song().identity.value)
{
    setTitle("Effects");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (int track = 0; track < trackCount; ++track)
        connectTrack(track);
    connect(board.masterStrip(), mixer::masterVolume());
    for (int place = 0; place < effectPlaceCount; ++place)
        addCard(place);
    addAndMakeVisible(shelf);
    shelf.slideTo(positions[shownSong]);
    shelf.onSlide = [this] { positions[shownSong] = shelf.position(); };
    board.onShowEffect = [this](int place) { shelf.glideTo(static_cast<size_t>(place)); };

    context.songChanges.addChangeListener(this);
    context.workspace.addListener(this);
    context.sound.addChangeListener(this);
    useSampleRate();
    showSong();
    meterPace.startTimerHz(mixer::meterPicturesPerSecond);
}

MixerPanel::~MixerPanel()
{
    context.engine.watchCompressors(false);
    context.engine.watchReverbs(false);
    context.sound.removeChangeListener(this);
    context.workspace.removeListener(this);
    context.songChanges.removeChangeListener(this);
    endUndoStep(); // The panel can close while a slider is held.
}

void MixerPanel::connectTrack(int track)
{
    const auto settings = [this, track]() -> const TrackSettings& {
        return context.workspace.songOnControls().tracks[static_cast<size_t>(track)];
    };
    auto& strip = *board.strips()[track];
    connect(strip, ofTrack(track, "volume"));
    strip.placeOfMute = [this, track, settings] { return placeOf(ofTrack(track, "mute"), settings().mute); };
    strip.placeOfSolo = [this, track, settings] { return placeOf(ofTrack(track, "solo"), settings().solo); };
    strip.onMute = [this, track, settings] { press(ofTrack(track, "mute"), !settings().mute); };
    strip.onSolo = [this, track, settings] { press(ofTrack(track, "solo"), !settings().solo); };
    strip.keepMuteStill = [this, track] { return context.workspace.keepStill(ofTrack(track, "mute")); };
    strip.keepSoloStill = [this, track] { return context.workspace.keepStill(ofTrack(track, "solo")); };
    strip.onRightClickMute = [this, track] { return context.workspace.takeOutOfNote(ofTrack(track, "mute")); };
    strip.onRightClickSolo = [this, track] { return context.workspace.takeOutOfNote(ofTrack(track, "solo")); };
    for (int place = 0; place < effectPlaceCount; ++place)
        connectSend(track, place);
}

void MixerPanel::connectSend(int track, int place)
{
    auto& box = *board.strips()[track]->sendBoxes()[place];
    const auto name = ofTrack(track, nameOfSend(place));
    const auto stored = [&box] { return ControlValue{static_cast<double>(box.amount())}; };
    connect(box);
    box.onValueChange = [this, &box, name, stored] { move(box, name, stored()); };
    box.onStay = [this, &box, name, stored] {
        if (context.workspace.isArmed() && !context.workspace.valueInNote(name))
            move(box, name, stored());
    };
    box.onSetAgain = [this, name, stored] { context.workspace.moveControl(name, stored()); };
    box.keepStill = [this, name] { return context.workspace.keepStill(name); };
    box.ownAmount = [this, track, place] {
        const auto& settings = context.workspace.songWithNote().tracks[static_cast<size_t>(track)];
        return settings.sends[static_cast<size_t>(place)].value();
    };
    box.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    box.rightClick.action = [this, name] { return context.workspace.takeOutOfNote(name); };
}

mixer::SwitchPlace MixerPanel::placeOf(const ControlName& name, bool isOn) const
{
    return {context.editor.song().identity.value, context.workspace.noteFor(name), isOn};
}

void MixerPanel::addCard(int place)
{
    auto* card = cards.add(new mixer::EffectCard(place + 1));
    for (auto* box : card->boxes())
        connect(*box);
    card->onChange = [this, place](mixer::SliderBox& box, const Effect& effect) {
        change(box, setEffect(place, effect));
    };
    card->onReplace = [this, place](const Effect& effect) { press(setEffect(place, effect)); };
    card->beforePress = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    card->onSwitch = [this, place] {
        press(switchEffect(place, !isSwitchedOn(context.editor.song().effects[static_cast<size_t>(place)])));
    };
    card->onEdit = [this, place] {
        if (!goBack())
            openLargeView(place);
    };
    shelf.add(*card);
}

void MixerPanel::openLargeView(int place)
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    const auto* kind = mixer::kindOf(context.workspace.songOnControls().effects[static_cast<size_t>(place)]);
    if (kind == nullptr || kind->makeLargeView == nullptr)
        return;
    auto& view = largeViews[kind];
    if (view == nullptr) {
        view = kind->makeLargeView(context);
        connect(*view);
    }
    open.emplace(OpenView{*view, *kind, place});
    view->open(place);
    shelf.showOnly(static_cast<size_t>(place));
    cards[place]->showLargeViewOpen(true, view->hint());
    addAndMakeVisible(view->settings());
    board.showPicture(view->picture(), place);
    showSong();
    resized();
}

bool MixerPanel::goBack()
{
    if (!open)
        return false;
    const auto closing = *open;
    open.reset();
    closing.view.close();
    cards[closing.place]->showLargeViewOpen(false);
    if (closing.view.settings().hasKeyboardFocus(true))
        cards[closing.place]->focusEdit(); // JUCE would give it to On, where Return switches the effect off.
    removeChildComponent(&closing.view.settings());
    board.showAllSends();
    shelf.showAll();
    resized();
    return true;
}

void MixerPanel::connect(mixer::LargeView& view)
{
    for (auto* box : view.boxes())
        connect(*box);
    view.onChange = [this](juce::Component& part, const Effect& effect) {
        if (open)
            change(part, setEffect(open->place, effect));
    };
    view.onPress = [this](const Effect& effect) {
        if (open)
            press(setEffect(open->place, effect));
    };
    view.onGrab = [this] { grab(); };
    view.onLetGo = [this] { letGo(); };
    view.beforePress = [this] { showSong(); };
}

/// Undo can put another effect there, or none.
void MixerPanel::closeLargeViewUnlessItFits(const Song& song)
{
    if (open && mixer::kindOf(song.effects[static_cast<size_t>(open->place)]) != &open->kind)
        goBack();
}

void MixerPanel::connect(mixer::VolumeControl& control, const ControlName& name)
{
    control.onChange = [this, &control, name](Volume volume) { move(control, name, mixer::toStore(volume)); };
    control.onStay = [this, &control, name](Volume volume) {
        if (context.workspace.isArmed() && !context.workspace.valueInNote(name))
            control.onChange(volume);
    };
    control.keepStill = [this, name] { return context.workspace.keepStill(name); };
    control.ownVolume = [this, name] { return volumeIn(context.workspace.songWithNote(), name); };
    // A step to undo of its own, also right after the wheel or while another slider is held.
    control.onType = [this, name](Volume volume) { context.workspace.moveControl(name, mixer::toStore(volume)); };
    control.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    control.onRightClick = [this, name] { return context.workspace.takeOutOfNote(name); };
    control.onGrab = [this] { grab(); };
    control.beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    control.onLetGo = [this] { letGo(); };
}

void MixerPanel::connect(mixer::SliderBox& box)
{
    box.onDragStart = [this] { grab(); };
    box.beforeMove = [this] { showSong(); };
    box.onDragEnd = [this] { letGo(); };
}

void MixerPanel::move(const juce::Component& slider, const ControlName& name, const ControlValue& value)
{
    beginOrGoOn(slider);
    if (turned == &slider) // Until the wheel or the keys have rested. A drag holds it by itself.
        handOnTurned = context.workspace.keepStill(name);
    context.workspace.moveControl(name, value, this);
}

/// For what belongs to the effects. An automation note cannot hold it.
void MixerPanel::change(const juce::Component& slider, const Command& command)
{
    if (context.workspace.refusesWhileArmed()) {
        showSong(); // Also ends the drag, so the message comes once.
        return;
    }
    beginOrGoOn(slider);
    context.workspace.change(command, this);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
}

void MixerPanel::press(const Command& command)
{
    // While a finger holds the grid, a second one must not change the song.
    if (!context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed())
        context.workspace.change(command);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong(); // A screen reader may have switched the button by itself.
}

/// Moves that follow each other quickly are one step to undo, as long as they are of the same slider.
void MixerPanel::beginOrGoOn(const juce::Component& slider)
{
    if (heldSliders > 0)
        return;
    if (turned != &slider)
        endUndoStep();
    turned = &slider;
    startTimer(mixer::VolumeControl::pauseMilliseconds);
}

void MixerPanel::press(const ControlName& name, bool isOn)
{
    if (!context.workspace.isGridHeld()) // While a finger holds the grid, a second one must not change the song.
        context.workspace.moveControl(name, std::string{isOn ? "on" : "off"});
    showSong(); // A screen reader may have switched the button by itself.
}

void MixerPanel::grab()
{
    if (heldSliders++ == 0)
        endUndoStep();
}

void MixerPanel::letGo()
{
    if (--heldSliders == 0)
        endUndoStep();
}

void MixerPanel::endUndoStep()
{
    stopTimer();
    turned = nullptr;
    handOnTurned.reset();
    context.workspace.letGoOfSlider(this);
}

void MixerPanel::changeListenerCallback(juce::ChangeBroadcaster* changed)
{
    if (changed == &context.sound)
        useSampleRate(); // The sound device has begun anew.
    else
        showSong();
}

void MixerPanel::useSampleRate()
{
    if (const auto rate = context.sound.status().sampleRate; rate > 0)
        for (auto* card : cards)
            card->setSampleRate(rate);
}

void MixerPanel::showSong()
{
    const auto& song = context.workspace.songOnControls();
    const int armings = context.workspace.armings();
    const bool isOtherSong = std::exchange(shownSong, song.identity.value) != song.identity.value;
    const int position = positions[shownSong];
    if (std::exchange(shownArmings, armings) != armings || isOtherSong) {
        board.forgetInput();
        for (auto* card : cards)
            card->forgetInput();
        if (open)
            open->view.forgetInput();
    }
    if (isOtherSong) {
        goBack();
        squash.clear();
        showSquash();
        needles.clear();
        showNeedles();
    }
    closeLargeViewUnlessItFits(song);
    board.show(song);
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->show(song.effects[static_cast<size_t>(place)]);
    if (open)
        open->view.show(song.effects[static_cast<size_t>(open->place)]);
    showOnShelf(heldSliders > 0 ? mixer::EffectShelf::ChangedBy::hand : mixer::EffectShelf::ChangedBy::elsewhere);
    if (isOtherSong)
        shelf.slideTo(position);
    showWhatIsInNote();
}

/// All in one go, because each picture of the window costs time, however little of it is new.
void MixerPanel::moveWithSound()
{
    const auto now = mixer::LevelMeters::Clock::now();
    if (meters.update(context.engine.takeLevels(), now, context.heard.delaySeconds()))
        board.showMeters(meters.places());
    followSquash(now);
    followReverbs(now);
    if (open)
        open->view.moveWithSound();
}

void MixerPanel::followSquash(LiveEngine::Clock::time_point now)
{
    const auto isRadarInView = [this](const auto* card) { return card->hasRadar() && shelf.isInView(*card); };
    context.engine.watchCompressors(std::any_of(cards.begin(), cards.end(), isRadarInView));
    // Without a sound device, the engine would give the last number for ever.
    const auto workedOut = isMakingSound(context.engine, now) ? context.engine.takeSquash() : SquashOfPlaces{};
    if (squash.update(workedOut, now, context.heard.delaySeconds()))
        showSquash();
}

void MixerPanel::showSquash()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showSquashed(squash.decibels()[static_cast<size_t>(place)]);
}

void MixerPanel::followReverbs(LiveEngine::Clock::time_point now)
{
    const auto isOceanInView = [this](const auto* card) { return card->hasOcean() && shelf.isInView(*card); };
    const bool isOneInView = std::any_of(cards.begin(), cards.end(), isOceanInView);
    context.engine.watchReverbs(isOneInView);
    const auto workedOut =
        isMakingSound(context.engine, now) ? context.engine.takeReverbLoudness() : LoudnessOfPlaces{};
    if (needles.update(workedOut, now, context.heard.delaySeconds()))
        showNeedles();

    // After a while without pictures, the fish go on from where they were.
    const auto seconds = std::min(0.1, std::chrono::duration<double>(now - std::exchange(lastPicture, now)).count());
    if (!isOneInView || !context.workspace.isPlaying() || showsLessMovement())
        return;
    for (auto* card : cards)
        if (isOceanInView(card))
            card->swimOn(seconds);
}

void MixerPanel::showNeedles()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showNeedle(needles.decibels()[static_cast<size_t>(place)]);
}

void MixerPanel::showOnShelf(mixer::EffectShelf::ChangedBy by)
{
    shelf.show(context.editor.song().effects, by);
    board.linkNames(shelf.canSlide());
}

void MixerPanel::showWhatIsInNote()
{
    const auto isInNote = [this](const ControlName& name) { return context.workspace.valueInNote(name).has_value(); };
    const auto show = [&](mixer::VolumeControl& control, const ControlName& name) {
        control.showInNote(isInNote(name), context.workspace.noteFor(name));
    };
    for (int track = 0; track < trackCount; ++track) {
        auto& strip = *board.strips()[track];
        show(strip, ofTrack(track, "volume"));
        strip.showSwitchesInNote(isInNote(ofTrack(track, "mute")), isInNote(ofTrack(track, "solo")));
        for (int place = 0; place < effectPlaceCount; ++place) {
            const auto name = ofTrack(track, nameOfSend(place));
            strip.sendBoxes()[place]->showInNote(isInNote(name), context.workspace.noteFor(name));
        }
    }
    show(board.masterStrip(), mixer::masterVolume());
}

void MixerPanel::resized()
{
    shelf.setBounds(getLocalBounds());
    board.linkNames(shelf.canSlide());
    if (open) {
        constexpr int spaceBetween = 7;
        const int besideCard = cards[open->place]->getWidth() + spaceBetween;
        open->view.settings().setBounds(getLocalBounds().withTrimmedLeft(besideCard));
    }
}

} // namespace iconsequence
