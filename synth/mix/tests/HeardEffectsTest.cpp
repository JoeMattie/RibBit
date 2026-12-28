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
    song.effects = {Delay{}, Reverb{}, TrackFilter{}, NoEffect{}, NoEffect{}, NoEffect{}, NoEffect{}, NoEffect{}};
    for (std::size_t index = 0; index < effectControls().size(); ++index) {
        const EffectControl& control = effectControls()[index];
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        for (std::size_t place = 0; place < 4; ++place) {
            Song changed = song;
            control.write(changed.effects[place], control.lowest + 7);
            HeardEffect heard = rackOf(changed).effects[place];
            const HeardValue* setting = settingIn(heard, index);
            const auto stored = control.valueIn(changed.effects[place]);
            REQUIRE((setting != nullptr) == stored.has_value());
            if (setting)
                CHECK(*setting == HeardValue{static_cast<float>(*stored)});
        }
    }
}
