#include "synth/instruments/Waveforms.h"

#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace iconsequence {

namespace {

std::vector<Harmonic> harmonicsOf(Waveform waveform)
{
    if (waveform == Waveform::sine)
        return {{.sine = 1}};
    std::vector<Harmonic> square(WaveTable::mostHarmonics);
    for (std::size_t index = 0; index < square.size(); index += 2)
        square[index].sine = 1 / static_cast<double>(index + 1);
    return square;
}

} // namespace

const WaveTable& waveTable(Waveform waveform)
{
    struct Entry {
        std::once_flag built;
        std::unique_ptr<const WaveTable> table;
    };
    static std::array<Entry, static_cast<std::size_t>(Waveform::count)> entries;

    Entry& entry = entries.at(static_cast<std::size_t>(waveform));
    std::call_once(entry.built, [&] { entry.table = std::make_unique<const WaveTable>(harmonicsOf(waveform)); });
    return *entry.table;
}

} // namespace iconsequence
