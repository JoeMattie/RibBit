#include "synth/engine/PlayableSong.h"

#include "core/playback/PlayOrder.h"

#include <utility>

namespace iconsequence {

PlayableSong::PlayableSong(std::shared_ptr<const Song> songToPlay, const Surroundings& surroundings)
    : source(std::move(songToPlay)), sounds(source->instruments.begin(), source->instruments.end()),
      automationOfSong(*source, sounds, surroundings), startsInSong(startsOfPatterns(*source, surroundings.before))
{
}

} // namespace iconsequence
