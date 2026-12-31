#pragma once

#include "../midi/MidiKeyboards.h"
#include "ControlTurn.h"

namespace iconsequence {

class InstrumentKnobs final : private MidiKeyboards::Listener, private juce::Timer {
public:
    InstrumentKnobs(AppContext&, OpenInstrument&);
    ~InstrumentKnobs() override;

    bool available() const;
    bool choosing() const { return choice.has_value(); }
    void begin();
    void done();
    void select(const ControlInfo&);
    bool selected(const ControlInfo& info) const { return choice && choice->slider == &info; }
    void takeOff();
    bool canTakeOff() const;
    juce::String hint() const;
    juce::String label(const ControlInfo&) const;
    juce::String source(const ControlInfo&) const;
    std::optional<float> waiting(const ControlInfo&) const;
    std::function<void()> onChange = [] {};
    std::function<void()> onPosition = [] {};

private:
    struct Knob {
        juce::String name;
        int channel;
        int number;
        bool operator==(const Knob&) const = default;
        juce::String key() const;
    };
    struct Choice {
        const ControlInfo* slider = nullptr;
        std::optional<Knob> candidate = std::nullopt;
        int last = -1;
        int beforeLast = -1;
    };
    struct Tie {
        Knob knob;
        Control slider;
        int keyboard = 0;
        int previous = -1;
        WaitingKeys::Time when{};
        const ControlInfo* target = nullptr;
        std::optional<double> movingFrom = std::nullopt;
        std::unique_ptr<ControlTurn> turn = nullptr;

        void release()
        {
            movingFrom.reset();
            turn.reset();
            previous = -1;
        }
    };

    void midiCame(int, const juce::MidiMessage&, std::chrono::microseconds) override;
    void midiKeyboardGone(int) override;
    void midiKeyboardsChanged() override;
    bool blocked() const;
    void timerCallback() override;
    void advance(Tie&);
    void learn(const Knob&, int value);
    void move(Tie&, int keyboard, int value, WaitingKeys::Time);
    const Tie* tieFor(const ControlInfo&) const;

    AppContext& context;
    OpenInstrument& instrument;
    std::optional<Choice> choice;
    std::vector<Tie> ties;
};

} // namespace iconsequence
