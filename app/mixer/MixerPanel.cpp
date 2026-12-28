#include "MixerPanel.h"

namespace iconsequence {

namespace {
// Enough for the eye, and it keeps a computer cool: with 16 loud tracks nearly every picture moves all meters.
constexpr int meterPicturesPerSecond = 20;

ControlName ofTrack(int track, std::string setting)
{
    return {.owner = ControlName::Owner::track, .number = track + 1, .setting = std::move(setting)};
}

ControlName ofEffect(int place, const EffectControl& control)
{
    return {.owner = ControlName::Owner::effect,
            .number = place + 1,
            .setting = std::string{control.setting},
            .kind = std::string{control.kind}};
}

ControlValue switched(bool isOn)
{
    return std::string{isOn ? "on" : "off"};
}

const Effect& effectIn(const Song& song, int place)
{
    return song.effects[static_cast<size_t>(place)];
}

Volume volumeIn(const Song& song, const ControlName& name)
{
    const bool isOfTrack = name.owner == ControlName::Owner::track;
    return isOfTrack ? song.tracks.at(static_cast<size_t>(name.number - 1)).volume : song.masterVolume;
}
} // namespace

MixerPanel::MixerPanel(AppContext& contextToUse, mixer::ShelfPositions& positionsToUse,
                       mixer::EffectShelf::WidthOf widthOf)
    : context(contextToUse),
      positions(positionsToUse),
      shownSong(context.editor.song().identity.value),
      shelf(std::move(widthOf))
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
    showSong();
    meterPace.startTimerHz(meterPicturesPerSecond);
}

MixerPanel::~MixerPanel()
{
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
    strip.onMute = [this, track, settings] { press(ofTrack(track, "mute"), switched(!settings().mute)); };
    strip.onSolo = [this, track, settings] { press(ofTrack(track, "solo"), switched(!settings().solo)); };
    strip.keepMuteStill = [this, track] { return context.workspace.keepStill(ofTrack(track, "mute")); };
    strip.keepSoloStill = [this, track] { return context.workspace.keepStill(ofTrack(track, "solo")); };
    strip.onRightClickMute = [this, track] { return context.workspace.takeOutOfNote(ofTrack(track, "mute")); };
    strip.onRightClickSolo = [this, track] { return context.workspace.takeOutOfNote(ofTrack(track, "solo")); };
    for (int place = 0; place < effectPlaceCount; ++place)
        connectSend(track, place);
}

void MixerPanel::connectSend(int track, int place)
{
    const auto amountIn = [track, place](const Song& song) {
        return song.tracks[static_cast<size_t>(track)].sends[static_cast<size_t>(place)].value();
    };
    const auto stored = [](int amount) { return ControlValue{static_cast<double>(amount)}; };
    connect(*board.strips()[track]->sendBoxes()[place], ofTrack(track, nameOfSend(place)), amountIn, stored);
}

void MixerPanel::connectSetting(int place, const mixer::BoxOfSetting& each)
{
    const auto& control = *mixer::controlOf(each.kind.usual, each.setting.id);
    const auto amountIn = [place, each](const Song& song) {
        const auto& effect = effectIn(song, place);
        return mixer::kindOf(effect) == &each.kind ? each.setting.read(effect) : each.box.amount();
    };
    const auto stored = [each, &control](int amount) {
        Effect effect = each.kind.usual;
        each.setting.write(effect, amount);
        return control.stored(control.valueIn(effect).value());
    };
    connect(each.box, ofEffect(place, control), amountIn, stored);
}

void MixerPanel::connectButton(int place, const mixer::ButtonOfSetting& each)
{
    auto& button = each.button;
    const auto& setting = each.setting;
    button.placeNow = [this, place, &setting]() -> mixer::SwitchPlace {
        const auto* control = controlOf(place, setting);
        if (control == nullptr)
            return {};
        const bool isLit = mixer::isLit(setting, effectIn(context.workspace.songOnControls(), place));
        return placeOf(ofEffect(place, *control), isLit);
    };
    button.keepStill = [this, place, &setting]() -> HeardControls::Token {
        const auto* control = controlOf(place, setting);
        return control != nullptr ? context.workspace.keepStill(ofEffect(place, *control)) : nullptr;
    };
    button.onClick = [this, place, &button, &setting] {
        if (button.isStillMeant())
            press(place, setting);
    };
    button.rightClick.action = [this, place, &setting] {
        const auto* control = controlOf(place, setting);
        return control != nullptr && context.workspace.takeOutOfNote(ofEffect(place, *control));
    };
}

