#include "synth/engine/Synth.h"

#include <algorithm>

namespace iconsequence {

Synth::Synth(double sampleRate)
{
    for (int number = 0; number < trackCount; ++number)
        tracks[number].prepare(sampleRate, number);
}

void Synth::render(std::span<const NoteEvent> events,
    std::span<const InstrumentSound> instruments,
    double framesPerStep,
    const TrackBlocks& out)
{
    for (const StereoBlock& block : out)
        block.clear();

    int rendered = 0;
    const auto renderUntil = [&](int end) {
        if (end > rendered)
            for (std::size_t track = 0; track < tracks.size(); ++track)
                tracks[track].addTo(out[track].part(rendered, end - rendered), instruments, framesPerStep);
        rendered = end;
    };
    for (const NoteEvent& event : events) {
        renderUntil(event.frame);
        TrackVoices& track = tracks[event.track];
        if (const auto* start = std::get_if<NoteStart>(&event.action))
            track.start(*start, instruments);
        else if (std::holds_alternative<NoteRelease>(event.action))
            track.release();
        else if (std::get<NoteCut>(event.action).sparesHeldNote)
            track.cutOffFading();
        else
            track.cutOff();
    }
    renderUntil(out[0].frames());
}

bool Synth::isSilent() const
{
    return std::ranges::all_of(tracks, &TrackVoices::isSilent);
}

} // namespace iconsequence
