#include "synth/engine/PlayableSong.h"

#include <utility>

namespace iconsequence {

PlayableSong::PlayableSong(std::shared_ptr<const Song> songToPlay, std::span<const Column> playedBefore)
    : source(std::move(songToPlay)), sounds(source->instruments.begin(), source->instruments.end()),
      automationOfSong(*source, sounds, playedBefore)
{
}

} // namespace iconsequence
