#include "synth/mix/HeardEffects.h"

#include "core/model/EffectControls.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <optional>

using namespace iconsequence;

TEST_CASE("each setting that a note can change is heard at its own place in the effect")
{
    Song song;
    song.effects = {Delay{}, Reverb{}, TrackFilter{}, Eq{}, Compressor{}, TubeDrive{}, NoEffect{}, NoEffect{}};
    for (std::size_t index = 0; index < effectControls().size(); ++index) {
        const EffectControl& control = effectControls()[index];
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        for (std::size_t place = 0; place < 7; ++place) {
            const auto before = control.valueIn(song.effects[place]);
            const int another = before == control.lowest + 1 ? control.lowest + 2 : control.lowest + 1;
            Song changed = song;
            control.write(changed.effects[place], another);
            HeardEffect heard = rackOf(song).effects[place];
            CHECK((heard == rackOf(changed).effects[place]) == !before);
            writeToEffect(heard, index, {static_cast<float>(another)});
            CHECK((heard == rackOf(changed).effects[place]));
        }
    }
}
