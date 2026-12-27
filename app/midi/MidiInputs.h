#pragma once

#include <functional>
#include <memory>
#include <vector>

namespace iconsequence {

/// The MIDI keyboards that are connected to the computer. The app takes those of the system. Tests bring their own, so
/// that they never touch a real one.
class MidiInputs {
public:
    /// A keyboard that is open, until this is deleted.
    class Connection {
    public:
        virtual ~Connection() = default;
        /// False from the moment that the system has taken it away, also when it is connected again by now.
        virtual bool isAlive() const = 0;
    };

    /// Called on a thread of the system, and never again once the connection is deleted.
    using Receive = std::function<void(const juce::MidiMessage&)>;

    virtual ~MidiInputs() = default;

    virtual std::vector<juce::MidiDeviceInfo> connected() const = 0;
    /// Null when it cannot be opened. The system does not say why.
    virtual std::unique_ptr<Connection> open(const juce::MidiDeviceInfo&, Receive) = 0;

    /// Called on the screen's thread when a keyboard has come or gone. Do not delete a connection in here.
    std::function<void()> onChange;
};

/// Do not use this in a test on a computer that belongs to somebody.
std::unique_ptr<MidiInputs> midiInputsOfSystem();

} // namespace iconsequence
