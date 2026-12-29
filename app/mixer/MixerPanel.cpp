#include "MixerPanel.h"
#include "../synth/ToText.h"

namespace iconsequence {

using mixer::effectIn;

namespace {
constexpr double longestWithoutSound = 0.3; // In seconds. Even large blocks come far sooner after each other.

bool isMakingSound(const LiveEngine& engine, LiveEngine::Clock::time_point now)
{
    const auto sound = engine.soundClock();
    return std::chrono::duration<double>(now - sound.began).count() < sound.secondsMade + longestWithoutSound;
}

/// The number counts from 1, as on screen.
ControlName ofStrip(ControlName::Owner owner, int number, std::string setting)
{
    return {.owner = owner, .number = number, .setting = std::move(setting)};
}

ControlName ofTrack(int track, std::string setting)
{
    return ofStrip(ControlName::Owner::track, track + 1, std::move(setting));
}

ControlName ofEffect(int place, const EffectControl& control)
{
    return ControlName::ofEffect(place, control.kind, control.setting);
}

ControlValue switched(bool isOn)
{
    return std::string{isOn ? "on" : "off"};
}

std::optional<ControlValue> storedIn(const Effect& effect, const EffectControl& control)
{
    const auto value = control.valueIn(effect);
    return value ? std::optional<ControlValue>{control.stored(*value)} : std::nullopt;
}

std::vector<ControlName> behindEdit(int place, const Effect& effect)
{
    std::vector<ControlName> names;
    for (const auto* control : mixer::controlsBehindEdit(effect))
        names.push_back(ofEffect(place, *control));
    return names;
}

/// Empty when the keyboard is somewhere else.
std::string_view settingWithKeyboard(const std::vector<mixer::BoxOfSetting>& boxes)
{
    const auto found = std::ranges::find_if(boxes, [](const auto& each) { return each.box.hasKeyboardFocus(true); });
    return found != boxes.end() ? std::string_view{found->setting.id} : std::string_view{};
}

Volume volumeIn(const Song& song, const ControlName& name)
{
    const auto index = static_cast<size_t>(name.number - 1);
    if (name.owner == ControlName::Owner::track)
        return song.tracks.at(index).volume;
    return name.owner == ControlName::Owner::trackGroup ? song.trackGroups.at(index).volume : song.masterVolume;
}

/// MUTE or SOLO of a track, or of four tracks together.
bool isSwitchOn(const Song& song, const ControlName& name)
{
    const auto index = static_cast<size_t>(name.number - 1);
    const auto isOn = [&name](const auto& settings) { return name.setting == "mute" ? settings.mute : settings.solo; };
    return name.owner == ControlName::Owner::track ? isOn(song.tracks.at(index)) : isOn(song.trackGroups.at(index));
}
} // namespace

MixerPanel::MixerPanel(AppContext& contextToUse, mixer::ShelfPositions& positionsToUse)
    : context(contextToUse),
      positions(positionsToUse),
      shownSong(context.editor.song().identity.value),
      effectBar(contextToUse.panels, openEffect)
{
    setTitle("Effects");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (int track = 0; track < trackCount; ++track)
        connectTrack(track);
    for (int row = 0; row < rowCount; ++row)
        connectStrip(*board.groupStrips()[row], ControlName::Owner::trackGroup, row + 1);
    connect(board.masterStrip(), mixer::masterVolume());
    for (int place = 0; place < allEffectPlaceCount; ++place)
        addCard(place);
    addAndMakeVisible(racks);
    addAndMakeVisible(shelf);
    showRack(Rack::tracks);
    shelf.onSlide = [this] { onShelf(shelf.rack()).position = shelf.position(); };
    shelf.onTouch = [this](size_t place) { touch(static_cast<int>(place)); };
    racks.onChoose = [this](Rack rack) {
        showPresets(false);
        showRack(rack);
    };
    board.onShowEffect = [this](int place) {
        showPresets(false);
        showEffect(place);
    };
    board.onWayBack = [this] { closeLargeView(); };
    for (const auto rack : allRacks)
        if (auto* places = board.placesOf(rack)) {
            places->beforePutIn = [this] { showSong(); }; // The news of a change may still be on its way.
            places->onPutIn = [this](int place, const Effect& effect) { putIntoStrip(place, effect); };
        }
    effectBar.onGoTo = [this](int place) {
        if (place == openEffect.place()) // With the arrows, the list goes along.
            showPresets(false);
        showEffect(place);
    };
    effectBar.onPreset = [this] { showPresets(!presets.isVisible()); };
    effectBar.onStepPreset = [this](int direction) { stepPreset(direction); };
    addChildComponent(presets);
    presets.onChange = [this] { presetHasChanged(); };
    presets.onDone = [this] { showPresets(false); };
    presets.onRename = [this] { startRenaming(); };
    presets.onNewFolder = [this] { startNewFolder(); };
    presets.onRenameFolder = [this](const std::string& folder) { startRenamingFolder(folder); };
    presets.onSaveInto = [this](const SoundFolder& folder) {
        effectBar.namingLine().saveInto(folder, openEffect.suggestName(folder));
        showPreset();
    };
    effectBar.onSave = [this] { savePreset(); };
    effectBar.onSaveAs = [this] {
        showSong(); // The news of a change from elsewhere may still be on its way.
        if (openEffect.isThere())
            startSavingAs(folderForSaving(), openEffect.suggestName(folderForSaving()));
    };
    effectBar.onNamingEnd = [this] { showPreset(); };
    for (const auto& list : context.ownEffects.all())
        list->changes.addChangeListener(this);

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
    context.engine.watchGates(false);
    context.sound.removeChangeListener(this);
    context.workspace.removeListener(this);
    context.songChanges.removeChangeListener(this);
    for (const auto& list : context.ownEffects.all())
        list->changes.removeChangeListener(this);
    endUndoStep(); // The panel can close while a slider is held.
}

void MixerPanel::connectTrack(int track)
{
    connectStrip(*board.strips()[track], ControlName::Owner::track, track + 1);
    for (int place = 0; place < effectPlaceCount; ++place)
        connectSend(track, place);
}

void MixerPanel::connectStrip(mixer::SwitchedStrip& strip, ControlName::Owner owner, int number)
{
    connect(strip, ofStrip(owner, number, "volume"));
    const auto mute = ofStrip(owner, number, "mute"), solo = ofStrip(owner, number, "solo");
    const auto isOn = [this](const auto& name) { return isSwitchOn(context.workspace.songOnControls(), name); };
    strip.placeOfMute = [this, mute, isOn] { return placeOf(mute, isOn(mute)); };
    strip.placeOfSolo = [this, solo, isOn] { return placeOf(solo, isOn(solo)); };
    strip.onMute = [this, mute, isOn] { press(mute, switched(!isOn(mute))); };
    strip.onSolo = [this, solo, isOn] { press(solo, switched(!isOn(solo))); };
    strip.keepMuteStill = [this, mute] { return context.workspace.keepStill(mute); };
    strip.keepSoloStill = [this, solo] { return context.workspace.keepStill(solo); };
    strip.onRightClickMute = [this, mute] { return context.workspace.takeOutOfNote(mute); };
    strip.onRightClickSolo = [this, solo] { return context.workspace.takeOutOfNote(solo); };
}

void MixerPanel::connectSend(int track, int place)
{
    const auto stored = [](int amount) { return ControlValue{static_cast<double>(amount)}; };
    const auto valueIn = [track, place, stored](const Song& song) {
        return stored(song.tracks[static_cast<size_t>(track)].sends[static_cast<size_t>(place)].value());
    };
    connect(*board.strips()[track]->sendBoxes()[place], ofTrack(track, nameOfSend(place)), valueIn, stored);
}

void MixerPanel::connectSetting(int place, const mixer::BoxOfSetting& each)
{
    const auto& control = *mixer::controlOf(each.kind.usual, each.setting.id);
    const auto valueIn = [place, &control](const Song& song) { return storedIn(effectIn(song, place), control); };
    const auto stored = [each, &control](int amount) {
        Effect effect = each.kind.usual;
        each.setting.write(effect, amount);
        return storedIn(effect, control).value();
    };
    connect(each.box, ofEffect(place, control), valueIn, stored);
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
    auto* card = cards.add(new mixer::EffectCard(place));
    for (const auto& box : card->boxes())
        connectSetting(place, box);
    for (const auto& button : card->rackButtons())
        connectButton(place, button);
    card->onReplace = [this, place](const Effect& effect) { putInto(place, effect); };
    card->beforePress = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    card->onEdit = [this, place] { openOrClose(place); };
    card->onRightClickEdit = [this, place] {
        return context.workspace.takeOutOfNote(behindEdit(place, effectIn(context.editor.song(), place)));
    };
    shelf.add(*card);
}

/// Beside a large view with settings of its own, there is no other effect to touch.
void MixerPanel::touch(int place)
{
    const int touched = hidesShelf() ? open->place : place;
    onShelf(rackOf(touched)).lastTouched = touched - firstPlaceOf(rackOf(touched));
    showPreset();
}

mixer::RackOnShelf& MixerPanel::onShelf(Rack rack) const
{
    return positions[shownSong].racks[rack];
}

void MixerPanel::showPresets(bool areWanted)
{
    wantsPresets = areWanted;
    if (!areWanted)
        effectBar.closeLines();
    showPreset();
}

/// In the place of the settings, also of those that a large view has.
void MixerPanel::showList(bool isShown)
{
    if (isShown == presets.isVisible())
        return;
    auto* settings = open ? open->view.settings() : nullptr;
    const auto hasFocus = [](const juce::Component* part) { return part != nullptr && part->hasKeyboardFocus(true); };
    if (hasFocus(&presets) || hasFocus(&shelf) || hasFocus(settings))
        effectBar.focusPreset(); // What is hidden cannot keep it.
    presets.setVisible(isShown);
    shelf.setVisible(!isShown);
    if (settings != nullptr)
        settings->setVisible(!isShown);
}

void MixerPanel::showPreset()
{
    if (!openEffect.isThere())
        wantsPresets = false; // There is nothing to choose for an empty place.
    endNamingOfOther();
    if (const auto folder = effectBar.folderToSaveIn(); folder && !openEffect.hasOwnFolder(folder->name)) {
        const SoundFolder usual{SoundFolder::Kind::own}; // That one could not be made on the disk.
        effectBar.namingLine().saveInto(usual, openEffect.suggestName(usual));
    }
    openEffect.rememberInUse();
    const auto folderToSaveIn = effectBar.folderToSaveIn();
    showList(wantsPresets || folderToSaveIn);
    if (presets.isVisible())
        presets.refresh(folderToSaveIn);
    effectBar.show(context.editor.song(), {.place = openEffect.place(),
                                           .preset = openEffect.inUse().shownName(),
                                           .canStep = !openEffect.presets().in(folderForArrows()).empty(),
                                           .canSave = openEffect.canSave(),
                                           .isListOpen = presets.isVisible()});
}

/// The name that somebody is typing was not meant for another effect or preset.
void MixerPanel::endNamingOfOther()
{
    const auto now = openEffect.inUse();
    const auto isStillThere = [&] {
        return naming->at == openEffect.here() &&
               (!naming->renamed || (now.preset && now.preset->id == *naming->renamed));
    };
    if (effectBar.isNaming() && !isStillThere())
        effectBar.closeLines();
}

void MixerPanel::presetHasChanged()
{
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong();
}

/// They step through the open folder. While the list is closed, that is the one of the preset in use.
SoundFolder MixerPanel::folderForArrows() const
{
    const auto now = openEffect.inUse();
    return presets.isVisible() ? presets.openFolder() : now.preset ? now.preset->folder : SoundFolder{};
}

SoundFolder MixerPanel::folderForSaving() const
{
    const auto now = folderForArrows();
    return now.kind == SoundFolder::Kind::own ? now : SoundFolder{SoundFolder::Kind::own};
}

void MixerPanel::stepPreset(int direction)
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    openEffect.chooseNext(folderForArrows(), direction);
    presetHasChanged();
}

