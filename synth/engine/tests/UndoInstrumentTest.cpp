// Undo takes away the instrument of a note that is held, just before a glide to another instrument.

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
constexpr PatternId pattern{1};

/// An editor whose song goes to an engine after every change, as in the app.
struct App {
    explicit App(const Song& song)
    {
        engine.prepare(48000, stepFrames);
        editor.onChange = [this] { engine.setSong(editor.snapshot()); };
        REQUIRE(editor.open(song).ok());
        REQUIRE(editor.apply(addInstrument(editor.song().instruments.front())).ok());
    }

    std::vector<float> play(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        engine.process(left.data(), right.data(), frames);
        return left;
    }

    Editor editor;
    LiveEngine engine;
};

Note noteOf(int instrument, bool glide)
{
    return {.instrument = InstrumentNumber{instrument}, .glide = glide};
}

float loudnessOf(const std::vector<float>& sound)
{
    // The first half may still hold the fade-out of the old note.
    float loudest = 0;
    for (std::size_t i = sound.size() / 2; i < sound.size(); ++i)
        loudest = std::max(loudest, std::abs(sound[i]));
    return loudest;
}

/// What is heard after Undo, when the glide lands on the first sample of the block.
std::vector<float> afterUndo(bool isPlayedByKeys, bool glide)
{
    Song song = makeNewSong();
    if (!isPlayedByKeys) {
        song.patterns.front().at({0, 0}) = noteOf(2, false);
        song.patterns.front().at({0, 1}) = noteOf(1, glide);
    }
    App app(song);
    if (isPlayedByKeys)
        REQUIRE(app.engine.keyDown(0, noteOf(2, false)));
    else
        REQUIRE(app.engine.play({pattern, 0, 0}));
    REQUIRE(loudnessOf(app.play(stepFrames)) > 0.01f); // Instrument 2.

    REQUIRE(app.editor.undo()->label == "Add instrument");
    if (isPlayedByKeys)
        REQUIRE(app.engine.keyDown(0, noteOf(1, glide)));
    return app.play(stepFrames);
}

} // namespace

TEST_CASE("a glide sounds although Undo has just taken away the instrument that was held")
{
    for (const bool isPlayedByKeys : {true, false}) {
        CAPTURE(isPlayedByKeys);
        const float expected = loudnessOf(afterUndo(isPlayedByKeys, false));
        CHECK(expected > 0.01f);
        CHECK(loudnessOf(afterUndo(isPlayedByKeys, true)) == doctest::Approx(expected).epsilon(0.01));
    }
}
