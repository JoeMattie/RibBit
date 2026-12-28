#include "synth/engine/Synth.h"

#include <algorithm>

namespace iconsequence {

Synth::Synth(double sampleRate) : tracks(trackCount), previews(trackCount)
{
    for (int number = 0; number < trackCount; ++number) {
        tracks[number].prepare(sampleRate, number);
        previews[number].prepare(sampleRate, number);
    }
}

void Synth::render(std::span<const NoteEvent> events,
    std::span<const InstrumentSound> instruments,
    double framesPerStep,
    const TrackBlocks& out,
    const TrackBlocks& earlier)
{
    for (const TrackBlocks* blocks : {&out, &earlier})
        for (const StereoBlock& block : *blocks)
            block.clear();

    int rendered = 0;
    const auto renderUntil = [&](int end) {
        const int frames = end - rendered;
        for (std::size_t track = 0; frames > 0 && track < tracks.size(); ++track) {
            for (TrackVoices* voices : {&tracks[track], &previews[track]}) {
                voices->addTo(out[track].part(rendered, frames), instruments, framesPerStep, solo);
                voices->addEarlierSongTo(earlier[track].part(rendered, frames));
            }
        }
        rendered = end;
    };
    for (const NoteEvent& event : events) {
        renderUntil(event.frame);
        TrackVoices& track = event.layer == Layer::preview ? previews[event.track] : tracks[event.track];
        if (const auto* start = std::get_if<NoteStart>(&event.action))
            track.start(*start, instruments);
        else if (std::holds_alternative<NoteRelease>(event.action))
            track.release();
        else if (const auto* chord = std::get_if<NoteChord>(&event.action))
            track.changeChord(chord->pitches);
        else if (std::get<NoteCut>(event.action).sparesHeldNote)
            track.cutOffFading();
        else
            track.cutOff();
    }
    renderUntil(out[0].frames());
}

void Synth::leaveSong(const std::array<float, trackCount>& faders)
{
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        tracks[track].leaveSong(faders[track]);
        previews[track].leaveSong(faders[track]);
    }
}

bool Synth::isSilent() const
{
    return std::ranges::all_of(tracks, &TrackVoices::isSilent) && std::ranges::all_of(previews, &TrackVoices::isSilent);
}

} // namespace iconsequence
