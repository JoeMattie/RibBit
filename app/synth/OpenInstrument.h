#pragma once

#include "PresetList.h"

namespace iconsequence {

struct AppContext;

// Which of the five pitches of the arpeggiator this control is, counted from 0.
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

    InstrumentNumber number() const;
    const Instrument* sound() const; // Null in the empty slot.
    bool isEmptySlot() const { return sound() == nullptr; }

    // The instrument and the sound that an input began on, and whether it goes into an armed automation note. See
    // Workspace::armings().
    struct SoundAt {
        InstrumentNumber number;
        Identity sound;
        int armings;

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

    // The arp note at the cursor. While there is one, the five pitches of the arpeggiator show its chord and not those
    // of the sound, and what somebody does to them goes only into the note. See Workspace::chosenArpNote().
    struct ArpNoteAt {
        Identity column;
        SlotPosition slot;

        bool operator==(const ArpNoteAt&) const = default;
    };
    std::optional<ArpNoteAt> arpNoteHere() const;
    juce::String arpNoteName() const; // Such as G-2. Empty while there is none.
    bool showsArpNote(const ControlInfo&) const;

    // What an input on one control began on.
    struct ControlAt {
        OscillatorAt oscillator;
        bool isArpPitch = false;
        std::optional<ArpNoteAt> arpNote{}; // Only for an arp pitch.
    };
    std::optional<ControlAt> controlHere(const ControlInfo&) const;
    bool isStillOn(const std::optional<ControlAt>& control) const;

    // Instrument Track Lock Mode: each track has its own instrument, so nobody can add one or give one to a note.
    bool belongsToTrack() const { return editor.song().trackLock; }
    // The instruments of the song. The empty slot counts as one, until a song has all it can hold. In that mode, only
    // those of the tracks.
    int slotCount() const;
    juce::String nameOf(int slotNumber) const; // Empty for the empty slot. See shownName() about the others.
    void open(int slotNumber);
    void addCopy();
    // Call after every change to the song or the workspace. Undo can take the open instrument away. When it changes an
    // oscillator that is not open, that one opens.
    void followSong();

    // Controls. In the empty slot they show their defaults and cannot be changed. While an oscillator is off they show
    // what it comes back with. While an automation note is armed, they show what they are in it, and what somebody does to
    // them goes into it. See Workspace::setArmed().
    std::span<const ControlInfo> controls() const { return allControls; }
    double value(const ControlInfo&) const;
    double valueIn(int oscillator, const ControlInfo&) const;
    // False when a newer version of the app stored something that this one cannot use. It is kept as it is
    // until the person changes the control. The value is the default then, which is also what sounds.
    bool isReadable(const ControlInfo&) const;
    double presetValue(const ControlInfo&) const; // For a pitch of a note, which has no preset, its value.
    // Empty when this version of the app cannot read the value. A note can have a pitch that is further away than the
    // control goes. value() is the end of the control then, and this is the true number.
    juce::String text(const ControlInfo&) const;
    // Does nothing when nobody can read it as a value for this control.
    void setText(const ControlInfo&, const juce::String& typed);
    // An armed note also takes the value that the control has already. So a song can come back to it.
    void set(const ControlInfo&, double value);
    // What the song holds for it. Nothing when it is at its default because nobody has changed it. While an automation
    // note is armed, what that holds, and nothing when it leaves the control alone.
    std::optional<ControlValue> setting(const ControlInfo&) const;
    bool isInNote(const ControlInfo&) const;
    bool isNoteArmed() const { return workspace.isArmed(); }

    // A turn of a control, for as long as somebody keeps it. All that goes into it is undone in one go, up to a note
    // that a key writes in between. Two fingers may turn two controls at the same time, and share one. Null in the
    // empty slot.
    class Turn;
    // Without a control it is a turn of something else that belongs to the instrument, such as its colour.
    std::shared_ptr<const Turn> beginTurn(bool byFinger, const ControlInfo* = nullptr);
    // False for good after any other change of the song, such as Undo, and while another sound or oscillator is open.
    // Notes that keys write do not end it.
    bool isOpen(const Turn&) const;
    // Makes the song hold exactly this, or the armed note. Outside a turn that is an undo step of its own.
    void put(const ControlInfo&, const std::optional<ControlValue>& setting, const Turn* = nullptr);

    // Makes the control what it was before the turn, and ends the turn. `before` is its setting from then.
    void takeBack(const ControlInfo&, const std::optional<ControlValue>& before, const Turn&);