namespace {
void saySaved(Workspace& workspace, const juce::String& whereItIs)
{
    workspace.say("Saved " + whereItIs + ".");
}
} // namespace

void MixerPanel::savePreset()
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    openEffect.save([panel = SafePointer<MixerPanel>{this}, &space = context.workspace,
                     pressedFor = openEffect.here()](const mixer::OpenEffect::SaveAnswer& answer) {
        if (answer.whereItIs.isNotEmpty())
            saySaved(space, answer.whereItIs);
        else if (answer.whyNot.isNotEmpty())
            space.say(answer.whyNot); // Also when somebody has closed the mixer meanwhile.
        if (panel != nullptr)
            panel->showSaved(answer, pressedFor);
    });
    showSong();
}

void MixerPanel::showSaved(const mixer::OpenEffect::SaveAnswer& answer, const mixer::OpenEffect::At& pressedFor)
{
    showSong();
    if (answer.onlyWhenAsked && pressedFor == openEffect.here() && !effectBar.isNaming())
        startSavingAs(answer.onlyWhenAsked->folder, toText(answer.onlyWhenAsked->name), answer);
}

void MixerPanel::startSavingAs(const SoundFolder& folder, const juce::String& suggestion,
                               const mixer::OpenEffect::SaveAnswer& asked)
{
    const bool isFileGone = asked.onlyWhenAsked && asked.onlyWhenAsked->isFileGone;
    naming = Naming{openEffect.here(), {}};
    effectBar.openLineForPreset().openForSaving(
        folder, suggestion,
        [this, whyAsked = asked.whyNot](const juce::String& chosen, const auto& toReplace) -> Status {
            endNamingOfOther(); // The news of a change may still be on its way.
            const auto wanted = effectBar.folderToSaveIn();
            if (!wanted)
                return Done{};
            const auto saved = openEffect.saveAs(chosen, *wanted, toReplace);
            if (saved && whyAsked.isNotEmpty()) {
                context.workspace.takeBack(whyAsked); // It has its name now.
                openEffect.whenSaved(
                    [&space = context.workspace](const juce::String& whereItIs) { saySaved(space, whereItIs); });
            }
            return saved;
        },
        isFileGone);
    showPreset();
}

