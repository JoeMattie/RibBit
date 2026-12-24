#include "Rig.h"

#include <algorithm>
#include <functional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;

struct ChoiceRig : Rig {
    ChoiceRig() { workspace.setWriting(false); }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        app.engine.process(left.data(), right.data(), frames);
        model.refreshHeardPlayhead();
        return left;
    }

    bool sounds() { return run(1000) > silent; }
    void hearChoice() { workspace.hearChosenSound(chosen); }

    const Note chosen{.pitch = Pitch(72)};
    Workspace& workspace = app.workspace;
};

/// What comes out of a song with a long note on the cursor's track, when this is done in the middle of that note.
std::vector<float> songWith(const std::function<void(ChoiceRig&)>& act)
{
    ChoiceRig rig;
    rig.put(0, 0, noteWith(48));
    rig.put(1, 2, noteWith(55));
    rig.put(0, 6, noteWith(50));
    rig.workspace.togglePlay();
    std::vector<float> all = rig.record(3 * Rig::framesPerStep);
    act(rig);
    const std::vector<float> rest = rig.record(5 * Rig::framesPerStep);
    all.insert(all.end(), rest.begin(), rest.end());
    return all;
}

} // namespace

TEST_CASE("while the song plays, choosing an instrument or a sound adds nothing to it and cuts nothing off")
{
    const auto song = songWith([](ChoiceRig&) {});
    REQUIRE(*std::ranges::max_element(song) > silent);
    CHECK(songWith([](ChoiceRig& rig) { rig.workspace.setInstrument(InstrumentNumber{2}); }) == song);
    CHECK(songWith([](ChoiceRig& rig) { rig.hearChoice(); }) == song);
    CHECK(songWith([](ChoiceRig& rig) {
              rig.workspace.setInstrument(InstrumentNumber{2});
              rig.hearChoice();
              rig.hearChoice();
          }) == song);
}

TEST_CASE("the current instrument changes, whether the song plays or not")
{
    for (const bool plays : {false, true}) {
        CAPTURE(plays);
        ChoiceRig rig;
        if (plays)
            rig.workspace.togglePlay();
        rig.workspace.setInstrument(InstrumentNumber{2});
        CHECK(rig.workspace.instrument() == InstrumentNumber{2});
    }
}

TEST_CASE("while the song is stopped, a chosen sound is as loud as a key, and ends by itself after half a second")
{
    ChoiceRig choice;
    ChoiceRig key;
    choice.hearChoice();
    key.workspace.pressKey(choice.chosen.pitch);
    CHECK(choice.record(12000) == key.record(12000));

    choice.waitForTimers(400);
    CHECK(choice.sounds());
    choice.waitForTimers(200);
    choice.runSteps(1);
    CHECK_FALSE(choice.sounds());
}

TEST_CASE("each sound that is chosen takes over from the one before")
{
    ChoiceRig rig;
    rig.hearChoice();
    rig.waitForTimers(300);
    rig.hearChoice();
    rig.waitForTimers(300);
    rig.runSteps(1);
    CHECK(rig.sounds()); // The first one would have ended by now.
}

TEST_CASE("a chosen sound leaves alone what is held on its track, while the song is stopped")
{
    const auto heldWith = [](bool choosesToo) {
        ChoiceRig rig;
        const Press key = rig.workspace.pressKey(Pitch(60));
        std::vector<float> all = rig.record(4800);
        if (choosesToo)
            rig.hearChoice();
        const std::vector<float> rest = rig.record(4800);
        all.insert(all.end(), rest.begin(), rest.end());
        rig.workspace.letGo(key);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
        return all;
    };
    CHECK(heldWith(true) == heldWith(false));
}

TEST_CASE("play ends a chosen sound that still sounds")
{
    ChoiceRig rig;
    rig.hearChoice();
    CHECK(rig.sounds());
    rig.workspace.togglePlay(); // The pattern is empty.
    REQUIRE(rig.workspace.isPlaying());
    rig.runSteps(1);
    CHECK_FALSE(rig.sounds());
}

TEST_CASE("a piano key is heard after a choice, whether the song plays or not")
{
    for (const bool plays : {false, true}) {
        CAPTURE(plays);
        ChoiceRig rig;
        if (plays)
            rig.workspace.togglePlay();
        rig.workspace.setInstrument(InstrumentNumber{1});
        rig.hearChoice();
        const Press key = rig.workspace.pressKey(Pitch(60));
        rig.waitForTimers(600); // Longer than a chosen sound.
        rig.runSteps(1);
        CHECK(rig.sounds());
        rig.workspace.letGo(key);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
    }
}
