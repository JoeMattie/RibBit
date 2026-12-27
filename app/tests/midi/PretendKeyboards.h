#pragma once

#include "../Messages.h"
#include "midi/MidiKeyboards.h"

#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace iconsequence::test {

/// MIDI keyboards that exist only in the test, so that nothing plays into another program. They send from a thread of
/// their own, as real ones do.
class PretendKeyboards {
public:
    /// Before inputs() are opened, and also after that.
    void plugIn(const juce::String& name) { plugInAs(name, {}); }
    void plugInWhileInUse(const juce::String& name) { plugInAs(name, {.isInUse = true}); }
    /// Another program takes it or lets go of it. The system does not say so.
    void useElsewhere(const juce::String& name, bool isInUse) { state->keyboards.at(name).isInUse = isInUse; }

    std::unique_ptr<MidiInputs> inputs() { return std::make_unique<Inputs>(state); }

    /// Returns when the message is on its way, but nobody has read it yet.
    void sendOnly(const juce::String& name, const juce::MidiMessage& message)
    {
        std::thread([&] { state->send(name, message); }).join();
    }
    void send(const juce::String& name, const juce::MidiMessage& message)
    {
        sendOnly(name, message);
        deliverMessages();
    }

    void unplug(const juce::String& name)
    {
        state->keyboards.at(name).isConnected = false;
        state->tellOfChange();
        deliverMessages();
    }
    /// This message comes just while the app closes the keyboard.
    void sendWhenClosed(const juce::String& name, const juce::MidiMessage& message)
    {
        state->keyboards.at(name).last = message;
    }
    /// The cable is out so shortly that the system never says that the keyboard was gone.
    void unplugAndPlugIn(const juce::String& name)
    {
        state->keyboards.at(name).isAlive = false;
        state->tellOfChange();
        deliverMessages();
    }
    bool isOpen(const juce::String& name) const
    {
        const std::scoped_lock lock{state->mutex};
        return state->keyboards.at(name).receive != nullptr;
    }

private:
    struct Keyboard {
        bool isInUse = false; // By another program.
        bool isConnected = true;
        bool isAlive = true;
        std::optional<juce::MidiMessage> last; // When it is closed.
        MidiInputs::Receive receive;
    };

    struct State {
        void send(const juce::String& name, const juce::MidiMessage& message)
        {
            const std::scoped_lock lock{mutex};
            if (const auto& receive = keyboards.at(name).receive)
                receive(message);
        }
        void tellOfChange() const
        {
            if (inputs != nullptr && inputs->onChange)
                inputs->onChange();
        }

        std::mutex mutex; // Closing waits for a message that is just coming, as in the system.
        std::map<juce::String, Keyboard> keyboards;
        const MidiInputs* inputs = nullptr;
    };

    class OpenKeyboard final : public MidiInputs::Connection {
    public:
        OpenKeyboard(std::shared_ptr<State> shared, juce::String nameOfKeyboard)
            : state(std::move(shared)), name(std::move(nameOfKeyboard))
        {
        }
        ~OpenKeyboard() override
        {
            const std::scoped_lock lock{state->mutex};
            auto& keyboard = state->keyboards.at(name);
            if (keyboard.last)
                keyboard.receive(*keyboard.last);
            keyboard.receive = nullptr;
        }
        bool isAlive() const override { return state->keyboards.at(name).isAlive; }

    private:
        std::shared_ptr<State> state;
        juce::String name;
    };

    class Inputs final : public MidiInputs {
    public:
        explicit Inputs(std::shared_ptr<State> shared) : state(std::move(shared)) { state->inputs = this; }
        ~Inputs() override { state->inputs = nullptr; }

        std::vector<juce::MidiDeviceInfo> connected() const override
        {
            std::vector<juce::MidiDeviceInfo> found;
            for (const auto& [name, keyboard] : state->keyboards)
                if (keyboard.isConnected)
                    found.push_back({name, "id of " + name});
            return found;
        }
        std::unique_ptr<Connection> open(const juce::MidiDeviceInfo& info, Receive receive) override
        {
            auto& keyboard = state->keyboards.at(info.name);
            if (keyboard.isInUse)
                return nullptr;
            const std::scoped_lock lock{state->mutex};
            keyboard.isAlive = true;
            keyboard.receive = std::move(receive);
            return std::make_unique<OpenKeyboard>(state, info.name);
        }

    private:
        std::shared_ptr<State> state;
    };

    void plugInAs(const juce::String& name, const Keyboard& keyboard)
    {
        state->keyboards[name] = keyboard;
        if (state->inputs == nullptr)
            return;
        state->tellOfChange();
        deliverMessages();
    }

    std::shared_ptr<State> state = std::make_shared<State>();
};

/// A key goes down, on channel 1. The velocity can be 0, and then MIDI means that the key goes up.
inline juce::MidiMessage keyDown(int number, int velocity = 100, int channel = 1)
{
    return juce::MidiMessage::noteOn(channel, number, static_cast<juce::uint8>(velocity));
}
inline juce::MidiMessage keyUp(int number, int channel = 1)
{
    return juce::MidiMessage::noteOff(channel, number);
}

} // namespace iconsequence::test