void MixerPanel::startRenaming()
{
    showSong();
    const auto now = openEffect.inUse();
    if (!now.preset || !now.preset->isOwn())
        return;
    naming = Naming{openEffect.here(), now.preset->id};
    effectBar.openLineForPreset().openForRenaming(
        toText(now.preset->name), now.preset->folder, [this](const juce::String& chosen, const auto&) -> Status {
            endNamingOfOther();
            return effectBar.isNaming() ? openEffect.renamePreset(chosen) : Status{Done{}};
        });
    showPreset();
}

void MixerPanel::startNewFolder()
{
    if (effectBar.isNamingNewFolder())
        return effectBar.goOnNamingFolder(); // With what somebody has typed so far.
    if (!effectBar.isNamingPreset())
        naming = Naming{openEffect.here(), {}};
    effectBar.openLineForFolder().openForFolder(
        openEffect.suggestFolderName(), [this](const juce::String& chosen, const auto&) -> Status {
            if (const auto made = openEffect.makeFolder(chosen); !made)
                return made;
            presets.choose({SoundFolder::Kind::own, folderNamed(chosen.toStdString(), wordsForPresets)});
            return Done{};
        });
}

void MixerPanel::startRenamingFolder(const std::string& folder)
{
    naming = Naming{openEffect.here(), {}};
    effectBar.openLineForFolder().openForRenamingFolder(
        folder, [this, folder](const juce::String& chosen, const auto&) -> Status {
            if (const auto renamed = openEffect.renameFolder(folder, chosen); !renamed)
                return renamed;
            presets.choose({SoundFolder::Kind::own, folderNamed(chosen.toStdString(), wordsForPresets)});
            return Done{};
        });
}

