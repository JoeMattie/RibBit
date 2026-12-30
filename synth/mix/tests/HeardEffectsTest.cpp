#include "synth/mix/HeardEffects.h"

#include "core/model/EffectControls.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>

using namespace iconsequence;

TEST_CASE("each setting that a note can change is heard at its own place in the effect")
{
    Song song;
    SUBCASE("most kinds")
    {
        song.effects = {Delay{}, Reverb{}, TrackFilter{}, Eq{}, Compressor{}, TubeDrive{}, Pumper{}, Gate{}};
    }
    SUBCASE("Vinyl") { song.effects = {Vinyl{}}; }
    SUBCASE("the other ones")
    {
        song.effects = {Tremolo{}, Amp{}, Fuzz{}, Crusher{}, Distortion{}, RingMod{}, Chorus{}, Maximizer{}};
    }
    SUBCASE("Tiny speaker and Stutter") { song.effects = {TinySpeaker{}, Stutter{}}; }
    SUBCASE("flanger") { song.effects = {Flanger{}}; }
    for (std::size_t index = 0; index < effectControls().size(); ++index) {
        const EffectControl& control = effectControls()[index];
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        for (std::size_t place = 0; place < song.effects.size(); ++place) {
            const auto before = control.valueIn(song.effects[place]);
            const int another = before == control.highest ? control.lowest : control.highest;
            Song changed = song;
            control.write(changed.effects[place], another);
            HeardEffect heard = rackOf(song).effects[place];
            CHECK((heard == rackOf(changed).effects[place]) == !before);
            writeToEffect(heard, index, {static_cast<float>(another)});
            CHECK((heard == rackOf(changed).effects[place]));
        }
    }
}
