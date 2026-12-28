#pragma once

#include "OpenInstrument.h"
#include "WaveStroke.h"

namespace iconsequence {

struct AppContext;

// Drawing a wave of one's own for the open oscillator, from Draw new until Save or Cancel. It draws nothing on the
// screen.
//
// Each stroke changes the song and is a step of Undo, so one hears it like any other wave. It has no name until it is
// saved. Then the whole drawing is a single step. Cancel brings back the wave from before.
class WaveDrawing {
public:
    WaveDrawing(AppContext&, OpenInstrument&);

    std::function<void()> onBeginOrEnd = [] {};

    bool canBegin() const;
    void begin();
    bool isOn() const { return begun && !isCovered; }
    // While a selected automation note shows its own wave instead. The drawing goes on after that.
    bool isWaiting() const { return begun && isCovered; }
    bool hasBegun() const { return begun.has_value(); }
    // Whether the oscillator plays a wave that was drawn since then.
    bool hasWave() const;
    // Whether the stroke made a wave. A flat one leaves everything as it is.
    bool add(const WaveStroke&);
    // Keeps the wave in the person's list and in the sound. `toReplace` is the own wave with this name that the person
    // agreed to lose, or 0. When it is refused, the drawing goes on.
    Status save(const juce::String& name, OwnPresetNumber toReplace);
    void cancel();
    // Call after every change to the song or the open instrument. Whoever leaves the oscillator has not saved.
    void followSong();

    // A name that no drawn wave has in the song or in the list, such as "Mine 1".
    juce::String suggestName() const;

private:
    struct Begun {
        OpenInstrument::OscillatorAt place;
        OpenInstrument::Setting before;
        HeardControls::Token hand;             // So that the display shows what is drawn, whatever automation plays.
        std::vector<std::size_t> strokes = {}; // The numbers of their steps in the history.
    };

    static bool isDrawing(const OpenInstrument::Setting&, const Begun&);
    void takeBackStrokes(const Begun&);

    const Editor& editor;
    Workspace& workspace;
    OpenInstrument& instrument;
    std::optional<Begun> begun;
    bool isCovered = false; // By the wave of an automation note.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveDrawing)
};

} // namespace iconsequence