/// From the view of another effect, this goes straight there.
void MixerPanel::openOrClose(int place)
{
    const bool wasOpen = open && open->place == place;
    closeLargeView();
    if (!wasOpen)
        openLargeView(place);
}

void MixerPanel::openLargeView(int place)
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    const auto* kind = mixer::kindOf(effectIn(context.workspace.songOnControls(), place));
    if (kind == nullptr || kind->makeLargeView == nullptr)
        return;
    auto& view = largeViews[{kind, place}];
    if (view == nullptr) {
        view = kind->makeLargeView(context);
        connect(*view, place);
    }
    if (board.nameWithFocus())
        cards[place]->focusEdit(); // The names of all other effects make room for the picture.
    open.emplace(OpenView{*view, *kind, place});
    touch(place);
    view->open(place);
    cards[place]->showLargeViewOpen(true, view->hint());
    std::string_view withKeyboard;
    if (auto* settings = view->settings()) {
        withKeyboard = settingWithKeyboard(cards[place]->boxes());
        cards[place]->standAsBox(true);
        shelf.showOnly(static_cast<size_t>(place), mixer::boxWidth);
        addAndMakeVisible(settings);
        if (racks.hasKeyboardFocus(true))
            cards[place]->focusEdit(); // The buttons for the racks make room as well.
    }
    const bool hasWayBack = view->settings() == nullptr; // Or the button beside the settings leads back.
    board.showPicture(view->picture(), place, hasWayBack);
    showSong();
    resized();
    for (const auto& each : view->boxes())
        if (each.setting.id == withKeyboard)
            each.box.grabKeyboardFocus(); // Its slider on the pedal has gone.
}

bool MixerPanel::goBack()
{
    if (effectBar.isNaming()) {
        effectBar.closeLines();
        showPreset();
        return true;
    }
    if (!presets.isVisible())
        return closeLargeView();
    showPresets(false);
    return true;
}

