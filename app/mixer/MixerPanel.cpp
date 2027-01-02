#include "MixerPanel.h"
#include "../grid/AutomationGraph.h"
#include "../synth/ToText.h"
#include "core/edit/EffectGoalCommands.h"
#include "core/edit/MoveEffect.h"
#include "synth/engine/SongAutomation.h"

#include "EffectNames.h"
#include "StepOfSong.h"
#include "pedals/AstroMatic.h"
#include "pedals/BeatGlow.h"

namespace iconsequence {

using mixer::effectIn;
using MixerView = mixer::SongOnShelf::View;

namespace {
constexpr double longestWithoutSound = 0.3; // In seconds. Even large blocks come far sooner after each other.
const juce::String viewSetting = "mixer.viewOfPumpers";
const juce::String olderViewSetting = "mixer.pumpersShowTheSound"; // Or the frogs. There were only two.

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

std::optional<ControlName> mixControlAt(const Song& song, int place)
{
    const auto& effect = effectIn(song, place);
    if (!mixer::showsRowMix(effect, place))
        return std::nullopt;
    const auto* control = mixer::controlOf(effect, "mix");
    return control != nullptr ? std::optional{ofEffect(place, *control)} : std::nullopt;
}

const EffectControl& freezeControl()
{
    static const auto& control = *mixer::controlOf(Reverb{}, "freeze");
    return control;
}

const EffectControl& holdControl()
{
    static const auto& control = *mixer::controlOf(Stutter{}, "hold");
    return control;
}

bool followsPlayhead(const std::optional<AutomationInput>& input)
{
    const auto* armed = input ? std::get_if<ArmedInput>(&*input) : nullptr;
    return armed && armed->follows;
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

std::vector<ControlName> ofOtherBands(int place, const Effect& effect, int shownBand)
{
    std::vector<ControlName> names;
    for (const auto* control : mixer::controlsOfOtherBands(effect, shownBand))
        names.push_back(ofEffect(place, *control));
    return names;
}

/// Empty when more than one is different, or something else.
std::optional<int> onlyBandChanged(const Effect& before, const Effect& now)
{
    const auto *old = std::get_if<Eq>(&before), *eq = std::get_if<Eq>(&now);
    if (old == nullptr || eq == nullptr)
        return std::nullopt;
    const auto change = std::ranges::mismatch(old->bands, eq->bands);
    if (change.in1 == old->bands.end() || !std::equal(change.in1 + 1, old->bands.end(), change.in2 + 1))
        return std::nullopt;
    return static_cast<int>(change.in1 - old->bands.begin());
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
    followMovedEffects(); // Undo can have moved some while the mixer was closed. The row below remembers presets.
    showRack(positions[shownSong].chosenRack);
    shelf.onSlide = [this] { onShelf(shelf.rack()).position = shelf.position(); };
    shelf.onTouch = [this](size_t place) { touch(static_cast<int>(place)); };
    racks.onChoose = [this](Rack rack) {
        context.panels.showEffectShelf();
        showPresets(false);
        showRack(rack);
    };
    board.onChooseRack = [this](Rack rack) {
        if (rack == Rack::tracks)
            showSends();
        racks.onChoose(rack);
    };
    board.onShowEffect = [this](int place) {
        if (rackOf(place) == Rack::tracks)
            showSends();
        context.panels.showEffectShelf();
        auto& card = *cards[place];
        const bool isThere = shelf.isWhole(card) && mixer::kindOf(effectIn(context.editor.song(), place)) != nullptr;
        showPresets(false);
        showEffect(place);
        if (isThere) // Or nothing would tell that the click has arrived.
            card.lightUp();
    };
    board.onWayBack = [this] { showSends(); };
    for (const auto rack : allRacks) {
        auto& places = board.placesOf(rack);
        places.onTogglePower = [this](int place) { press(place, mixer::onButton()); };
        places.beforePutIn = [this] { showSong(); }; // The news of a change may still be on its way.
        places.onPutIn = [this](int place, const Effect& effect) { putIntoColumn(place, effect); };
    }
    drag.onMove = [this](const mixer::DraggedEffect* effect) { showDrag(effect); };
    drag.onDrop = [this](int from, int to) { drop(from, to); };
    drag.onPointer = [this](juce::Point<float> onScreen) { reach.pointAt(onScreen); };
    reach.onSlide = [this] { drag.placesHaveMoved(); };
    reach.onShowRack = [this](Rack rack) {
        racks.onChoose(rack);
        drag.placesHaveMoved();
    };
    effectBar.onGoTo = [this](int place) {
        if (place == openEffect.place()) // With the arrows, the list goes along.
            showPresets(false);
        showEffect(place);
    };
    effectBar.onPreset = [this] { showPresets(!presets.isVisible()); };
    effectBar.goalButton().beforeChoice = [this] { showSong(); };
    effectBar.goalButton().onChoose = [this](int place, const auto& goal) { chooseWay(place, goal); };
    connectMixBox();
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
    selectionChanged();
    context.sound.addChangeListener(this);
    useSampleRate();
    showSong();
    restoreDisplay();
    meterPace.startTimerHz(mixer::meterPicturesPerSecond);
}

MixerPanel::~MixerPanel()
{
    context.engine.watchCompressors(false);
    context.engine.watchReverbs(false);
    context.engine.watchGates(false);
    context.engine.watchLoudnessIn(false);
    context.engine.watchFlangerSweeps(false);
    context.engine.watchIntoDelays(false);
    context.engine.stopWatchingStutters();
    context.engine.watchRounds(false);
    context.engine.watchEqs(false);
    context.engine.setEqSolo(std::nullopt);
    context.engine.watchLufs(false);
    context.engine.setMaximizerCompare(std::nullopt);
    context.engine.watchCutoffs(false);
    context.engine.watchBumperHits(false);
    context.engine.watchTremoloSteps(false);
    context.sound.removeChangeListener(this);
    context.workspace.removeListener(this);
    context.songChanges.removeChangeListener(this);
    for (const auto& list : context.ownEffects.all())
        list->changes.removeChangeListener(this);
    writtenByHand.clear(); // A slider can still call onDragEnd as the cards go away.
    endUndoStep(); // The panel can close while a slider is held.
}

void MixerPanel::selectionChanged()
{
    for (int track = 0; track < trackCount; ++track)
        board.strips()[track]->writeTrack.setToggleState(track == context.workspace.cursor().track,
                                                        juce::dontSendNotification);
}

void MixerPanel::connectTrack(int track)
{
    board.strips()[track]->writeTrack.onClick = [this, track] {
        context.workspace.selectWriteTrack(track);
    };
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
        return placeOf(ofEffect(place, *control), mixer::isLit(setting, shownAt(place)));
    };
    button.keepStill = [this, place, &setting]() -> HeardControls::Token {
        const auto* control = controlOf(place, setting);
        if (!control)
            return nullptr;
        const auto name = ofEffect(place, *control);
        if (graph)
            graph->preview(name, storedIn(shownAt(place), *control));
        return context.workspace.keepStill(name);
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
    for (const auto& box : card->boxes()) {
        if (box.kind.outputVolume && std::string_view{box.setting.id} == "volume")
            effectBar.addVolume(place, box.kind, box.box);
        connectSetting(place, box);
    }
    for (const auto& button : card->rackButtons())
        connectButton(place, button);
    card->onReplace = [this, place](const Effect& effect) { putInto(place, effect); };
    card->beforePress = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    card->onEdit = [this, place] { openOrClose(place); };
    card->onSolo = [this, place] { toggleEqSolo(place); };
    card->onCompare = [this, place] { toggleMaximizerCompare(place); };
    card->showsLessMovement = [this] { return showsLessMovement(); };
    card->onView = [this] { changeViewOfPumpers(); };
    card->showView(viewOfPumpers());
    card->onRightClickEdit = [this, place] {
        const auto& effect = effectIn(context.editor.song(), place);
        return context.workspace.takeOutOfNote(ofOtherBands(place, effect, bandShownAt(place)));
    };
    card->onChooseBand = [this, place](int band) { chooseBand(place, band); };
    card->chooseBand(bandShownAt(place));
    connect(card->points(), place);
    shelf.add(*card);
}

void MixerPanel::touch(int place)
{
    onShelf(rackOf(place)).lastTouched = place - firstPlaceOf(rackOf(place));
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

/// In the place of the settings.
void MixerPanel::showList(bool isShown)
{
    if (isShown == presets.isVisible())
        return;
    if (presets.hasKeyboardFocus(true) || shelf.hasKeyboardFocus(true))
        effectBar.focusPreset(); // What is hidden cannot keep it.
    presets.setVisible(isShown);
    shelf.setVisible(!isShown);
    if (isShown) {
        followEqSolo(); // Its button is out of view.
        followMaximizerCompare();
    }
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
    effectBar.showMix(context.workspace.songOnControls(), openEffect.place());
    showMixInNote();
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
    if (!effectBar.isNamingPreset()) // Else the line for that preset comes back after this.
        naming = Naming{openEffect.here(), {}};
    effectBar.openLineForFolder().openForRenamingFolder(
        folder, [this, folder](const juce::String& chosen, const auto&) -> Status {
            if (const auto renamed = openEffect.renameFolder(folder, chosen); !renamed)
                return renamed;
            presets.choose({SoundFolder::Kind::own, folderNamed(chosen.toStdString(), wordsForPresets)});
            return Done{};
        });
}

int MixerPanel::bandShownAt(int place) const
{
    return positions[shownSong].chosenBands.at(static_cast<size_t>(place));
}

void MixerPanel::chooseBand(int place, int band)
{
    positions[shownSong].chosenBands.at(static_cast<size_t>(place)) = band;
    cards[place]->chooseBand(band);
    if (open && open->place == place)
        open->view.chooseBand(band);
    followEqSolo();
    showWhatIsInNote();
}

/// For Undo and Redo, so that a person sees on the pedal what has changed.
void MixerPanel::chooseBandChangedBy(const AllEffects& now)
{
    const auto place = shelf.onlyChange(now);
    if (!place)
        return;
    if (const auto band = onlyBandChanged(shelf.effects()[*place], now[*place]))
        chooseBand(static_cast<int>(*place), *band);
}

/// From the view of another effect, this goes straight there.
void MixerPanel::openOrClose(int place)
{
    if (!board.isVisible() || board.isCompact()) {
        if (!open)
            positions[shownSong].view = MixerView::grid;
        context.panels.showMixerLayout(board.isVisible() ? MixerLayout::full : MixerLayout::display);
        if (board.isVisible() && open && open->place == place)
            return;
    }
    if (open && open->place == place) {
        popDisplay();
        return;
    }
    closeLargeView();
    openLargeView(place);
}

void MixerPanel::removeGraph()
{
    if (!graph)
        return;
    board.showAllSends();
    graph.reset();
    onRackChanged();
}

void MixerPanel::toggleGraph(GridArea& grid, bool withFaders)
{
    if (graph) {
        popDisplay();
        return;
    }
    closeLargeView();
    auto& saved = positions[shownSong];
    saved.displays.clear();
    saved.view = MixerView::grid;
    graph = std::make_unique<AutomationGraph>(context, grid);
    graph->onClose = [this] { popDisplay(); };
    graph->onReveal = [this](std::size_t target) { revealControl(target); };
    board.showPicture(*graph, std::nullopt);
    context.panels.showMixerLayout(withFaders ? MixerLayout::full : MixerLayout::display);
}

void MixerPanel::setLayout(MixerLayout layoutToShow)
{
    if (layoutToShow == MixerLayout::faders)
        removeGraph();
    board.setLayout(layoutToShow);
    auto& saved = positions[shownSong];
    if (board.isCompact() && !open && !saved.displays.empty()) {
        saved.view = MixerView::pedal;
        restoreDisplay();
    }
}

bool MixerPanel::rackActive() const
{
    if (!showsUpperHalf() || graph)
        return false;
    if (!open)
        return true;
    const auto& displays = positions.at(shownSong).displays;
    for (auto it = displays.rbegin(); it != displays.rend(); ++it)
        if (it->previous != MixerView::pedal)
            return it->previous != MixerView::grid;
    return false;
}

void MixerPanel::toggleRack(bool withFaders)
{
    auto& saved = positions[shownSong];
    if (graph) {
        removeGraph();
        saved.view = MixerView::sendsOverGrid;
        onRackChanged();
    } else if (!showsUpperHalf()) {
        showSends();
        context.panels.showMixerLayout(withFaders ? MixerLayout::full : MixerLayout::display);
    } else if (open) {
        saved.displays.pop_back();
        saved.view = MixerView::sendsOverGrid;
        closeLargeView();
    } else if (saved.view == MixerView::sendsOverPedal && !saved.displays.empty()) {
        for (auto& display : saved.displays) {
            if (display.previous == MixerView::sendsOverGrid)
                display.previous = MixerView::grid;
            else if (display.previous == MixerView::sendsOverPedal)
                display.previous = MixerView::pedal;
        }
        saved.view = MixerView::pedal;
        restoreDisplay();
    } else {
        context.panels.showMixerLayout(withFaders ? MixerLayout::faders : MixerLayout::hidden);
    }
}

void MixerPanel::showSends()
{
    auto& saved = positions[shownSong];
    if (!showsUpperHalf())
        saved.view = MixerView::sendsOverGrid;
    else if (open)
        saved.view = MixerView::sendsOverPedal;
    closeLargeView();
}

void MixerPanel::restoreDisplay()
{
    if (graph)
        return;
    auto& saved = positions[shownSong];
    if (saved.view != MixerView::pedal || saved.displays.empty()) {
        if (board.isVisible() && board.displayOnly()) {
            // Removing the last display can delete this panel while it is updating the song.
            juce::MessageManager::callAsync([panel = SafePointer<MixerPanel>{this}] {
                if (panel && panel->board.isVisible() && panel->board.displayOnly() && !panel->open && !panel->graph)
                    panel->context.panels.showMixerLayout(MixerLayout::hidden);
            });
        }
        return;
    }
    const auto place = std::ranges::find(saved.effects, saved.displays.back().effect);
    openLargeView(static_cast<int>(place - saved.effects.begin()), false);
}

bool MixerPanel::popDisplay()
{
    if (graph) {
        removeGraph();
        context.panels.showMixerLayout(board.displayOnly() ? MixerLayout::hidden : MixerLayout::faders);
        return true;
    }
    if (!closeLargeView())
        return false;
    auto& saved = positions[shownSong];
    saved.view = saved.displays.back().previous;
    saved.displays.pop_back();
    if (saved.view == MixerView::pedal && saved.displays.empty())
        saved.view = MixerView::grid;
    if (saved.view == MixerView::grid)
        context.panels.showMixerLayout(board.displayOnly() ? MixerLayout::hidden : MixerLayout::faders);
    else if (saved.view == MixerView::pedal)
        restoreDisplay();
    return true;
}

void MixerPanel::openLargeView(int place, bool selectPedal)
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    const auto* kind = mixer::kindOf(effectIn(context.workspace.songOnControls(), place));
    if (kind == nullptr || kind->makeLargeView == nullptr)
        return;
    auto& view = largeViews[{kind, place}];
    if (view == nullptr) {
        view = kind->makeLargeView(context);
        for (const auto& each : view->boxes())
            connectSetting(place, each);
        for (const auto& each : view->buttons())
            connectButton(place, each);
        view->onClose = [this] { popDisplay(); };
        connect(*view, place);
    }
    if (board.hasFocusAtPlaces())
        cards[place]->focusEdit(); // They make room for the picture.
    removeGraph();
    open.emplace(OpenView{*view, *kind, place});
    if (selectPedal) {
        auto& saved = positions[shownSong];
        const auto id = saved.effects.at(static_cast<size_t>(place));
        const auto earlier = std::ranges::find(saved.displays, id, &mixer::SongOnShelf::Display::effect);
        if (earlier != saved.displays.end()) {
            const auto next = std::next(earlier);
            if (next != saved.displays.end() && next->previous == MixerView::pedal)
                next->previous = earlier->previous;
            saved.displays.erase(earlier);
        }
        saved.displays.push_back({id, effectIn(context.editor.song(), place).index(), saved.view});
        saved.view = MixerView::pedal;
        touch(place);
    }
    view->open(place);
    view->chooseBand(bandShownAt(place));
    view->showEqReaction(eqReactions.reactions()[static_cast<size_t>(place)]);
    view->showRound(rounds[static_cast<size_t>(place)].picture(false));
    cards[place]->showLargeViewOpen(true);
    board.showPicture(view->picture(), place);
    onRackChanged();
    showSong();
}

bool MixerPanel::goBack()
{
    if (effectBar.isNaming()) {
        effectBar.closeLines();
        showPreset();
        return true;
    }
    if (!presets.isVisible())
        return showsDisplay() && popDisplay();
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
    if (board.hasFocusAtPicture()) {
        if (presets.isVisible())
            effectBar.focusPreset();
        else if (rackOf(closing.place) == shelf.rack())
            cards[closing.place]->focusEdit(); // JUCE would give it to On, where Return switches the effect off.
        else
            racks.focusChosen();
    }
    board.showAllSends();
    onRackChanged();
    return true;
}

void MixerPanel::connect(mixer::PointsOfEffect& points, int place)
{
    using Settings = mixer::PointsOfEffect::Settings;
    points.beforePress = [this] { showSong(); };
    points.onChooseBand = [this, place](int band) { chooseBand(place, band); };
    points.isInNote = [this, place](std::string_view id) {
        const auto* control = mixer::controlOf(effectIn(context.editor.song(), place), id);
        return control != nullptr && context.workspace.valueInNote(ofEffect(place, *control)).has_value();
    };
    points.onGrab = [this, &points, place](const Settings& ofPoint) { grabPoint(points, place, ofPoint); };
    points.onMove = [this, &points, place](const Settings& ofPoint, const Effect& effect) {
        movePoint(points, place, ofPoint, effect);
    };
    points.onTakeBack = [this] { takePointBack(); };
    points.onLetGo = [this] {
        const bool hidesTheSong = std::ranges::any_of(heldAtPoint, [](const Held& held) {
            return held.isBack || followsPlayhead(held.goesInto);
        });
        heldAtPoint.clear();
        letGo();
        if (hidesTheSong)
            showEffects();
    };
    points.onTakeOutOfNote = [this, place](const Settings& ofPoint) {
        std::vector<ControlName> names;
        for (const auto& id : ofPoint)
            names.push_back(ofEffect(place, *mixer::controlOf(effectIn(context.editor.song(), place), id)));
        context.workspace.takeOutOfNote(names);
    };
}

void MixerPanel::grabPoint(mixer::PointsOfEffect& points, int place, const mixer::PointsOfEffect::Settings& ofPoint)
{
    grab();
    heldAtPoint.clear();
    if (points.picture().getParentComponent() == nullptr)
        return;
    pointsInHand = &points;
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
void MixerPanel::movePoint(mixer::PointsOfEffect& points, int place, const mixer::PointsOfEffect::Settings& ofPoint,
                           const Effect& moved)
{
    if (points.picture().getParentComponent() == nullptr)
        return;
    touch(place); // The wheel has not grabbed it.
    beginOrGoOn(points.picture());
    const Effect shown = effectIn(context.workspace.songOnControls(), place);
    std::vector<HeardControls::Token> still;
    for (const auto& id : ofPoint) {
        const auto& control = *mixer::controlOf(moved, id);
        const auto name = ofEffect(place, control);
        still.push_back(context.workspace.keepStill(name));
        const auto value = storedIn(moved, control);
        const auto held = std::ranges::find(heldAtPoint, name, &Held::name);
        const bool isHeld = held != heldAtPoint.end(); // Not by the wheel.
        if (isHeld && followsPlayhead(held->goesInto)) {
            if (value && held->last != value && context.workspace.moveControl(name, *value, this))
                held->last = value;
            continue;
        }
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
    if (turned == &points.picture()) // Until the wheel has rested, as in move().
        handOnTurned = std::move(still);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showEffects(); // Also ends the drag when the note has no room for it.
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
    if (context.workspace.isArmed())
        context.workspace.takeBackSlider(this);
    else
        for (auto& held : heldAtPoint)
            if (held.hasMoved)
                putBack(held);
    heldAtPoint.clear(); // So that the point shows what the song has.
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showEffects();
}

/// Undo can put another effect there, or none.
void MixerPanel::closeLargeViewUnlessItFits(const Song& song)
{
    auto& saved = positions[shownSong];
    const auto previous = saved.displays.empty() ? MixerView::grid : saved.displays.back().previous;
    std::erase_if(saved.displays, [&](const auto& display) {
        const auto place = std::ranges::find(saved.effects, display.effect);
        return place == saved.effects.end() ||
               effectIn(song, static_cast<int>(place - saved.effects.begin())).index() != display.kind;
    });
    if (open && mixer::kindOf(effectIn(song, open->place)) != &open->kind) {
        closeLargeView();
        if (previous == MixerView::sendsOverPedal || previous == MixerView::sendsOverGrid)
            saved.view = previous;
        else
            restoreDisplay();
    }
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
    control.onCancelRecording = [this] { context.workspace.takeBackSlider(this); };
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
    if (name.isOfEffect())
        box.onPress = [this, name, valueIn] {
            if (graph)
                graph->preview(name, valueIn(context.workspace.songOnControls()));
        };
    box.beforeMove = [this] { showSong(); };
    box.onDragEnd = [this, &box] {
        letGo();
        if (writtenByHand.erase(&box))
            showEffects();
    };
    box.onValueChange = [this, &box, name, stored] {
        const auto value = stored(box.amount());
        if (move(box, name, value) && name.isOfEffect() && box.getThumbBeingDragged() >= 0 &&
            followsPlayhead(context.workspace.noteFor(name)))
            writtenByHand[&box] = {name, value};
    };
    box.onStay = [this, &box, name, stored] {
        auto& workspace = context.workspace;
        if (!workspace.isArmed())
            return;
        const auto existing = workspace.valueInNote(name);
        const bool following = workspace.isPlaying() && workspace.isRecordOn();
        if (following ? existing && *existing != stored(box.amount()) : !existing)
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
    box.onCancelRecording = [this] { context.workspace.takeBackSlider(this); };
    box.rightClick.action = [this, name] { return context.workspace.takeOutOfNote(name); };
}

void MixerPanel::connectMixBox()
{
    auto& box = effectBar.mixBox();
    const auto controlNow = [this] { return mixControlAt(context.editor.song(), openEffect.place()); };
    box.onChange = [this, &box, controlNow](int mix) {
        if (const auto name = controlNow())
            move(box, *name, ControlValue{static_cast<double>(mix)});
    };
    box.onStay = [this, &box, controlNow](int mix) {
        if (const auto name = controlNow())
            if (context.workspace.isArmed() && !context.workspace.valueInNote(*name))
                box.onChange(mix);
    };
    box.keepStill = [this, controlNow]() -> HeardControls::Token {
        const auto name = controlNow();
        return name ? context.workspace.keepStill(*name) : nullptr;
    };
    box.ownMix = [this] {
        return rowMixOf(effectIn(context.workspace.songWithNote(), openEffect.place())).value_or(EffectMix::highest);
    };
    box.onType = [this, controlNow](int mix) {
        if (const auto name = controlNow()) {
            if (!context.workspace.moveControl(*name, ControlValue{static_cast<double>(mix)}))
                showSong();
            else
                showEffects();
        }
    };
    box.onCancelRecording = [this] { context.workspace.takeBackSlider(this); };
    box.onRightClick = [this, controlNow] {
        const auto name = controlNow();
        return name && context.workspace.takeOutOfNote(*name);
    };
    box.onGrab = [this] { grab(); };
    box.beforeMove = [this] { showSong(); };
    box.onLetGo = [this] { letGo(); };
}

bool MixerPanel::move(const juce::Component& slider, const ControlName& name, const ControlValue& value)
{
    beginOrGoOn(slider);
    if (turned == &slider) // Until the wheel or the keys have rested. A drag holds it by itself.
        handOnTurned = {context.workspace.keepStill(name)};
    const bool isDone = context.workspace.moveControl(name, value, this);
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    if (!isDone)
        showSong(); // Or the slider would stay where the hand has it, and say so again with each movement.
    else if (name.setting == "mix")
        showEffects(); // Keep the large compressor view and row in sync.
    return isDone;
}

/// For which effects there are.
void MixerPanel::putInto(int place, const Effect& effect)
{
    // While a finger holds the grid, a second one must not change the song.
    const bool isFree = !context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed();
    if (isFree && context.workspace.change(setEffectAt(place, effect)))
        chooseBand(place, 0);
    closeLargeViewUnlessItFits(context.editor.song()); // The keyboard may have to go to a place that the view hides.
    showOnShelf(mixer::EffectShelf::ChangedBy::hand);
    showSong();
}

/// On the shelf, JUCE hands the keyboard from a plus to the new pedal in its place. This plus stands far from it.
void MixerPanel::putIntoColumn(int place, const Effect& effect)
{
    const bool hadKeyboard = board.placesOf(rackOf(place)).hasFocusAt(place);
    context.panels.showEffectShelf();
    putInto(place, effect);
    const bool isThere = effectIn(context.editor.song(), place) == effect;
    if (hadKeyboard && isThere && cards[place]->isShowing()) // An armed note or a held grid can have refused it.
        cards[place]->grabKeyboardFocus();
}

void MixerPanel::chooseWay(int place, const std::optional<EffectGoal>& goal)
{
    // While a finger holds the grid, a second one must not change the song.
    if (!context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed())
        context.workspace.change(goal ? setEffectGoal(place, *goal) : putOnInsert(place));
    showSong();
}

std::optional<mixer::EffectDrag::Grip> MixerPanel::gripOf(const juce::MouseEvent& press)
{
    using Grip = mixer::EffectDrag::Grip;
    if (const auto place = shelf.pressedBesideControls(press))
        return Grip{.place = *place, .needsHold = shelf.isFinger(press)};
    const auto place = board.placeAt(press.getEventRelativeTo(&board).getPosition());
    return place ? std::optional{Grip{.place = *place}} : std::nullopt;
}

std::optional<int> MixerPanel::placeAt(juce::Point<float> onScreen)
{
    const auto place = board.placeAt(board.getLocalPoint(nullptr, onScreen).roundToInt());
    return place ? place : shelf.placeAt(shelf.getLocalPoint(nullptr, onScreen).roundToInt());
}

std::optional<mixer::DraggedEffect> MixerPanel::pickUp(int place)
{
    showSong(); // The news of a change from elsewhere may still be on its way.
    const auto& song = context.editor.song();
    if (mixer::kindOf(effectIn(song, place)) == nullptr)
        return {};
    draggedIdentity = song.effectIdentities.value.at(static_cast<size_t>(place));
    shelf.takeFromHand(); // It stays where it is, also below a finger.
    mixer::DraggedEffect effect{.from = place, .name = mixer::shortNameOf(effectIn(song, place)),
                                .bothNames = mixer::bothNamesOf(*mixer::kindOf(effectIn(song, place)))};
    for (int to = 0; to < allEffectPlaceCount; ++to)
        effect.takes.at(static_cast<size_t>(to)) = to != place && checkEffectMove(song, place, to).ok();
    return effect;
}

void MixerPanel::showDrag(const mixer::DraggedEffect* effect)
{
    if (effect == nullptr)
        reach.stop();
    board.showDrag(effect);
    for (auto* card : cards)
        card->showDrag(effect);
}

/// The shelf keeps the rack that it shows, so that a person can go on with the next effect of it.
void MixerPanel::drop(int from, int to)
{
    // While a finger holds the grid, a second one must not change the song.
    const bool isFree = !context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed();
    const bool isMoved = isFree && context.workspace.change(moveEffect(from, to));
    showSong();
    if (!isMoved)
        return;
    touch(to);
    if (rackOf(to) == shelf.rack())
        shelf.glideTo(static_cast<size_t>(to));
}

/// A key can undo what has brought the effect here.
void MixerPanel::stopDragOfAnother()
{
    const auto& song = context.editor.song();
    const auto& effect = drag.dragged();
    if (effect && (song.effectIdentities.value.at(static_cast<size_t>(effect->from)) != draggedIdentity
                   || mixer::kindOf(effectIn(song, effect->from)) == nullptr))
        drag.stop();
}

std::optional<int> MixerPanel::placeWithKeyboard() const
{
    for (int place = 0; place < cards.size(); ++place)
        if (cards[place]->hasKeyboardFocus(true))
            return place;
    return {};
}

/// The song has the settings, and only the screen knows these: the last preset that it has named, the band on the
/// pedal, and the large view. Gives the new place of an effect that has the keyboard.
std::optional<int> MixerPanel::followMovedEffects()
{
    auto& onScreen = positions[shownSong];
    auto placeOfView = open ? std::optional{open->place} : std::nullopt;
    auto keyboard = placeWithKeyboard();
    bool hasMoved = false;
    followEffects(onScreen.effects, context.editor.song().effectIdentities, [&](int one, int other) {
        const auto first = static_cast<size_t>(one), second = static_cast<size_t>(other);
        std::swap(onScreen.lastPresets.at(first), onScreen.lastPresets.at(second));
        std::swap(onScreen.chosenBands.at(first), onScreen.chosenBands.at(second));
        for (auto* place : {&placeOfView, &keyboard})
            if (*place == one || *place == other)
                *place = *place == one ? other : one;
        hasMoved = true;
    });
    if (!hasMoved)
        return {};
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->chooseBand(bandShownAt(place));
    if (open && placeOfView != open->place) {
        closeLargeView();
        openLargeView(*placeOfView, false);
    }
    return keyboard;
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
    const auto* control = controlOf(place, button);
    if (control == nullptr) // Another effect can have come a moment ago.
        return;
    const bool wasLit = mixer::isLit(button, shownAt(place));
    const auto name = ofEffect(place, *control);
    if ((control != &freezeControl() && control != &holdControl()) || context.workspace.noteFor(name))
        return press(name, control->stored(button.choice.value_or(wasLit ? 0 : 1)));

    if (!context.workspace.isGridHeld()) {
        if (control == &holdControl())
            context.engine.setStutterHold(place, !wasLit);
        else
            context.engine.setFreeze(place, !wasLit);
    }
    touch(place);
}

// Freeze and Hold belong to the sound until a note is on the controls. Stop releases both.
bool MixerPanel::holdsSound(int place, const EffectControl& control) const
{
    if (context.workspace.noteFor(ofEffect(place, control)))
        return control.valueIn(effectIn(context.workspace.songOnControls(), place)).value_or(0) > 0;
    const auto index = &control == &holdControl() ? automated::holdOf(place) : automated::freezeOf(place);
    return context.engine.heardValues().at(index).value_or(0) > 0;
}

Effect MixerPanel::shownAt(int place) const
{
    Effect effect = effectIn(context.workspace.songOnControls(), place);
    // The next step may have no note. Keep both the pedal and its large view under the hand.
    for (const auto& [box, written] : writtenByHand) {
        const auto& [name, value] = written;
        if (box->hasDragEnded() || name.placeOfEffect() != place)
            continue;
        if (const auto* control = mixer::controlOf(effect, name.setting); control && control->kind == name.kind)
            control->write(effect, control->from(value).value());
    }
    for (const auto& held : heldAtPoint) {
        if (held.name.placeOfEffect() == place && followsPlayhead(held.goesInto) && held.last)
            held.control.write(effect, held.control.from(*held.last).value());
    }
    if (auto* reverb = std::get_if<Reverb>(&effect))
        reverb->isFrozen = holdsSound(place, freezeControl());
    if (auto* stutter = std::get_if<Stutter>(&effect))
        stutter->hold = holdsSound(place, holdControl());
    return effect;
}

void MixerPanel::followHeldSounds()
{
    for (int place = 0; place < cards.size(); ++place) {
        const auto& card = *cards[place];
        if ((card.hasOcean() && card.holdsSound() != holdsSound(place, freezeControl())) ||
            (card.hasStutter() && card.holdsSound() != holdsSound(place, holdControl())))
            return showEffects();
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
    showEffects();
}

/// As they are on the controls.
void MixerPanel::showEffects()
{
    const auto& song = context.workspace.songOnControls();
    for (int place = 0; place < effectPlaceCount; ++place)
        cards[place]->explainWith(mixer::whatTracksDoIn(song, place));
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->show(asInHand(cards[place]->points(), shownAt(place)));
    effectBar.showMix(song, openEffect.place());
    if (!open)
        return;
    if (const Effect effect = shownAt(open->place); mixer::kindOf(effect) == &open->kind)
        open->view.show(asInHand(open->view, effect));
}

/// The song can have got another value back than automation had made of it.
Effect MixerPanel::asInHand(const mixer::PointsOfEffect& points, Effect effect) const
{
    if (&points != pointsInHand)
        return effect;
    for (const auto& held : heldAtPoint)
        if (const auto start = held.isBack ? held.control.from(*held.atStart) : std::nullopt)
            held.control.write(effect, *start);
    return effect;
}

void MixerPanel::showSong()
{
    const auto& song = context.workspace.songOnControls();
    const int armings = context.workspace.armings();
    const bool isOtherSong = shownSong != song.identity.value;
    if (std::exchange(shownArmings, armings) != armings || isOtherSong) {
        board.forgetInput();
        effectBar.forgetInput();
        for (auto* card : cards)
            card->forgetInput();
        if (open)
            open->view.forgetInput();
    }
    if (isOtherSong) {
        drag.stop();
        closeLargeView(); // The shelf still belongs to the song before.
        soloedEq.reset();
        shownSong = song.identity.value;
        showPresets(false);
        for (int place = 0; place < cards.size(); ++place)
            cards[place]->chooseBand(bandShownAt(place));
        squash.clear();
        showSquash();
        needles.clear();
        ampNeedles.clear();
        showNeedles();
        openings.clear();
        showOpenings();
        maximizerNeedles.rest();
        showHeldBack();
        shownLufs.fill(lufsSilent);
        for (auto* card : cards)
            card->showLufs(lufsSilent);
        loudnessIn.clear();
        hits.forget();
        waitingSweeps = {};
        sweeps = {};
        echoes.forget();
        for (auto* card : cards)
            card->clearSlice();
        for (auto& round : rounds)
            round.clear();
        eqReactions.clear();
        showEqReactions();
        cutoffs.clear();
        bumperLights.forget();
        showBumpers();
        waitingTremoloSteps = {};
        shownTremoloSteps.fill(tremoloStepInactive);
        showTremoloSteps();
        tones.rest();
    }
    stopDragOfAnother();
    const auto movedWithKeyboard = followMovedEffects();
    closeLargeViewUnlessItFits(context.editor.song());
    board.findUsedPlaces(context.editor.song());
    board.show(song);
    showEffects();
    followEqSolo();
    followMaximizerCompare();
    if (isOtherSong) {
        showRack(positions[shownSong].chosenRack);
        restoreDisplay();
    } else
        showOnShelf(heldSliders > 0 ? mixer::EffectShelf::ChangedBy::hand : mixer::EffectShelf::ChangedBy::elsewhere);
    if (movedWithKeyboard && cards[*movedWithKeyboard]->isShowing())
        cards[*movedWithKeyboard]->focusNearby(); // Or the row would name what stands in its old place.
    showWhatIsInNote();
}

/// All in one go, because each picture of the window costs time, however little of it is new.
void MixerPanel::moveWithSound()
{
    const auto now = clock();
    followHeldSounds();
    if (meters.update(context.engine.takeLevels(), now, context.heard.delaySeconds()))
        board.showMeters(meters.places());
    followSquash(now);
    followReverbs(now);
    followPlace(now);
    followGates(now);
    followHits(now);
    followEchoes(now);
    followStutters(now);
    followRounds(now);
    followEqs(now);
    followLufs(now);
    followMaximizerCompare();
    followCutoffs(now);
    followBumpers(now);
    followTremoloSteps(now);
    tones.update(now, showsLessMovement(), isPlayingNow(now));
    if (open)
        open->view.moveWithSound();
}

void MixerPanel::followSquash(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) {
        return (card->hasRadar() || card->hasStereo() || card->hasRacer()) && shelf.isInView(*card);
    };
    context.engine.watchCompressors(std::any_of(cards.begin(), cards.end(), isOneInView));
    // Without a sound device, the engine would give the last number for ever.
    const auto workedOut = isMakingSound(context.engine, now) ? context.engine.takeSquash() : SquashOfPlaces{};
    if (squash.update(workedOut, now, context.heard.delaySeconds()))
        showSquash();
    if (maximizerNeedles.follow(squash.decibels(), now))
        showHeldBack();
}

void MixerPanel::showSquash()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showSquashed(squash.decibels()[static_cast<size_t>(place)]);
}

void MixerPanel::showHeldBack()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showHeldBack(maximizerNeedles.decibels()[static_cast<size_t>(place)]);
}

void MixerPanel::followReverbs(LiveEngine::Clock::time_point now)
{
    const bool rests = showsLessMovement();
    const auto showsSpeaker = [this, rests](const auto* card) {
        const auto* speaker = card->speaker();
        return speaker != nullptr && speaker->isOn && !rests && shelf.isInView(*card);
    };
    const auto isNeedleInView = [&](const auto* card) {
        return (card->hasNeedle() && shelf.isInView(*card)) || showsSpeaker(card);
    };
    context.engine.watchReverbs(std::any_of(cards.begin(), cards.end(), isNeedleInView));
    const bool isSounding = isMakingSound(context.engine, now); // Not when the sound device went away during a song.
    const auto workedOut = isSounding ? context.engine.takeReverbLoudness() : LoudnessOfPlaces{};
    needles.update(workedOut, now, context.heard.delaySeconds());
    ampNeedles.update(workedOut, now, context.heard.delaySeconds());
    for (int place = 0; place < cards.size(); ++place) {
        auto* card = cards[place];
        if (card->speaker() != nullptr) {
            const auto peak = isSounding && showsSpeaker(card)
                ? std::optional{ampNeedles.peaks()[static_cast<size_t>(place)]}
                : std::nullopt;
            card->showSpeaker(peak, now);
        }
    }
    showNeedles(); // Each time, because an effect that has just come needs the rest of its own dial.

    // After a while without pictures, the fish go on from where they were.
    const auto seconds = std::min(0.1, std::chrono::duration<double>(now - std::exchange(lastPicture, now)).count());
    if (!isSounding || !context.workspace.isPlaying() || showsLessMovement())
        return;
    for (auto* card : cards)
        if (card->hasOcean() && shelf.isInView(*card))
            card->swimOn(seconds);
}

// The pictures and the rings of a pumper and the light of a tremolo go by the place in the song that is heard, and not
// by when the mixer looks. So they jump with the song. When it stops, the pictures stay, and all lights are full.
void MixerPanel::followPlace(LiveEngine::Clock::time_point now)
{
    // Also while none is in view, so that it is right at once when one comes.
    motion.update(context.engine, now, context.heard.delaySeconds());
    const auto& heard = context.heard.heard();
    const PlayPosition playhead = context.workspace.playhead();
    const int step = playhead.step;
    const PlayDirection direction = context.workspace.direction();
    std::optional<LineMotion::Step> stepNow;
    if (isPlayingNow(now))
        stepNow = motion.stepNow(heard);
    if (stepNow)
        pumperPictures.play(step, mixer::halfStepsAt(*stepNow, direction), direction);
    else
        pumperPictures.stand(step, direction);
    const bool rests = showsLessMovement();
    const auto halfSteps = rests ? std::nullopt : pumperPictures.seen();
    if (rests)
        stepNow.reset();
    const auto& song = context.workspace.songOnControls();
    const int patternSteps = playhead.place && *playhead.place >= 0 &&
                                     *playhead.place < static_cast<int>(song.order.size())
                                 ? playedStepCount(song, song.order[static_cast<size_t>(*playhead.place)])
                                 : stepCount;
    const mixer::NeonLight::Way way{song.shuffle, direction, patternSteps};
    const float beatGlow = stepNow ? mixer::glowOfBeat(*stepNow, way, mixer::secondsOfStep(context)) : 1.0f;
    for (int place = 0; place < cards.size(); ++place) {
        auto& card = *cards[place];
        if (!shelf.isInView(card))
            continue;
        if (card.hasStereo()) {
            card.danceTo(halfSteps);
            card.glow(beatGlow);
        }
        if (const auto* tremolo = std::get_if<Tremolo>(&effectIn(song, place)))
            card.shine(neons[static_cast<size_t>(place)].next(*tremolo, way, stepNow, now));
    }
}

// Not any more from Stop on, although the end of the sound can take a moment to the ears.
bool MixerPanel::isPlayingNow(LiveEngine::Clock::time_point now) const
{
    return context.workspace.isPlaying() && context.heard.heard().state == PlayState::playing &&
           isMakingSound(context.engine, now);
}

void MixerPanel::showNeedles()
{
    for (int place = 0; place < cards.size(); ++place) {
        const auto& ofKind = cards[place]->hasOcean() ? needles : ampNeedles;
        cards[place]->showNeedle(ofKind.decibels()[static_cast<size_t>(place)]);
    }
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

// The flaps of a tube drive move with what goes into it while the song plays, and after Stop until that has ended. They
// show what it does to the sound, so they go on with less movement. At rest they show Drive.
void MixerPanel::followHits(LiveEngine::Clock::time_point now)
{
    const bool rests = showsLessMovement();
    const auto rides = [this, rests](const auto* card) {
        const auto* chorus = card->chorus();
        return chorus != nullptr && chorus->isOn && !rests && shelf.isInView(*card);
    };
    const auto jumps = [this, rests](const auto* card) {
        const auto* crusher = card->crusher();
        return crusher != nullptr && crusher->isOn && !rests && shelf.isInView(*card);
    };
    const auto spins = [this, rests](const auto* card) {
        const auto* vinyl = card->vinyl();
        return vinyl != nullptr && vinyl->isOn && vinyl->mix.value() > 0 && !rests && shelf.isInView(*card);
    };
    const auto isOneInView = [&](const auto* card) {
        return rides(card) || spins(card) || jumps(card)
            || ((card->hasFlaps() || (!rests && card->hasFight())) && shelf.isInView(*card));
    };
    const auto watchesFlanger = [this](const auto* card) {
        const auto* flanger = card->flanger();
        return flanger != nullptr && flanger->isOn && flanger->mix.value() > 0 && shelf.isInView(*card);
    };
    const bool watching = !rests && std::any_of(cards.begin(), cards.end(), watchesFlanger);
    context.engine.watchFlangerSweeps(watching);
    if (watching) {
        waitingSweeps.add(context.engine.flangerSweepsNow(), now, context.heard.delaySeconds());
        while (const auto heard = waitingSweeps.next(now))
            sweeps = *heard;
    } else if (waitingSweeps.newest() != nullptr) {
        waitingSweeps = {};
        sweeps = {};
    }
    context.engine.watchLoudnessIn(watching || std::any_of(cards.begin(), cards.end(), isOneInView));
    loudnessIn.update(context.engine.takeLoudnessIn(), now, context.heard.delaySeconds());
    const bool hasSound = isMakingSound(context.engine, now);
    if (hasSound)
        hits.follow(loudnessIn.decibels(), now);
    else
        hits.forget();
    const bool isPlaying = isPlayingNow(now);
    for (int place = 0; place < cards.size(); ++place) {
        const auto index = static_cast<size_t>(place);
        if (cards[place]->hasFight()) {
            const bool visible = isOneInView(cards[place]);
            const auto level = hasSound ? loudnessIn.decibels()[index] : 0.0f;
            cards[place]->showFight(visible ? std::optional{level} : std::nullopt, now);
        }
        if (cards[place]->chorus() != nullptr) {
            const auto level = hasSound && rides(cards[place]) ? std::optional{loudnessIn.decibels()[index]}
                                                               : std::nullopt;
            cards[place]->rideWaves(level, mixer::secondsOfStep(context), now);
        }
        if (cards[place]->crusher() != nullptr)
            cards[place]->jump(jumps(cards[place]) ? hits.shares()[index] : 0);
        if (cards[place]->vinyl() != nullptr)
            cards[place]->spinRecord(spins(cards[place]) ? hits.shares()[index] : 0, now);
        const bool isMoving = isPlaying || hits.isSounding(index);
        cards[place]->showHit(isMoving ? std::optional{hits.shares()[index]} : std::nullopt);
        if (const auto* flanger = cards[place]->flanger()) {
            const auto picture = watching && watchesFlanger(cards[place])
                ? mixer::flangerPicture(*flanger, mixer::secondsOfStep(context), sweeps[index], hits.shares()[index])
                : mixer::FlangerPicture{};
            cards[place]->showFlanger(picture);
        }
    }
}

// They go on with less movement as well. When the last light has gone out after Stop, the tube shows all echoes of its
// delay again.
void MixerPanel::followEchoes(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) {
        const bool isInLargeView = open && card == cards[open->place];
        return card->delay() != nullptr && (isInLargeView || shelf.isInView(*card));
    };
    context.engine.watchIntoDelays(std::any_of(cards.begin(), cards.end(), isOneInView));
    const auto workedOut = context.engine.takeIntoDelays();
    const bool hasBegun = !std::exchange(wasPlaying, context.workspace.isPlaying()) && wasPlaying;
    const bool isSounding = isMakingSound(context.engine, now);
    if (hasBegun || !isSounding)
        echoes.forget(); // Play ends all that still rings.
    if (isSounding)
        echoes.follow(workedOut, now, context.heard.delaySeconds());
    if (open)
        open->view.showHeldBack(echoes.heldBackIn(static_cast<size_t>(open->place)), now);
    const bool isPlaying = isPlayingNow(now);
    const auto step = mixer::secondsOfStep(context);
    for (int place = 0; place < cards.size(); ++place)
        if (const auto* delay = cards[place]->delay()) {
            const auto index = static_cast<size_t>(place);
            const bool isMoving = delay->isOn && (isPlaying || echoes.goesOn(index, *delay, step));
            cards[place]->showEchoes(isMoving ? std::optional{echoes.lightsOf(index, *delay, step)} : std::nullopt);
        }
}

void MixerPanel::followStutters(LiveEngine::Clock::time_point now)
{
    const bool playing = isPlayingNow(now) && !showsLessMovement();
    for (int place = 0; place < cards.size(); ++place) {
        auto& card = *cards[place];
        const bool watch = playing && card.repeats() && shelf.isInView(card);
        const auto slice = context.engine.stutterIn(static_cast<std::size_t>(place), watch);
        if (watch)
            card.showSlice(slice, now, context.heard.delaySeconds());
        else if (card.hasStutter())
            card.clearSlice();
    }
}

// While the frogs are on the screen, too, so that View shows the sound at once.
void MixerPanel::followRounds(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) {
        const bool isInLargeView = open && card == cards[open->place];
        return card->hasStereo() && (isInLargeView || shelf.isInView(*card));
    };
    context.engine.watchRounds(std::any_of(cards.begin(), cards.end(), isOneInView));
    const bool showsPlace = isPlayingNow(now) && !showsLessMovement();
    for (int place = 0; place < cards.size(); ++place) {
        if (!isOneInView(cards[place]))
            continue;
        const auto number = static_cast<size_t>(place);
        rounds[number].update(context.engine.roundIn(number), now, context.heard.delaySeconds());
        const auto picture = rounds[number].picture(showsPlace);
        cards[place]->showRound(picture);
        cards[place]->flash(rounds[number].lightOfHit(now));
        if (open && open->place == place)
            open->view.showRound(picture);
    }
}

void MixerPanel::followEqs(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) {
        const bool isInLargeView = open && card == cards[open->place];
        return card->hasFrog() && (isInLargeView || shelf.isInView(*card));
    };
    context.engine.watchEqs(std::any_of(cards.begin(), cards.end(), isOneInView));
    const auto workedOut = isMakingSound(context.engine, now) ? context.engine.takeEqReactions() : EqReactionsOfPlaces{};
    if (eqReactions.update(workedOut, now, context.heard.delaySeconds()))
        showEqReactions();
}

void MixerPanel::showEqReactions()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showEqReaction(eqReactions.reactions()[static_cast<size_t>(place)]);
    if (open)
        open->view.showEqReaction(eqReactions.reactions()[static_cast<size_t>(open->place)]);
}

void MixerPanel::toggleEqSolo(int place)
{
    showSong();
    const auto& song = context.editor.song();
    const auto id = song.effectIdentities.value.at(static_cast<size_t>(place));
    const auto* eq = std::get_if<Eq>(&effectIn(song, place));
    if (soloedEq == id)
        soloedEq.reset();
    else if (eq != nullptr && eq->isOn)
        soloedEq = id;
    followEqSolo();
}

void MixerPanel::followEqSolo()
{
    std::optional<int> activePlace;
    if (soloedEq && !presets.isVisible()) {
        const auto& song = context.editor.song();
        const auto& ids = song.effectIdentities.value;
        const auto found = std::ranges::find(ids, *soloedEq);
        if (found != ids.end()) {
            const int place = static_cast<int>(found - ids.begin());
            const auto* eq = std::get_if<Eq>(&effectIn(song, place));
            if (eq != nullptr && eq->isOn && rackOf(place) == shelf.rack())
                activePlace = place;
        }
    }
    if (!activePlace)
        soloedEq.reset();
    context.engine.setEqSolo(
        activePlace ? std::optional{EqBandSolo{soloedEq->tag(), static_cast<size_t>(bandShownAt(*activePlace))}}
                    : std::nullopt);
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showSolo(activePlace && *activePlace == place);
}

void MixerPanel::followLufs(LiveEngine::Clock::time_point now)
{
    const auto isOneInView = [this](const auto* card) { return card->hasRacer() && shelf.isInView(*card); };
    const bool watch = std::any_of(cards.begin(), cards.end(), isOneInView);
    context.engine.watchLufs(watch);
    LufsOfPlaces workedOut;
    workedOut.fill(lufsSilent);
    if (watch && isMakingSound(context.engine, now))
        workedOut = context.engine.lufsNow();
    if (workedOut == shownLufs)
        return;
    shownLufs = workedOut;
    for (int place = 0; place < cards.size(); ++place)
        if (cards[place]->hasRacer())
            cards[place]->showLufs(shownLufs[static_cast<size_t>(place)]);
}

void MixerPanel::toggleMaximizerCompare(int place)
{
    showSong();
    const auto& song = context.editor.song();
    const auto id = song.effectIdentities.value.at(static_cast<size_t>(place));
    const auto* maximizer = std::get_if<Maximizer>(&effectIn(song, place));
    const auto current = context.engine.maximizerCompare();
    if (current && current->effect == id.tag())
        context.engine.setMaximizerCompare(std::nullopt);
    else if (maximizer != nullptr && maximizer->isOn)
        context.engine.setMaximizerCompare(MaximizerCompare{id.tag()});
    followMaximizerCompare();
}

void MixerPanel::followMaximizerCompare()
{
    const auto active = context.engine.maximizerCompare();
    std::optional<int> activePlace;
    if (active && !presets.isVisible()) {
        const auto& song = context.editor.song();
        const auto& ids = song.effectIdentities.value;
        const auto found = std::ranges::find_if(ids, [&](Identity id) { return id.tag() == active->effect; });
        if (found != ids.end()) {
            const int place = static_cast<int>(found - ids.begin());
            const auto* maximizer = std::get_if<Maximizer>(&effectIn(song, place));
            if (maximizer != nullptr && maximizer->isOn && rackOf(place) == shelf.rack())
                activePlace = place;
        }
    }
    if (active && !activePlace)
        context.engine.setMaximizerCompare(std::nullopt);
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showCompare(activePlace && *activePlace == place);
}

// The curve on the pedal of a filter and the one in its large view swing together. They rest with less movement.
void MixerPanel::followCutoffs(LiveEngine::Clock::time_point now)
{
    cutoffs.update(context.engine.cutoffsNow(), now, context.heard.delaySeconds());
    const bool canMove = !showsLessMovement() && isPlayingNow(now);
    const auto step = mixer::secondsOfStep(context);
    const auto& song = context.workspace.songOnControls();
    bool isAnySwinging = false;
    for (int place = 0; place < cards.size(); ++place) {
        const auto* filter = std::get_if<TrackFilter>(&effectIn(song, place));
        const bool isSwinging = canMove && filter != nullptr && mixer::swings(*filter, step);
        isAnySwinging = isAnySwinging || isSwinging;
        const auto cutoff = isSwinging ? cutoffs.inPlace(static_cast<size_t>(place)) : std::nullopt;
        cards[place]->showCutoff(cutoff);
        if (open && open->place == place)
            open->view.showCutoff(cutoff);
    }
    context.engine.watchCutoffs(isAnySwinging);
}

void MixerPanel::followBumpers(LiveEngine::Clock::time_point now)
{
    const bool rests = showsLessMovement();
    const auto isOneInView = [this](const auto* card) { return card->hasBumpers() && shelf.isInView(*card); };
    const bool watch = !rests && std::any_of(cards.begin(), cards.end(), isOneInView);
    context.engine.watchBumperHits(watch);
    const bool isSounding = isMakingSound(context.engine, now);
    const auto workedOut = watch && isSounding ? context.engine.bumperHitsNow() : BumperHitsOfPlaces{};
    bumperLights.update(workedOut, now, context.heard.delaySeconds(), rests || !isSounding);
    showBumpers();
}

void MixerPanel::showBumpers()
{
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->showBumpers(bumperLights.glowAt(static_cast<size_t>(place)),
            bumperLights.ballsAt(static_cast<size_t>(place)));
}

void MixerPanel::followTremoloSteps(LiveEngine::Clock::time_point now)
{
    const bool rests = showsLessMovement();
    const auto& song = context.workspace.songOnControls();
    const auto isActiveStepTremolo = [&](int place) {
        const auto* tremolo = std::get_if<Tremolo>(&effectIn(song, place));
        if (tremolo == nullptr || !tremolo->isOn || !tremolo->useSteps)
            return false;
        const bool isInLargeView = open && open->place == place;
        return isInLargeView || shelf.isInView(*cards[place]);
    };
    bool watch = false;
    if (!rests) {
        for (int place = 0; place < cards.size(); ++place)
            if (isActiveStepTremolo(place)) {
                watch = true;
                break;
            }
    }
    context.engine.watchTremoloSteps(watch);
    const bool isSounding = isMakingSound(context.engine, now);
    if (!watch || !isSounding) {
        waitingTremoloSteps = {};
        shownTremoloSteps.fill(tremoloStepInactive);
        showTremoloSteps();
        return;
    }
    waitingTremoloSteps.add(context.engine.tremoloStepsNow(), now, context.heard.delaySeconds());
    while (const auto heard = waitingTremoloSteps.next(now))
        shownTremoloSteps = *heard;
    showTremoloSteps();
}

void MixerPanel::showTremoloSteps()
{
    for (int place = 0; place < cards.size(); ++place) {
        const std::int32_t raw = shownTremoloSteps[static_cast<size_t>(place)];
        const std::optional<int> step = raw >= 0 ? std::optional{static_cast<int>(raw)} : std::nullopt;
        cards[place]->showTremoloStep(step);
        if (open && open->place == place)
            open->view.showTremoloStep(step);
    }
}

// One choice for all of them, and only on this computer.
mixer::ViewOfPumper MixerPanel::viewOfPumpers() const
{
    const auto& settings = context.settings;
    const auto chosen = settings.getValue(viewSetting);
    for (const auto& each : mixer::viewsOfPumper)
        if (chosen == each.id)
            return each.view;
    if (settings.containsKey(olderViewSetting) && !settings.getBoolValue(olderViewSetting))
        return mixer::ViewOfPumper::frogs;
    return mixer::viewsOfPumper.front().view;
}

void MixerPanel::changeViewOfPumpers()
{
    const auto& next = mixer::viewAfter(viewOfPumpers());
    context.settings.setValue(viewSetting, next.id);
    for (auto* card : cards)
        card->showView(next.view);
}

/// What Undo changes in another rack comes into view as well, unless the large view shows it already.
void MixerPanel::showOnShelf(mixer::EffectShelf::ChangedBy by)
{
    const auto effects = mixer::allEffectsOf(context.editor.song());
    const auto changed = shelf.onlyChange(effects);
    if (by == mixer::EffectShelf::ChangedBy::elsewhere) {
        chooseBandChangedBy(effects);
        const bool isInLargeView = open && changed && open->place == static_cast<int>(*changed);
        if (changed && !isInLargeView && rackOf(static_cast<int>(*changed)) != shelf.rack())
            return showEffect(static_cast<int>(*changed));
    }
    shelf.show(effects, by);
    touch(changed ? static_cast<int>(*changed) : openEffect.place()); // It can be of another kind now.
}

/// Also for another song that has come into view. The keyboard never stays on something that nobody sees, or JUCE would
/// give it to any other control. A large view stays, also of an effect in another rack.
void MixerPanel::showRack(Rack rack)
{
    racks.show(rack);
    if (rack != shelf.rack() && shelf.hasKeyboardFocus(true))
        racks.focusChosen();
    positions[shownSong].chosenRack = rack;
    shelf.showRack(rack, mixer::allEffectsOf(context.editor.song()), onShelf(rack).position);
    openEffect.showRack(rack);
    board.showRack(rack);
    touch(openEffect.place());
    followEqSolo();
    followMaximizerCompare();
}

/// A large view of another effect stays open.
void MixerPanel::showEffect(int place)
{
    if (rackOf(place) != shelf.rack())
        showRack(rackOf(place));
    touch(place);
    shelf.glideTo(static_cast<size_t>(place));
}

void MixerPanel::revealControl(std::size_t target)
{
    if (target < automated::firstOfEffects)
        return;
    const auto setting = automated::EffectSetting::from(target);
    const auto place = static_cast<int>(setting.place);
    const auto& control = effectControls()[setting.control];
    const auto& effect = effectIn(context.editor.song(), place);
    if (!control.valueIn(effect))
        return;
    context.panels.showEffectShelf();
    showPresets(false);
    showEffect(place);
    if (const auto* kind = mixer::kindOf(effect); kind && kind->bandCount > 0) {
        for (const auto& row : kind->rows) {
            const auto selectBand = [&](const auto& items) {
                for (size_t i = 0; i < items.size(); ++i)
                    if (items[i].id == control.setting)
                        chooseBand(place, kind->bandOf(i));
            };
            selectBand(row.settings);
            selectBand(row.buttons);
        }
    }
    auto name = ofEffect(place, control);
    if (const auto* flanger = cards[place]->flanger();
        flanger && (name.setting == "speed_hz" || name.setting == "speed_steps"))
        name.setting = flanger->sync ? "speed_steps" : "speed_hz";
    for (const auto& [box, connected] : boxes)
        if (connected == name && box->isShowing())
            return box->grabKeyboardFocus();
    for (const auto& [button, option] : cards[place]->rackButtons())
        if (button.isShowing() && option.id == control.setting && (!option.choice || button.getToggleState()))
            return button.grabKeyboardFocus();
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
        const auto others = ofOtherBands(place, effectIn(context.editor.song(), place), bandShownAt(place));
        cards[place]->showEditInNote(std::ranges::any_of(others, isInNote));
        if (cards[place]->hasFrog())
            cards[place]->points().showWhatIsInNote();
    }
    const auto goesElsewhere = [this](const Held& held) {
        return context.workspace.noteFor(held.name) != held.goesInto;
    };
    if (std::ranges::any_of(heldAtPoint, goesElsewhere))
        pointsInHand->forgetInput();
    if (open) {
        showButtons(open->place, open->view.buttons());
        open->view.showWhatIsInNote();
    }
    showMixInNote();
}

void MixerPanel::showMixInNote()
{
    const auto name = mixControlAt(context.editor.song(), openEffect.place());
    effectBar.mixBox().showInNote(name && context.workspace.valueInNote(*name).has_value(),
                                  name ? context.workspace.noteFor(*name) : std::nullopt);
}

void MixerPanel::resized()
{
    constexpr int besideRacks = 4; // The pedals need the room more.
    racks.setBounds(getLocalBounds().withWidth(mixer::RackChoice::width()));
    shelf.setBounds(getLocalBounds().withTrimmedLeft(racks.getWidth() + besideRacks));
    presets.setBounds(shelf.getBounds());
}

} // namespace iconsequence
