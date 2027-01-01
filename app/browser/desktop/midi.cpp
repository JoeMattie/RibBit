#include "app.h"
#include "midi/MidiKeyboards.cpp"
#include "browser/Browser.h"

#include <map>

namespace {
class WebMidiInputs final : public iconsequence::MidiInputs {
    struct Port {
        juce::String name;
        Receive receive;
    };

    struct Input final : Connection {
        Input(WebMidiInputs& owner, int number) : inputs(owner), id(number) {}
        bool isAlive() const override { return inputs.ports.contains(id); }

        WebMidiInputs& inputs;
        int id;
    };

    std::vector<juce::MidiDeviceInfo> connected() const override
    {
        std::vector<juce::MidiDeviceInfo> devices;
        for (const auto& [id, port] : ports)
            devices.push_back({port.name, juce::String(id)});
        return devices;
    }

    std::unique_ptr<Connection> open(const juce::MidiDeviceInfo& info, Receive receive) override
    {
        const auto id = info.identifier.getIntValue();
        ports.at(id).receive = std::move(receive);
        return std::make_unique<Input>(*this, id);
    }

public:
    std::map<int, Port> ports;
};

WebMidiInputs& inputs()
{
    static auto* instance = [] {
        auto devices = std::make_unique<WebMidiInputs>();
        auto* result = devices.get();
        desktopModel().openMidi(std::move(devices));
        return result;
    }();
    return *instance;
}
} // namespace

extern "C" [[clang::export_name("midiConnect")]] void midiConnect(int id, const char* name)
{
    inputs().ports[id].name = juce::String::fromUTF8(name);
    inputs().onChange();
}

extern "C" [[clang::export_name("midiDisconnect")]] void midiDisconnect(int id)
{
    inputs().ports.erase(id);
    inputs().onChange();
}

extern "C" [[clang::export_name("midiMessage")]] void midiMessage(int id, int status, int key, int value, double ageMs)
{
    auto& ports = inputs().ports;
    const auto port = ports.find(id);
    if (port != ports.end() && port->second.receive) {
        const auto time = (juce::Time::getMillisecondCounterHiRes() - ageMs) * 0.001;
        port->second.receive(juce::MidiMessage(status, key, value, time));
    }
}