bool MixerPanel::closeLargeView()
{
    if (!open)
        return false;
    const auto closing = *open;
    open.reset();
    closing.view.close();
    cards[closing.place]->showLargeViewOpen(false);
    auto* settings = closing.view.settings();
    if (board.hasFocusAtPicture() || (settings != nullptr && settings->hasKeyboardFocus(true))) {
        if (presets.isVisible())
            effectBar.focusPreset();
        else if (rackOf(closing.place) == shelf.rack())
            cards[closing.place]->focusEdit(); // JUCE would give it to On, where Return switches the effect off.
        else
            racks.focusChosen();
    }
    board.showAllSends();
    resized(); // The shelf has to be as wide as before, to slide back to where it was.
    if (settings != nullptr) {
        removeChildComponent(settings);
        cards[closing.place]->standAsBox(false);
        shelf.showAll();
        linkNames();
    }
    return true;
}

void MixerPanel::connect(mixer::LargeView& view, int place)
{
    using Settings = mixer::LargeView::Settings;
    for (const auto& each : view.boxes())
        connectSetting(place, each);
    for (const auto& each : view.buttons())
        connectButton(place, each);
    view.beforePress = [this] { showSong(); };
    view.isInNote = [this, place](std::string_view id) {
        const auto* control = mixer::controlOf(effectIn(context.editor.song(), place), id);
        return control != nullptr && context.workspace.valueInNote(ofEffect(place, *control)).has_value();
    };
    view.onGrab = [this, place](const Settings& ofPoint) { grabPoint(place, ofPoint); };
    view.onMove = [this, &view, place](const Settings& ofPoint, const Effect& effect) {
        movePoint(view, place, ofPoint, effect);
    };
    view.onTakeBack = [this] { takePointBack(); };
    view.onLetGo = [this] {
        const bool hidesTheSong = std::ranges::any_of(heldAtPoint, &Held::isBack);
        heldAtPoint.clear();
        letGo();
        if (hidesTheSong)
            showEffects(context.workspace.songOnControls());
    };
    view.onTakeOutOfNote = [this, place](const Settings& ofPoint) {
        std::vector<ControlName> names;
        for (const auto& id : ofPoint)
            names.push_back(ofEffect(place, *mixer::controlOf(effectIn(context.editor.song(), place), id)));
        context.workspace.takeOutOfNote(names);
    };
}

void MixerPanel::grabPoint(int place, const mixer::LargeView::Settings& ofPoint)
{
    grab();
    heldAtPoint.clear();
    if (!open)
        return;
    touch(place);
    auto& workspace = context.workspace;
    const auto& effect = effectIn(workspace.songWithNote(), place);
    const Effect shown = effectIn(workspace.songOnControls(), place);
    for (const auto& id : ofPoint) {
        const auto& control = *mixer::controlOf(effect, id);
        const auto name = ofEffect(place, control);
        heldAtPoint.push_back({.name = name,
                               .control = control,
                               .still = workspace.keepStill(name),
                               .goesInto = workspace.noteFor(name),
                               .before = storedIn(effect, control),
                               .atStart = storedIn(shown, control),
                               .wasInNote = workspace.valueInNote(name).has_value()});
    }
}

/// What the hand has left alone goes nowhere, nor what it has brought back to where the drag began. The point can show
/// what automation has made of it.
void MixerPanel::movePoint(mixer::LargeView& view, int place, const mixer::LargeView::Settings& ofPoint,
                           const Effect& moved)
{
    if (!open)
        return;
    touch(place); // The wheel has not grabbed it.
    beginOrGoOn(view.picture());
    const Effect shown = effectIn(context.workspace.songOnControls(), place);
    std::vector<HeardControls::Token> still;
    for (const auto& id : ofPoint) {
        const auto& control = *mixer::controlOf(moved, id);
        const auto name = ofEffect(place, control);
        still.push_back(context.workspace.keepStill(name));
        const auto value = storedIn(moved, control);
        const auto held = std::ranges::find(heldAtPoint, name, &Held::name);
        const bool isHeld = held != heldAtPoint.end(); // Not by the wheel.
        if (isHeld && value == held->atStart) {
            if (held->hasMoved)
                putBack(*held);
            continue;
        }
        if (!value || ((!isHeld || held->hasMoved) && value == storedIn(shown, control)))
            continue;
        if (isHeld) {
            held->hasMoved = true;
            held->isBack = false;
        }
        context.workspace.moveControl(name, *value, this);
    }
    if (turned == &view.picture()) // Until the wheel has rested, as in move().
        handOnTurned = std::move(still);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showEffects(context.workspace.songOnControls()); // Also ends the drag when the note has no room for it.
}