mixer::SwitchPlace MixerPanel::placeOf(const ControlName& name, bool isOn) const
{
    return {context.editor.song().identity.value, name, context.workspace.noteFor(name), isOn};
}

void MixerPanel::addCard(int place)
{
    auto* card = cards.add(new mixer::EffectCard(place + 1));
    for (const auto& box : card->boxes())
        connectSetting(place, box);
    for (const auto& button : card->rackButtons())
        connectButton(place, button);
    card->onReplace = [this, place](const Effect& effect) { putIntoRack(place, effect); };
    card->beforePress = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    shelf.add(*card);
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

void MixerPanel::connect(mixer::SliderBox& box, const ControlName& name, std::function<int(const Song&)> amountIn,
                         std::function<ControlValue(int)> stored)
{
    boxes.emplace_back(&box, name);
    box.onValueChange = [this, &box, name, stored] { move(box, name, stored(box.amount())); };
    box.onStay = [this, &box, name] {
        if (context.workspace.isArmed() && !context.workspace.valueInNote(name))
            box.onValueChange();
    };
    box.onSetAgain = [this, &box, name, stored] {
        context.workspace.moveControl(name, stored(box.amount()));
        showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    };
    box.keepStill = [this, name] { return context.workspace.keepStill(name); };
    box.ownAmount = [this, amountIn] { return amountIn(context.workspace.songWithNote()); };
    box.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    box.rightClick.action = [this, name] { return context.workspace.takeOutOfNote(name); };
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
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
}

/// An automation note cannot hold which effects there are.
void MixerPanel::putIntoRack(int place, const Effect& effect)
{
    // While a finger holds the grid, a second one must not change the song.
    if (!context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed())
        context.workspace.change(setEffect(place, effect));
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong();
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

void MixerPanel::press(const ControlName& name, const ControlValue& value)
{
    if (!context.workspace.isGridHeld()) // While a finger holds the grid, a second one must not change the song.
        context.workspace.moveControl(name, value);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong(); // A screen reader may have switched the button by itself.
}

const EffectControl* MixerPanel::controlOf(int place, const mixer::EffectButton& button) const
{
    return mixer::controlOf(effectIn(context.workspace.songOnControls(), place), button.id);
}

void MixerPanel::press(int place, const mixer::EffectButton& button)
{
    if (const auto* control = controlOf(place, button)) { // Another effect can have come before the panel knows of it.
        const bool wasLit = mixer::isLit(button, effectIn(context.workspace.songOnControls(), place));
        press(ofEffect(place, *control), control->stored(button.choice.value_or(wasLit ? 0 : 1)));
    }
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

void MixerPanel::heardControlsMoved()
{
    const auto& song = context.workspace.songOnControls();
    board.show(song);
    showEffects(song);
}

void MixerPanel::showEffects(const Song& song)
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->show(effectIn(song, place));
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
    }
    board.show(song);
    showEffects(song);
    showOnShelf(heldSliders > 0 ? mixer::EffectShelf::ChangedBy::hand : mixer::EffectShelf::ChangedBy::elsewhere);
    if (isOtherSong)
        shelf.slideTo(position);
    showWhatIsInNote();
}

void MixerPanel::moveMeters()
{
    const auto now = mixer::LevelMeters::Clock::now();
    if (meters.update(context.engine.takeLevels(), now, context.heard.delaySeconds()))
        board.showMeters(meters.places());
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
    }
    show(board.masterStrip(), mixer::masterVolume());
    for (const auto& [box, name] : boxes)
        box->showInNote(isInNote(name), context.workspace.noteFor(name));
    for (int place = 0; place < cards.size(); ++place)
        for (const auto& [button, setting] : cards[place]->rackButtons()) {
            const auto* control = controlOf(place, setting);
            button.showInNote(control != nullptr && isInNote(ofEffect(place, *control)));
        }
}

void MixerPanel::resized()
{
    shelf.setBounds(getLocalBounds());
    board.linkNames(shelf.canSlide());
}

} // namespace iconsequence
