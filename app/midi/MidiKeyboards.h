#pragma once

#include "MidiInputs.h"

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>

namespace iconsequence {

/// Which MIDI keyboards there are, for Sound settings. Each is in one of the lists, by its name.
struct KeyboardNames {
    juce::StringArray open;    ///< RibBit hears them.
    juce::StringArray refused; ///< RibBit could not open them.
    juce::StringArray lost;    ///< They were in one of the other lists until they were unplugged or switched off.
    juce::String advice;       ///< What to know when one is missing. Empty when none is.

    friend bool operator==(const KeyboardNames&, const KeyboardNames&) = default;
};

/// Keeps the MIDI keyboards open and brings what they send to the screen's thread, in the order in which it came.
///
/// Nothing is left out on the way. Every listener gets every message, and decides what to do with it.
class MidiKeyboards final : private juce::AsyncUpdater {
public:
    MidiKeyboards() = default;
    ~MidiKeyboards() override;

    /// Opens every keyboard that is connected now. This can take a while.
    void open(std::unique_ptr<MidiInputs>);

    /// Says which keyboards could not be opened. Empty when there are none.
    juce::String problem() const;
    /// One line about what came last, for Sound settings. Empty while there is no keyboard.
    juce::String status() const;
    KeyboardNames names() const;
    /// Whether there is a keyboard that RibBit has opened.
    bool hasKeyboards() const { return !keyboards.empty(); }

    /// For tests, whose clock can stand beyond the wrap of the 32-bit millisecond counter.
    std::function<double()> clock = [] { return juce::Time::getMillisecondCounterHiRes() * 0.001; };

    class Listener {
    public:
        virtual ~Listener() = default;
        /// Each keyboard has a number of its own. One that is unplugged and comes back gets a new one.
        /// `age` is how long ago the message came, which matters when the screen was busy.
        virtual void midiCame(int keyboard, const juce::MidiMessage&, std::chrono::microseconds age) = 0;
        /// It is unplugged. Nothing more comes from it, so nobody will say that its keys went up.
        virtual void midiKeyboardGone(int keyboard) = 0;
        /// names() may have changed. A keyboard has been opened or has gone, so there may be keyboards now or none.
        virtual void midiKeyboardsChanged() {}
    };
    void addListener(Listener* listener) { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    struct Keyboard {
        int number;
        juce::MidiDeviceInfo info;
        std::unique_ptr<MidiInputs::Connection> connection;
    };
    struct Event {
        int keyboard;
        juce::MidiMessage message;
    };

    void receive(int keyboard, const juce::MidiMessage&);
    void handleAsyncUpdate() override;
    void closeThoseThatWent();
    const Keyboard* find(int number) const;

    std::unique_ptr<MidiInputs> inputs;
    std::mutex mutex;
    std::vector<Event> waiting; // The threads of the system add to it.
    std::vector<Keyboard> keyboards;
    std::vector<juce::MidiDeviceInfo> refused;
    std::vector<juce::MidiDeviceInfo> lost;
    int lastNumber = 0;
    bool mayHaveGone = false;
    std::optional<Event> last; // That is worth a line.
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiKeyboards)
};

/// Says that RibBit cannot use these, whose names stand in one text.
juce::String cannotUse(const juce::String& names, int count);

/// What a message says, with all its numbers, such as "knob 74, value 53 (channel 12)".
juce::String wordsFor(const juce::MidiMessage&);

} // namespace iconsequence