void MixerPanel::putBack(Held& held)
{
    held.hasMoved = false;
    held.isBack = true;
    if (held.goesInto && !held.wasInNote)
        context.workspace.takeOutOfNote(held.name, this);
    else if (held.before)
        context.workspace.moveControl(held.name, *held.before, this);
}

void MixerPanel::takePointBack()
{
    for (auto& held : heldAtPoint)
        if (held.hasMoved)
            putBack(held);
    heldAtPoint.clear(); // So that the point shows what the song has.
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showEffects(context.workspace.songOnControls());
}

/// Undo can put another effect there, or none.
void MixerPanel::closeLargeViewUnlessItFits(const Song& song)
{
    if (open && mixer::kindOf(effectIn(song, open->place)) != &open->kind)
        closeLargeView();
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
    control.onType = [this, name](Volume volume) {
        if (!context.workspace.moveControl(name, mixer::toStore(volume)))
            showSong();
    };
    control.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    control.onRightClick = [this, name] { return context.workspace.takeOutOfNote(name); };
    control.onGrab = [this] { grab(); };
    control.beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    control.onLetGo = [this] { letGo(); };
}

void MixerPanel::connect(mixer::SliderBox& box, const ControlName& name,
                         std::function<std::optional<ControlValue>(const Song&)> valueIn,
                         std::function<ControlValue(int)> stored)
{
    boxes.emplace_back(&box, name);
    box.onDragStart = [this] { grab(); };
    box.beforeMove = [this] { showSong(); };
    box.onDragEnd = [this] { letGo(); };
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
    box.ownValue = [this, valueIn] { return valueIn(context.workspace.songWithNote()); };
    box.onBringBack = [this, &box, name](const ControlValue& own) {
        move(box, name, own);
        showSong();
    };
    box.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    box.rightClick.action = [this, name] { return context.workspace.takeOutOfNote(name); };
}

void MixerPanel::move(const juce::Component& slider, const ControlName& name, const ControlValue& value)
{
    beginOrGoOn(slider);
    if (turned == &slider) // Until the wheel or the keys have rested. A drag holds it by itself.
        handOnTurned = {context.workspace.keepStill(name)};
    const bool isDone = context.workspace.moveControl(name, value, this);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    if (!isDone)
        showSong(); // Or the slider would stay where the hand has it, and say so again with each movement.
}

/// For which effects there are.
void MixerPanel::putInto(int place, const Effect& effect)
{
    // While a finger holds the grid, a second one must not change the song.
    if (!context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed())
        context.workspace.change(setEffectAt(place, effect));
    closeLargeViewUnlessItFits(context.editor.song()); // The keyboard may have to go to a place that the view hides.
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong();
}