    // The colour of its number and of the borders of its notes. The number keeps it when another sound comes.
    juce::Colour colour() const;
    std::optional<juce::Colour> chosenColour() const; // Nothing while the number has its default.
    // Nothing brings back the default. Outside a turn it is an undo step of its own.
    void setColour(std::optional<juce::Colour>, const Turn* = nullptr);

    bool isShown(const ControlInfo&) const;
    // Not in the empty slot or while the oscillator is off, and not where it would change nothing, such as Width for
    // Hiss or the pitches of an arpeggiator that is off. The pitches of a note can always be changed.
    bool canChange(const ControlInfo&) const;
    bool isArpeggiatorOn() const;
    void setArpeggiator(bool); // Goes into an armed note, as with any control.
    bool isDrum() const;
    double msPerStep() const; // At the tempo of the song.
    void setDrum(bool);

    // Presets. An instrument belongs to the one it came from, whatever that is called by now. A song does not say
    // which that is. Then it is the preset with its name, for as long as there is one. When several folders have that
    // name, it is the one with the same settings, and without one the instrument belongs to none and counts as changed.
    std::optional<PresetList::Entry> preset() const;
    // What the list calls that preset, because every button works on it. After Undo, or when the drive has refused a
    // new name, the instrument itself can be called something else. Its own name when it belongs to no preset.
    juce::String shownName() const;
    bool differsFromPreset() const;
    // Whether the instrument is this preset from this folder, and nobody has changed it since.
    bool hasAlready(const Instrument& preset, const std::string& folder) const;
    // Does nothing when the instrument has this sound already. Tells the person when a newer version made it.
    void load(const Instrument& preset, const std::string& folder = {});
    void loadNext(int direction);
    // Keeps the sound as the person's own preset. The instrument takes the new name. `seen` are the own sounds with
    // that name when the person agreed to replace one, or none for a new sound. Refused when it is not so any more,
    // or when several folders have that name and the instrument belongs to none of them.
    Status saveAs(const juce::String& name, const std::vector<OwnPresetNumber>& seen = {});
    // Renames the person's own preset that this instrument belongs to, and the instrument with it.
    Status renamePreset(const juce::String& name);
    // Deletes the person's own preset that this instrument belongs to. The song keeps the sound.
    Status deletePreset();

    PresetList& presets() { return allPresets; }
    const PresetList& presets() const { return allPresets; }

private:
    struct PitchOfNote {
        std::optional<int> semitones; // Nothing for one that is off.
    };
    std::optional<PitchOfNote> pitchOfNote(const ControlInfo&) const; // Nothing unless showsArpNote().
    bool canPlay(const ControlInfo&) const;
    const ControlValues& settingsWith(const ControlInfo&, const Instrument&, int oscillator) const;
    std::optional<double> storedValue(const ControlInfo&, const Instrument*) const;
    void changeOscillator(int oscillator, ControlValues, const Turn* = nullptr);
    // What each oscillator of the open instrument has, without the settings of the whole sound.
    struct Seen {
        SoundAt sound;
        std::array<ControlValues, mostOscillators> oscillators;
    };
    std::optional<Seen> seenNow() const;
    void openWhatChanged();
    std::optional<PresetList::Entry> presetOf(const Instrument&) const;
    bool haveSameSettings(const Instrument&, const Instrument&) const;
    void tellIfNewer(const Instrument& loaded, const std::string& folder);
    bool isDeleted(OwnPresetNumber) const;
    void remember(OwnPresetNumber);
    void rememberPresetOf(const Instrument&);
    void rememberAllPresets();
    void giveName(const std::string&, OwnPresetNumber);
    std::optional<PresetList::Entry> soundToReplace(const std::string& name) const;
    const Instrument* shownSound() const;
    ControlName nameOf(const ControlInfo&) const;
    int instrumentCount() const { return static_cast<int>(editor.song().instruments.size()); }

    const Editor& editor;
    Workspace& workspace;
    std::span<const ControlInfo> allControls;
    PresetList& allPresets;
    // Which of the person's sounds those in the song came from, as far as this class knows it, or 0 for the built-in
    // ones. The name is part of the key, because undo can bring back the one before SAVE AS.
    std::map<std::pair<Identity, std::string>, OwnPresetNumber> cameFrom;
    std::optional<SoundAt> toldIsNewer; // While it is open, the message about it may stay.
    std::weak_ptr<const Turn> turnByFinger;
    std::optional<Seen> lastSeen; // By followSong(), or after a change that was made here.
    std::optional<OscillatorAt> chosenOscillator; // Of a sound that may not be open any more. Another one opens its first.
    bool emptySlotIsOpen; // As the person left it, which tells it apart from an instrument that vanished.
};

} // namespace iconsequence
