// STUB: addInstrument and setInstrumentControl work. The rest answer "not built yet".

#include "core/edit/InstrumentCommands.h"

#include <utility>

namespace iconsequence {

namespace {

Status notBuiltYet(const Song&)
{
    return Error{ErrorKind::notBuiltYet, "This change to the instrument is not built yet."};
}

} // namespace

Command addInstrument(Instrument instrument)
{
    return {"Add instrument", std::nullopt, [instrument = std::move(instrument)](Song& song) -> Status {
                song.instruments.push_back(instrument);
                return Done{};
            }};
}

Command replaceInstrument(InstrumentNumber, Instrument)
{
    return {"Change instrument", std::nullopt, notBuiltYet};
}

Command renameInstrument(InstrumentNumber, std::string)
{
    return {"Rename instrument", std::nullopt, notBuiltYet};
}

Command setInstrumentControl(InstrumentNumber number, std::string control, double value)
{
    return {"Instrument setting", std::nullopt, [number, control = std::move(control), value](Song& song) -> Status {
                if (!song.findInstrument(number))
                    return Error{ErrorKind::refused, "There is no such instrument."};
                song.instruments.at(number.value() - 1).controls[control] = value;
                return Done{};
            }};
}

} // namespace iconsequence
