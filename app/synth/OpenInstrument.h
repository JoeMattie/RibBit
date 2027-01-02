#pragma once

#include "PresetList.h"
#include "WaveShape.h"
#include "songfile/format/SoundRules.h"

#include <functional>
#include <map>

namespace iconsequence {

struct AppContext;
class InstrumentKnobs;

// Which of the ArpPitches this control sets. Never the first, because that is the note itself.
std::optional<size_t> arpPitchOf(const ControlInfo&);

// The instrument that the synth strip and the synth page show, and every change they can make to it.
// It draws nothing.
//
// It is always the workspace's current instrument, so new notes get the sound that is on the page. The
// number may be one past the last instrument. That is the empty "new" slot, which becomes an instrument as
// soon as a sound is chosen for it.
class OpenInstrument {
public:
    // The controls and presets outlive this.
    OpenInstrument(AppContext&, std::span<const ControlInfo> controls, PresetList&);
    ~OpenInstrument();
    InstrumentKnobs& knobs() { return *midiKnobs; }

    InstrumentNumber number() const;
    const Instrument* sound() const; // Null in the empty slot.
    bool isEmptySlot() const { return sound() == nullptr; }

    // The instrument and the sound that an input began on, and whether it goes into an armed automation note. See
    // Workspace::armings().
    struct SoundAt {
        InstrumentNumber number;
        Identity sound;
        int armings;
        int songsShown;

        bool operator==(const SoundAt&) const = default;
        bool isSameSound(const SoundAt& other) const { return number == other.number && sound == other.sound; }
    };
    std::optional<SoundAt> soundHere() const;
    bool isStillOn(const std::optional<SoundAt>& sound) const;

    // One of the four oscillators of a sound, 0 for the first. The controls show and change the open one, but for those
    // that the whole sound has only once.
    int oscillator() const;
    void openOscillator(int oscillator);
    bool isOscillatorOn(int oscillator) const; // The first one always is.
    // One that was never on starts as a copy of the first. Later it comes back as it was.
    void switchOscillator(int oscillator, bool on);
    // The open oscillator takes over all settings of this one.
    void copyFromOscillator(int from);

    // While it is on, only the open oscillator of this sound is heard, whatever plays it. When that one is off, nothing
    // is. It is for listening and no part of the song. It goes off when another instrument or another sound opens.
    bool isSolo() const;
    void setSolo(bool);

    // A sound that has only the open oscillator, with what the controls show.
    Instrument oscillatorAlone() const;

    // The oscillator that an input on a control began on.
    struct OscillatorAt {
        SoundAt sound;
        int oscillator;

        bool operator==(const OscillatorAt&) const = default;
    };
    std::optional<OscillatorAt> oscillatorHere() const;
    bool isStillOn(const std::optional<OscillatorAt>& oscillator) const;

    // The arp note at the cursor. While there is one, the pitches of the arpeggiator show its chord and not those
    // of the sound, and what somebody does to them goes only into the note. See Workspace::chosenArpNote().
    struct ArpNoteAt {
        Identity column;
        SlotPosition slot;
        bool isOfHeldKeys;

        bool operator==(const ArpNoteAt&) const = default;
    };
    std::optional<ArpNoteAt> arpNoteHere() const;
    juce::String arpNoteName() const; // Such as G-2. Empty while there is none.
    bool showsArpNote(const ControlInfo&) const;
    // An arp note that held keys make goes before the one at the cursor, here and in what is above. Nothing changes its
    // chord but the keys. See Workspace::heldArpNote().
    bool showsHeldKeys(const ControlInfo&) const;

    // What an input on one control began on.
    struct ControlAt {
        OscillatorAt oscillator;
        const ControlInfo* info = nullptr;      // Null for what is no control, such as the colour.
        std::optional<ArpNoteAt> arpNote{};     // Only for an arp pitch.
        std::optional<AutomationInput> note{}; // The one that the input goes into. See Workspace::noteFor().

