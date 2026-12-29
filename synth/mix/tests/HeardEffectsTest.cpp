#include "synth/mix/HeardEffects.h"

#include "core/model/EffectControls.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>

using namespace iconsequence;

TEST_CASE("each setting that a note can change is heard at its own place in the effect")
{
    const std::array<Effect, 9> kinds{
        Delay{}, Reverb{}, TrackFilter{}, Eq{}, Compressor{}, TubeDrive{}, Fuzz{}, Pumper{}, Maximizer{}};
    for (std::size_t index = 0; index < effectControls().size(); ++index) {
        const EffectControl& control = effectControls()[index];
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        for (const Effect& kind : kinds) {
            const auto before = control.valueIn(kind);
            const int another = before == control.lowest ? control.lowest + 1 : control.lowest;
            Song song;
            song.effects[0] = kind;
            Song changed = song;
            control.write(changed.effects[0], another);
            HeardEffect heard = rackOf(song).effects[0];
            CHECK((heard == rackOf(changed).effects[0]) == !before);
            writeToEffect(heard, index, {static_cast<float>(another)});
            CHECK((heard == rackOf(changed).effects[0]));
        }
    }
}
