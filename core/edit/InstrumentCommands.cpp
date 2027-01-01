#include "core/edit/InstrumentCommands.h"

#include "core/edit/Refused.h"

#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

Command changeInstrument(std::string label, InstrumentNumber number, std::function<void(Instrument&)> change)
{
    return {std::move(label), std::nullopt, [number, change = std::move(change)](Song& song) -> Status {
                if (!song.findInstrument(number))
                    return refused("There is no such instrument.");
                change(song.instruments.at(number.value() - 1));
                return Done{};
            }};
}

} // namespace

Command addInstrument(Instrument instrument)
{
    return {"Add instrument", std::nullopt, [added = std::move(instrument)](Song& song) -> Status {
                song.instruments.push_back(added);
                song.instruments.back().sound = Identity(); // It may be a copy of one that the song has.
                song.instruments.back().colour.reset();
                return Done{};
            }};
}

Command replaceInstrument(InstrumentNumber number, Instrument instrument)
{
    return changeInstrument("Change instrument", number,
        [replacement = std::move(instrument)](Instrument& current) {
            const auto colour = current.colour;
            current = replacement;
            current.colour = colour;
            current.sound = Identity();
        });
}

Command removeInstrument(InstrumentNumber number)
{
    return {"Remove instrument", std::nullopt, [number](Song& song) -> Status {
                if (!song.findInstrument(number))
                    return refused("There is no such instrument.");
                if (static_cast<std::size_t>(number.value()) != song.instruments.size())
                    return refused("Only the last instrument can be removed, so that the others keep their numbers.");
                song.instruments.pop_back();
                return Done{};
            }};
}

Command assignPad(PadNumber pad, InstrumentNumber number)
{
    return {"Assign pad", std::nullopt, [pad, number](Song& song) -> Status {
                if (song.trackLock)
                    return refused("Turn off Track Lock to assign a pad.");
                if (!song.findInstrument(number))
                    return refused("There is no such instrument.");
                song.pads.set(pad, number);
                return Done{};
            }};
}

Command renameInstrument(InstrumentNumber number, std::string name)
{
    return changeInstrument("Rename instrument", number,
        [newName = std::move(name)](Instrument& instrument) { instrument.name = newName; });
}

Command setInstrumentColour(InstrumentNumber number, std::optional<OwnColour> colour)
{
    return changeInstrument("Instrument colour", number,
        [colour](Instrument& instrument) { instrument.colour = colour; });
}

Command setInstrumentDrum(InstrumentNumber number, bool isDrum)
{
    return changeInstrument("Drum mark", number, [isDrum](Instrument& instrument) { instrument.isDrum = isDrum; });
}

Command setInstrumentControl(InstrumentNumber number, std::string control, ControlValue value)
{
    return changeInstrument("Instrument setting", number,
        [id = std::move(control), newValue = std::move(value)](
            Instrument& instrument) { instrument.controls[id] = newValue; });
}

Command setInstrumentControl(InstrumentNumber number, std::string control, double value)
{
    return setInstrumentControl(number, std::move(control), ControlValue{value});
}

Command setOscillator(InstrumentNumber number, std::size_t oscillator, ControlValues settings)
{
    return changeInstrument("Instrument setting", number,
        [oscillator, newSettings = std::move(settings)](Instrument& instrument) {
            (oscillator == 0 ? instrument.controls : instrument.otherOscillators.at(oscillator - 1)) = newSettings;
        });
}

Command setOscillatorControl(InstrumentNumber number, int oscillator, std::string control, ControlValue value)
{
    return {"Instrument setting", std::nullopt,
        [number, index = static_cast<std::size_t>(oscillator) - 2, id = std::move(control),
            newValue = std::move(value)](Song& song) -> Status {
            if (!song.findInstrument(number))
                return refused("There is no such instrument.");
            ControlValues& settings = song.instruments.at(number.value() - 1).otherOscillators.at(index);
            if (settings.empty())
                return refused("This oscillator was never on.");
            settings[id] = newValue;
            return Done{};
        }};
}

} // namespace iconsequence