        bool operator==(const ControlAt&) const = default;
    };
    std::optional<ControlAt> controlHere(const ControlInfo&) const;
    bool isStillOn(const std::optional<ControlAt>& control) const;
    int historySteps() const { return workspace.historySteps(); }

    // Instrument Track Lock Mode: each track has its own instrument, so nobody can add one or give one to a note.
    bool belongsToTrack() const { return editor.song().trackLock; }
    // The instruments of the song. The empty slot counts as one, until a song has all it can hold. In that mode, only
    // those of the tracks.
    int slotCount() const;
    int instrumentCount() const { return static_cast<int>(editor.song().instruments.size()); }
    juce::String nameOf(int slotNumber) const; // Empty for the empty slot. See shownName() about the others.
    void open(int slotNumber);
    void addCopy();
    // Call after every change to the song or the workspace. Undo can take the open instrument away. When it changes an
    // oscillator that is not open, that one opens. So does one that an automation note changes, when the note comes onto
    // the controls and changes none that is in view.
    void followSong();

    // Controls. In the empty slot they show their defaults and cannot be changed. While an oscillator is off they show
    // what it comes back with. Those that the automation note on the controls changes show what they are in it, and
    // what somebody does to them goes into it. While it is armed, that is so for all of them. Without a note, they show
    // what is heard while the song plays, and what somebody does to them goes into the song. See
    // Workspace::songOnControls().
    std::span<const ControlInfo> controls() const { return allControls; }
    double value(const ControlInfo&) const;
    double valueIn(int oscillator, const ControlInfo&) const;
    // All that the controls show of this oscillator, by id. Nothing in the empty slot.
    const ControlValues& settingsIn(int oscillator) const;
    WaveLook waveIn(int oscillator) const;
    juce::String nameOfWave(int oscillator) const;
    // False when a newer version of the app stored something that this one cannot use. It is kept as it is
    // until the person changes the control. The value is the default then, which is also what sounds.
    bool isReadable(const ControlInfo&) const;
    double presetValue(const ControlInfo&) const; // For a pitch of a note, which has no preset, its value.
    // Empty when this version of the app cannot read the value. A note can have a pitch that is further away than the
    // control goes. value() is the end of the control then, and this is the true number.
    juce::String text(const ControlInfo&) const;
    // Does nothing when nobody can read it as a value for this control.
    void setText(const ControlInfo&, const juce::String& typed);
    // A note also takes the value that the control has already. So a song can come back to it.
    // `before` is what it held before the first half of a double tap, if this is the second one.
    struct Setting;
    void set(const ControlInfo&, double value, const Setting* before = nullptr);
    // What the song holds for it, or the automation note that a change of it goes into.
    struct Setting {
        std::optional<ControlValue> value; // Nothing when it is at its default because nobody has changed it.
        std::optional<ControlValue> drawnWave = {}; // For the wave only. It can be there while another one plays.
        // Only for a switch that goes into a note, such as Length sync: what the note gives to the controls that the
        // switch shows and hides, by id. Another choice leaves those that count with it.
        ControlValues switched = {};

        bool operator==(const Setting&) const = default;
    };
    Setting setting(const ControlInfo&) const;
    // The number on the screen is what is heard now, and the song has another one.
    bool isOnlyHeard(const ControlInfo&) const;
    // While a hand is on this control: what is heard does not move it for as long as somebody keeps this.
    HeardControls::Token keepStill(const ControlInfo& info) { return workspace.keepStill(nameOf(info)); }
    bool isInNote(const ControlInfo&) const; // The one on the controls changes it.
    // Then the control has what the song has. False when it was not in there. A switch such as Length sync takes along
    // what does not count without it.
    bool takeOutOfNote(const ControlInfo&);
    // The same two for all controls of this oscillator.
    bool isOscillatorInNote(int oscillator) const;
    bool takeOscillatorOutOfNote(int oscillator);
    bool isNoteArmed() const { return workspace.isArmed(); }
    // An automation note can choose only the wave that the sound has drawn already. When a drawing would have to go into
    // one, says so and returns true.
    bool refusesDrawing();
    // The wave of a sound that may not be open any more. Nothing when the song has it no longer.
    std::optional<Setting> waveOf(const OscillatorAt&) const;
    void putWave(const OscillatorAt&, const Setting&); // An undo step of its own.
    void restoreWave(const OscillatorAt&, const Setting&, std::span<const size_t> strokes = {});