/// On the shelf, JUCE hands the keyboard from a plus to the new pedal in its place. This plus stands far from it.
void MixerPanel::putIntoStrip(int place, const Effect& effect)
{
    const bool hadKeyboard = board.placesOf(rackOf(place))->hasFocusAt(place);
    putInto(place, effect);
    const bool isThere = effectIn(context.editor.song(), place) == effect;
    if (hadKeyboard && isThere && cards[place]->isShowing()) // An armed note or a held grid can have refused it.
        cards[place]->grabKeyboardFocus();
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
    if (const auto* control = controlOf(place, button)) { // Another effect can have come a moment ago.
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
    handOnTurned.clear();
    context.workspace.letGoOfSlider(this);
}

void MixerPanel::changeListenerCallback(juce::ChangeBroadcaster* changed)
{
    if (changed == &context.sound)
        return useSampleRate(); // The sound device has begun anew.
    effectBar.listChanged();
    showSong();
}

void MixerPanel::useSampleRate()
{
    if (const auto rate = context.sound.status().sampleRate; rate > 0)
        for (auto* card : cards)
            card->setSampleRate(rate);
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
    if (!open || mixer::kindOf(effectIn(song, open->place)) != &open->kind)
        return;
    Effect effect = effectIn(song, open->place);
    for (const auto& held : heldAtPoint) // The song can have got another value back than automation had made of it.
        if (const auto start = held.isBack ? held.control.from(*held.atStart) : std::nullopt)
            held.control.write(effect, *start);
    open->view.show(effect);
}

void MixerPanel::showSong()
{
    const auto& song = context.workspace.songOnControls();
    const int armings = context.workspace.armings();
    const bool isOtherSong = shownSong != song.identity.value;
    if (std::exchange(shownArmings, armings) != armings || isOtherSong) {
        board.forgetInput();
        for (auto* card : cards)
            card->forgetInput();
        if (open)
            open->view.forgetInput();
    }
    if (isOtherSong) {
        closeLargeView(); // The shelf still belongs to the song before.
        shownSong = song.identity.value;
        showPresets(false);
        squash.clear();
        showSquash();
        needles.clear();
        showNeedles();
        openings.clear();
        showOpenings();
    }
    closeLargeViewUnlessItFits(context.editor.song());
    board.findUsedPlaces(context.editor.song());
    board.show(song);
    showEffects(song);
    if (isOtherSong)
        showRack(chosenRacks[shownSong]);
    else
        showOnShelf(heldSliders > 0 ? mixer::EffectShelf::ChangedBy::hand : mixer::EffectShelf::ChangedBy::elsewhere);
    showWhatIsInNote();
}

/// All in one go, because each picture of the window costs time, however little of it is new.
void MixerPanel::moveWithSound()
{
    const auto now = clock();
    if (meters.update(context.engine.takeLevels(), now, context.heard.delaySeconds()))
        board.showMeters(meters.places());
    followSquash(now);
    followReverbs(now);
    followPumpers(now);
    followGates(now);
    if (open)
        open->view.moveWithSound();
}

void MixerPanel::followSquash(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) {
        return (card->hasRadar() || card->hasStereo()) && shelf.isInView(*card);
    };
    context.engine.watchCompressors(std::any_of(cards.begin(), cards.end(), isOneInView));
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
    const bool isSounding = isMakingSound(context.engine, now); // Not when the sound device went away during a song.
    const auto workedOut = isSounding ? context.engine.takeReverbLoudness() : LoudnessOfPlaces{};
    if (needles.update(workedOut, now, context.heard.delaySeconds()))
        showNeedles();

    // After a while without pictures, the fish go on from where they were.
    const auto seconds = std::min(0.1, std::chrono::duration<double>(now - std::exchange(lastPicture, now)).count());
    if (!isOneInView || !isSounding || !context.workspace.isPlaying() || showsLessMovement())
        return;
    for (auto* card : cards)
        if (isOceanInView(card))
            card->swimOn(seconds);
}

// Their pictures go by the place in the song that is heard, and not by when the mixer looks. So they jump with the
// song, and stay when it stops.
void MixerPanel::followPumpers(LiveEngine::Clock::time_point now)
{
    // Also while none is in view, so that it is right at once when one comes.
    motion.update(context.engine, now, context.heard.delaySeconds());
    const auto& heard = context.heard.heard();
    const int step = context.workspace.playhead().step;
    // From Stop on, although the end of the sound can take a moment to the ears.
    const bool isHeard = context.workspace.isPlaying() && heard.state == PlayState::playing;
    if (isHeard && isMakingSound(context.engine, now))
        pumperPictures.play(step, mixer::halfStepsAt(motion.stepNow(heard)));
    else
        pumperPictures.stand(step);
    const auto halfSteps = showsLessMovement() ? std::nullopt : pumperPictures.seen();
    for (auto* card : cards)
        if (card->hasStereo() && shelf.isInView(*card))
            card->danceTo(halfSteps);
}

void MixerPanel::showNeedles()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showNeedle(needles.decibels()[static_cast<size_t>(place)]);
}

// The doors show something, as the radar does, and do not only look nice. So they go on with less movement, too.
void MixerPanel::followGates(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) { return card->hasDoors() && shelf.isInView(*card); };
    context.engine.watchGates(std::any_of(cards.begin(), cards.end(), isOneInView));
    // Without a sound device, the doors would stand open for ever.
    const auto workedOut = isMakingSound(context.engine, now) ? context.engine.takeGateOpenings() : OpeningOfPlaces{};
    if (openings.update(workedOut, now, context.heard.delaySeconds()))
        showOpenings();
}

void MixerPanel::showOpenings()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showOpening(openings.decibels()[static_cast<size_t>(place)]);
}

/// Then the settings of its effect stand there.
bool MixerPanel::hidesShelf() const
{
    return open && open->view.settings() != nullptr;
}

/// What Undo changes in another rack comes into view as well, unless the large view shows it already.
void MixerPanel::showOnShelf(mixer::EffectShelf::ChangedBy by)
{
    const auto effects = mixer::allEffectsOf(context.editor.song());
    const auto changed = shelf.onlyChange(effects);
    if (by == mixer::EffectShelf::ChangedBy::elsewhere && changed && !hidesShelf()) {
        const auto place = static_cast<int>(*changed);
        const bool isInLargeView = open && open->place == place;
        if (rackOf(place) != shelf.rack() && !isInLargeView)
            return showEffect(place);
    }
    shelf.show(effects, by);
    linkNames();
    touch(changed ? static_cast<int>(*changed) : openEffect.place()); // It can be of another kind now.
}

