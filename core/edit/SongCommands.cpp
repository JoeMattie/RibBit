// STUB: renameSong, setTempo, setShuffle and setTrackVolume work. The rest answer "not built yet".

#include "core/edit/SongCommands.h"

#include <utility>

namespace iconsequence {

namespace {

Status notBuiltYet(const Song&)
{
    return Error{ErrorKind::notBuiltYet, "This change to the song is not built yet."};
}

} // namespace

Command renameSong(std::string name)
{
    return {"Rename song", std::nullopt, [name = std::move(name)](Song& song) -> Status {
                song.name = name;
                return Done{};
            }};
}

Command setTempo(Tempo tempo)
{
    return {"Tempo", std::nullopt, [tempo](Song& song) -> Status {
                song.tempo = tempo;
                return Done{};
            }};
}

Command setShuffle(Shuffle shuffle)
{
    return {"Shuffle", std::nullopt, [shuffle](Song& song) -> Status {
                song.shuffle = shuffle;
                return Done{};
            }};
}

Command setTrackVolume(int track, Volume volume)
{
    return {"Track volume", std::nullopt, [track, volume](Song& song) -> Status {
                if (track < 0 || track >= trackCount)
                    return Error{ErrorKind::refused, "There is no such track."};
                song.tracks.at(track).volume = volume;
                return Done{};
            }};
}

Command addPattern(int)
{
    return {"Add pattern", std::nullopt, notBuiltYet};
}

Command copyPattern(PatternId, int)
{
    return {"Copy pattern", std::nullopt, notBuiltYet};
}

Command removePattern(PatternId)
{
    return {"Remove pattern", std::nullopt, notBuiltYet};
}

Command insertInOrder(int, PatternId pattern)
{
    return {"Add to song", pattern, notBuiltYet};
}

Command removeFromOrder(int)
{
    return {"Remove from song", std::nullopt, notBuiltYet};
}

Command moveInOrder(int, int)
{
    return {"Reorder song", std::nullopt, notBuiltYet};
}

} // namespace iconsequence