    // A turn of a control, for as long as somebody keeps it. All that goes into it is undone in one go, up to a note
    // that a key writes in between. Two fingers may turn two controls at the same time, and share one. Null in the
    // empty slot.
    class Turn;
    // Without a control it is a turn of something else that belongs to the instrument, such as its colour.
    std::shared_ptr<const Turn> beginTurn(bool byFinger, const ControlInfo* = nullptr);
    // False for good after any other change of the song, such as Undo, and while another sound or oscillator is open.
    // Notes that keys write do not end it.
    bool isOpen(const Turn&) const;
    // Makes the song hold exactly this, or the note that it goes into, which refuses another drawn wave than the one that
    // the sound has. Outside a turn that is an undo step of its own.
    void put(const ControlInfo&, const Setting&, const Turn* = nullptr);

    // Makes the control what it was before the turn, and ends the turn. `before` is its setting from then.
    void takeBack(const ControlInfo&, const Setting& before, const Turn&);

    // The colour of its number and of the borders of its notes. The number keeps it when another sound comes.
    juce::Colour colour() const;
    std::optional<juce::Colour> chosenColour() const; // Nothing while the number has its default.
    // Nothing brings back the default. Outside a turn it is an undo step of its own.
    void setColour(std::optional<juce::Colour>, const Turn* = nullptr);

    bool isShown(const ControlInfo&) const;
    // The controls that this one shows and hides, such as the two for Length.
    std::vector<const ControlInfo*> switchedBy(const ControlInfo&) const;
    // The choices of a list count from 0, and the place of one is also its value. Only the list of waves goes on after
    // the built-in ones: with the person's own by name, and then with the drawn one of the open oscillator when it is
    // none of them.
    int choicesNow(const ControlInfo&) const;
    double placeNow(const ControlInfo& info) const { return placeOf(info, value(info)); }
    std::optional<int> placeInPreset(const ControlInfo&) const;
    juce::String nameOfChoice(const ControlInfo&, int place) const;
    WaveLook lookOfWave(int place) const;
    // What the song holds once this is chosen instead of that. Other waves leave a drawn one in the sound, unless the
    // person keeps it in the list or has deleted it there.
    Setting settingAt(const ControlInfo&, double place, const Setting& before) const;

    // The person's own waves. A sound has a copy of its wave, so it stays when they change or go.
    const PresetList& waves() const { return allWaves; }
    std::optional<OwnPresetNumber> ownWaveHere() const; // That the open oscillator plays.
    // `toReplace` is the own wave with this name when the person agreed to lose it, or 0 for a new wave.
    Status saveWave(const DrawnWave&, OwnPresetNumber toReplace);
    Status deleteWave(OwnPresetNumber);

    // Not in the empty slot or while the oscillator is off, and not where it would change nothing, such as Width for
    // Hiss or the pitches of an arpeggiator that is off. The pitches of a note can always be changed.
    bool canChange(const ControlInfo&) const;
    bool isArpeggiatorOn() const;
    void setArpeggiator(bool); // Goes into an armed note, as with any control.
    // Arp is on and all its pitches are Off, so it changes nothing to hear. An arp note has pitches of its own.
    bool hasOnlyRootInArp() const;
    // Whether an automation note anywhere in the song sets one of them. Goes through all patterns.
    bool isArpPitchInNotes() const;
    bool isDrum() const;
    double msPerStep() const; // At the tempo of the song.
    void setDrum(bool);

