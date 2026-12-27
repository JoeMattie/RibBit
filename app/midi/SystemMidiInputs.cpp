#include "MidiInputs.h"

namespace iconsequence {

namespace {

class SystemConnection final : public MidiInputs::Connection,
                               private juce::MidiInputCallback,
                               private juce::ump::DisconnectionListener {
public:
    SystemConnection(const juce::MidiDeviceInfo& info, MidiInputs::Receive receiver, std::function<void()> whenGone)
        : receive(std::move(receiver)),
          onGone(std::move(whenGone)),
          input(juce::MidiInput::openDevice(info.identifier, this))
    {
        if (input == nullptr)
            return;
        input->addDisconnectionListener(*this);
        input->start();
    }
    ~SystemConnection() override
    {
        if (input != nullptr)
            input->removeDisconnectionListener(*this);
    }

    bool isOpen() const { return input != nullptr; }
    bool isAlive() const override { return !hasGone; }

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override { receive(message); }
    void disconnected() override
    {
        hasGone = true;
        onGone();
    }

    MidiInputs::Receive receive;
    std::function<void()> onGone;
    bool hasGone = false;
    std::unique_ptr<juce::MidiInput> input; // Goes first, and waits for a message that is just coming.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SystemConnection)
};

class SystemMidiInputs final : public MidiInputs {
public:
    std::vector<juce::MidiDeviceInfo> connected() const override
    {
        const auto devices = juce::MidiInput::getAvailableDevices();
        return {devices.begin(), devices.end()};
    }

    std::unique_ptr<Connection> open(const juce::MidiDeviceInfo& info, Receive receive) override
    {
        auto connection = std::make_unique<SystemConnection>(info, std::move(receive), [this] { tellOfChange(); });
        return connection->isOpen() ? std::move(connection) : nullptr;
    }

private:
    void tellOfChange()
    {
        if (onChange)
            onChange();
    }

    // Windows is half a second late with this. A keyboard that comes back within that time is not in here at all, and
    // only its connection knows that it was away.
    juce::MidiDeviceListConnection changes = juce::MidiDeviceListConnection::make([this] { tellOfChange(); });
};

} // namespace

std::unique_ptr<MidiInputs> midiInputsOfSystem()
{
    return std::make_unique<SystemMidiInputs>();
}

} // namespace iconsequence