/// Also for another song that has come into view. The keyboard never stays on something that nobody sees, or JUCE would
/// give it to any other control. A large view stays, also of an effect in another rack.
void MixerPanel::showRack(Rack rack)
{
    if (hidesShelf())
        closeLargeView();
    racks.show(rack);
    if (rack != shelf.rack() && shelf.hasKeyboardFocus(true))
        racks.focusChosen();
    chosenRacks[shownSong] = rack;
    shelf.showRack(rack, mixer::allEffectsOf(context.editor.song()), onShelf(rack).position);
    openEffect.showRack(rack);
    board.showRack(rack);
    linkNames();
    touch(openEffect.place());
}

/// A large view of another effect stays open, unless it hides this one.
void MixerPanel::showEffect(int place)
{
    const bool hadKeyboard = board.nameWithFocus() == place;
    if (hidesShelf() && open->place != place)
        closeLargeView();
    if (rackOf(place) != shelf.rack())
        showRack(rackOf(place));
    touch(place);
    shelf.glideTo(static_cast<size_t>(place));
    if (hadKeyboard && !board.nameWithFocus()) // Its rack fits, so the names are no links any more.
        cards[place]->focusNearby();
}

void MixerPanel::linkNames()
{
    const bool areLinks = shelf.rack() != Rack::tracks || shelf.canSlide();
    if (!areLinks && board.nameWithFocus())
        racks.focusChosen(); // Before the name goes, or JUCE would give the keyboard to a send.
    board.linkNames(areLinks);
}

void MixerPanel::showWhatIsInNote()
{
    const auto isInNote = [this](const ControlName& name) { return context.workspace.valueInNote(name).has_value(); };
    const auto show = [&](mixer::VolumeControl& control, const ControlName& name) {
        control.showInNote(isInNote(name), context.workspace.noteFor(name));
    };
    const auto showStrip = [&](mixer::SwitchedStrip& strip, ControlName::Owner owner, int number) {
        show(strip, ofStrip(owner, number, "volume"));
        strip.showSwitchesInNote(isInNote(ofStrip(owner, number, "mute")), isInNote(ofStrip(owner, number, "solo")));
    };
    for (int track = 1; track <= trackCount; ++track)
        showStrip(*board.strips()[track - 1], ControlName::Owner::track, track);
    for (int row = 1; row <= rowCount; ++row)
        showStrip(*board.groupStrips()[row - 1], ControlName::Owner::trackGroup, row);
    show(board.masterStrip(), mixer::masterVolume());
    for (const auto& [box, name] : boxes)
        box->showInNote(isInNote(name), context.workspace.noteFor(name));
    const auto showButtons = [&](int place, const std::vector<mixer::ButtonOfSetting>& buttons) {
        for (const auto& [button, setting] : buttons) {
            const auto* control = controlOf(place, setting);
            button.showInNote(control != nullptr && isInNote(ofEffect(place, *control)));
        }
    };
    for (int place = 0; place < cards.size(); ++place) {
        showButtons(place, cards[place]->rackButtons());
        cards[place]->showEditInNote(
            std::ranges::any_of(behindEdit(place, effectIn(context.editor.song(), place)), isInNote));
    }
    if (!open)
        return;
    const auto goesElsewhere = [this](const Held& held) {
        return context.workspace.noteFor(held.name) != held.goesInto;
    };
    if (std::ranges::any_of(heldAtPoint, goesElsewhere))
        open->view.forgetInput();
    showButtons(open->place, open->view.buttons());
    open->view.showWhatIsInNote();
}

void MixerPanel::resized()
{
    constexpr int spaceBetween = 7;
    constexpr int besideRacks = 4; // The pedals need the room more.
    auto* settings = open ? open->view.settings() : nullptr;
    racks.setVisible(settings == nullptr);
    racks.setBounds(getLocalBounds().withWidth(mixer::RackChoice::width()));
    shelf.setBounds(settings != nullptr ? getLocalBounds()
                                        : getLocalBounds().withTrimmedLeft(racks.getWidth() + besideRacks));
    presets.setBounds(shelf.getBounds());
    linkNames();
    if (settings != nullptr) {
        const int besideCard = cards[open->place]->getWidth() + spaceBetween;
        settings->setBounds(getLocalBounds().withTrimmedLeft(besideCard));
    }
}

} // namespace iconsequence