    // Presets. An instrument belongs to the one that somebody last chose for it or saved it as, whatever that is called
    // by now. When that one is deleted, it belongs to none. A song does not say which it is. Until somebody chooses or
    // saves, this is then only the one that fits best: the preset with its name, for as long as there is one. When
    // several folders have that name, it is the one with the same settings, and otherwise the one that the song keeps.
    // Without that one too, it is none, and the instrument counts as changed.
    std::optional<PresetList::Entry> preset() const;
    // What the list calls that preset, because every button works on it. After Undo, or when the drive has refused a
    // new name, the instrument itself can be called something else. Its own name when it belongs to no preset.
    juce::String shownName() const;
    juce::String soundLabel() const;
    bool differsFromPreset() const;
    bool hasStartingSound() const; // The one of a new song. Nobody has chosen a sound yet.
    // Whether the instrument is this preset, and nobody has changed it since.
    bool hasAlready(const Instrument& preset, const SoundId& from) const;
    // Does nothing when the instrument has this sound already. Tells the person when a newer version made it.
    void load(const Instrument& preset, const SoundId& from = {});
    std::optional<PresetList::Entry> nextPreset(int direction) const;
    void loadNext(int direction);
    // The same with the sound of another instrument, as it is now. That one stays as it is.
    bool hasSoundOf(InstrumentNumber other) const;
    void loadFrom(InstrumentNumber other);
    // What became of save(). At least one of the two texts is empty, and both are when the person has heard already
    // that the drive has failed.
    struct SaveAnswer {
        juce::String whereItIs = {};
        juce::String whyNot = {};
        struct Sound {
            SoundFolder folder;
            std::string name;
            bool isFileGone = false; // The list still shows it.
        };
        std::optional<Sound> onlyWhenAsked = {}; // Only the person can say whether this one may go.
    };
    // Keeps the sound where it came from, without a question. One of Defaults, or that no folder has, becomes a new one
    // in the song. Any other goes over the one in the song or its file, but only when it is sure that the instrument
    // belongs to it, and while it is still the version that this instrument came from or was saved as. Another sound
    // can have the same name, and another instrument or program can have put something newer there. For an own one the
    // answer comes later.
    void save(const std::function<void(const SaveAnswer&)>& then);
    bool canSave() const;                               // Something has changed, or no list has this sound.
    juce::String suggestName(const SoundFolder&) const; // To save the sound in there.
    // Keeps the sound in this folder, or in the song. The instrument takes the new name. `toReplace` is the one with
    // that name in there, when the person has agreed to lose it, or nothing for a new sound. Refused when it is not so
    // any more.
    Status saveAs(const juce::String& name, const SoundFolder& = {SoundFolder::Kind::own},
                  const std::optional<SoundId>& toReplace = {});
    // For after saveAs(): says where the sound is as soon as it is kept there, which can take a moment. Never when the
    // drive fails, because the person hears that.
    void whenSaved(const std::function<void(const juce::String& whereItIs)>& then);
    // Renames the preset that this instrument belongs to, and the instrument with it. Not a built-in one.
    Status renamePreset(const juce::String& name);
    // Deletes the preset that this instrument belongs to. The song keeps the sound of each instrument.
    Status deletePreset();
    // Puts one of the person's own presets into another folder, and gives it another name if it should have one there.
    // The instrument takes the new name when it belongs to that preset.
    Status movePreset(OwnPresetNumber, const OwnPresetId& to);
    // One of the list, or that of an instrument as it is now.
    using AnySound = std::variant<SoundId, InstrumentNumber>;
    // Puts a copy into another folder, or into the song. All else stays as it is, so each instrument goes on belonging
    // to the sound that it had, or to none. The copy keeps its name if that is free there and would not give it an
    // instrument. Otherwise it gets a number, as one of Defaults always does. Returns that new name.
    Result<std::optional<std::string>> copySound(const AnySound&, const SoundFolder& to);
    Status renameFolder(const std::string& folder, const juce::String& newName);
    Status deleteFolder(const std::string& folder); // With all sounds in it. The song keeps those that it uses.

    PresetList& presets() { return allPresets; }
    const PresetList& presets() const { return allPresets; }

private:
    // One of the drawn waves in the list.
    struct DrawnChoice {
        std::string name;
        const std::vector<std::int16_t>* points; // Good until the song or the list changes.
        OwnPresetNumber number = 0;              // Of the person's own ones.

        bool isSameAs(const DrawnWave& wave) const { return isSameName(name, wave.name) && *points == wave.points; }
    };

    std::vector<DrawnChoice> drawnChoices() const;
    std::optional<int> placeOf(const DrawnWave&) const;
    double placeOf(const ControlInfo&, double stored) const;
    struct PitchOfNote {
        std::optional<int> semitones; // Nothing for one that is off.
    };
    std::optional<PitchOfNote> pitchOfNote(const ControlInfo&) const; // Nothing unless showsArpNote().
    bool canPlay(const ControlInfo&) const;
    const ControlValues& settingsWith(const ControlInfo&, const Instrument&, int oscillator) const;
    std::optional<double> storedValue(const ControlInfo&, const Instrument*) const;
    const Instrument* find(const SoundAt&) const;
    void changeOscillator(int oscillator, ControlValues, const Turn* = nullptr);
    void changeOscillator(const OscillatorAt&, ControlValues, const Turn* = nullptr);
    // What each oscillator of the open instrument has, without the settings of the whole sound.
    struct Seen {
        SoundAt sound;
        std::optional<AutomationNoteAt> note; // On the controls.
        std::array<ControlValues, mostOscillators> oscillators;
    };
    std::optional<Seen> seenNow() const;
    // What was said about the file of a sound when it was loaded.
    struct Told {
        SoundAt sound;
        juce::String message;
    };
    void openWhatChanged();
    void openWhatIsInNote();
    void followSolo();
    std::optional<PresetList::Entry> presetOf(const Instrument&) const;
    std::vector<PresetList::Entry> allNamedLike(const Instrument&) const;
    // Of an instrument that preset() finds nothing for, while nobody has said where it belongs. The title says that it
    // is this one, "(changed)".
    std::optional<PresetList::Entry> keptWithItsName() const;
    bool haveSameSettings(const Instrument&, const Instrument&) const;
    bool putSound(const Instrument&);
    Status checkCanBeSaved() const;
    static SaveAnswer onlyWhenAsked(const SaveAnswer::Sound&, const juce::String& why);
    Status saveOverInSong(const PresetList::Entry&);
    void saveOverOwn(const PresetList::Entry&, const std::function<void(const SaveAnswer&)>& then);
    Status saveInSong(const juce::String& name);
    Status saveInFolder(const juce::String& name, const std::string& folder);
    std::optional<PresetList::Entry> entryOf(const AnySound&) const;
    std::string nameOfCopy(const Instrument& copy, const PresetList::Entry& from, const SoundFolder& to) const;
    Status copyIntoFolder(const Instrument&, const std::string& folder);
    Status copyIntoSong(const Instrument&);
    Result<OwnPreset> ownPresetFrom(const Instrument&, const OwnPresetId&) const; // Under this name in this folder.
    SongSounds::Also checkOfSizeWith(const Instrument&) const; // Nothing when any song has room for this sound.
    void tellAboutFile(const SoundId& loaded);
    bool isDeleted(const SoundId&) const;
    // Which sound an instrument belongs to. Without `isSure` it is only the one that fitted best at some time.
    struct Origin {
        SoundId sound; // SoundId{} is one of Defaults, or none.
        bool isSure;
        // The song can name a single matching file without proving it is the one somebody chose.
        bool chosenHere = false;
        // What the file of the song says, while no sound is there that it can mean, or nobody can tell which one it
        // means. In the first case the instrument belongs to none. The file keeps it until somebody chooses something
        // for the instrument.
        std::optional<SoundOrigin> asRead{};
        bool canStillCome = false; // Until somebody changes the sounds here. One that comes after that is another one.
    };
    // By Instrument::sound and Instrument::origin. Undo brings back the second one, and a copy has another first one.
    using Link = std::pair<Identity, Identity>;
    static Link linkOf(const Instrument& instrument) { return {instrument.sound, instrument.origin}; }
    const Origin* originOf(const Instrument&) const; // Null when nobody has said anything about it yet.
    bool isSureOfOrigin() const;
    void remember(const SoundId&);
    void rememberPresetOf(const Instrument&);
    void rememberAllPresets();
    void rememberAsBest(const SoundId&);
    void takeOver(const Instrument& copied); // Where it belongs, and its versions.
    void lookAtInstruments();
    void lookAtOriginsIn(const Song&); // As its file gave them.
    std::vector<PresetList::Entry> ownNamed(const std::string&) const;
    Origin originFrom(const SoundOrigin& inFile, const Instrument&, const Song&) const;
    SoundOrigin originForFile(const Instrument&, const Song&) const;
    // Empty when the instrument has the settings of that state itself.
    std::string stateForFile(const Instrument&, const Instrument& kept) const;
    std::string stateForFile(const Instrument&, const std::string& state) const;
    std::string stateAsRead(const Instrument&, const std::string& state) const;
    SongState withOrigins(const SongState&) const; // For its file, with the names that the sounds have now.
    bool isSameVersion(const Instrument&, const Instrument&) const;
    bool isVersionOf(const Instrument&, const Instrument& kept) const;
    bool isVersionOfOpen(const Instrument& kept) const { return isVersionOf(*sound(), kept); }
    void knowAsVersion(const Instrument&, const Instrument& kept);
    // The sound that its file names, while it is still in the state in which the instrument knew it.
    void lookAtStateOf(const Instrument&, const SoundOrigin& inFile, const Song&);
    const Instrument* keptSound(const SoundId&, const Song&) const; // Null when nobody keeps it any more.
    bool mayWriteOver(const SoundId& kept) const; // Without a question.
    void addVersion(const Instrument&);
    // Gives the open instrument this name, and lets it belong to this sound of the list. Nothing stands for one that is
    // not in the list yet. Call it before the sound changes, and remember() after the command.
    Command nameCommand(const std::string&, const std::optional<SoundId>&) const;
    void takeName(const std::string&);
    const Instrument* shownSound() const;
    const Instrument* soundWithNote() const;
    ControlName nameOf(const ControlInfo& info) const { return nameOf(info, oscillator()); }
    ControlName nameOf(const ControlInfo&, int oscillator) const;
    bool goesIntoNote(const ControlInfo& info) const { return workspace.noteFor(nameOf(info)).has_value(); }
    void putIntoNote(const ControlInfo&, const Setting& wanted, HeldSlider);
    bool canCountAgain(const ControlInfo&, const ControlInfo& itsSwitch) const;
    bool countsWithoutNote(const ControlInfo&, const ControlInfo& itsSwitch) const;
    bool anyNoteSwitchesTo(const ControlInfo&, const ControlInfo& itsSwitch, bool onlyWithoutValue) const;

    Editor& editor;
    SongDesk& desk;
    Workspace& workspace;
    LiveEngine& engine;
    std::span<const ControlInfo> allControls;
    const SoundRules soundRules;
    PresetList& allPresets;
    const PresetList allWaves;
    std::map<Link, Origin> origins;
    // What each instrument came from or was saved as: how it was when this class first saw it, such as when its song
    // was opened or somebody chose the sound, and then each time that somebody saved it.
    std::map<Link, std::vector<Instrument>> versions;
    std::optional<Told> toldAbout; // While its sound is open, the message may stay.
    std::weak_ptr<const Turn> turnByFinger;
    std::optional<Seen> lastSeen; // By followSong(), or after a change that was made here.
    std::optional<OscillatorAt> chosenOscillator; // Of a sound that may not be open any more. Another one opens its first.
    std::optional<SoundAt> soloSound; // The one that Solo was switched on for.
    std::unique_ptr<InstrumentKnobs> midiKnobs;
    bool emptySlotIsOpen; // As the person left it, which tells it apart from an instrument that vanished.
};

} // namespace iconsequence
