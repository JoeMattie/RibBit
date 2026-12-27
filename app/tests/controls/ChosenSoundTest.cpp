#include "Rig.h"

#include <algorithm>
#include <functional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;
constexpr InstrumentNumber chosenOne{1}, anotherOne{2};

/// Quiet enough that the limiter at the end of the mixer leaves the sum of all notes as it is.
Note quietNote(int pitch, InstrumentNumber instrument = chosenOne, bool glides = false)
{
    return {.pitch = Pitch(pitch), .instrument = instrument, .velocity = Velocity(30), .glide = glides};
}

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
    void hearWaveform() { workspace.hearChosenWaveform(chosen); }
    void hearPreset() { workspace.hearChosenPreset(chosen); }
    void hearPresetAgain() { workspace.hearChosenPreset(chosen, true); }

    void openTwoColumnsAndInstruments()
    {
        openTwoColumns();
        apply(addInstrument(app.editor.song().instruments.front()));
    }
    void apply(const Command& command)
    {
        REQUIRE(app.editor.apply(command).ok());
        deliverChanges();
    }
    void clearNotes()
    {
        for (const int place : {0, 1})
            apply(clearSlots(place, SlotRect::wholeGrid()));
    }

    Note chosen = quietNote(72);
    Workspace& workspace = app.workspace;
};

using Act = std::function<void(ChoiceRig&)>;

/// What is chosen, and whether the song plays. In an empty song, each of these is heard.
struct Way {
    const char* name;
    void (ChoiceRig::*hear)();
    bool plays;
};

constexpr Way heardWays[]{{"a waveform", &ChoiceRig::hearWaveform, false},
                          {"a preset", &ChoiceRig::hearPreset, false},
                          {"a preset again", &ChoiceRig::hearPresetAgain, false},
                          {"a preset, while the song plays", &ChoiceRig::hearPreset, true},
                          {"a preset again, while the song plays", &ChoiceRig::hearPresetAgain, true}};

/// What comes out of a song with a long note on the cursor's track, when this is done in the middle of that note.
std::vector<float> songWith(const Act& act)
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

/// How far the first is from the sum of the other two, at the worst sample.
float distance(const std::vector<float>& both, const std::vector<float>& song, const std::vector<float>& preview)
{
    float furthest = 0;
    for (std::size_t frame = 0; frame < both.size(); ++frame)
        furthest = std::max(furthest, std::abs(both[frame] - song[frame] - preview[frame]));
    return furthest;
}

bool isHeardIn(const std::vector<float>& recording)
{
    return *std::ranges::max_element(recording) > silent;
}

/// The same song three times: without a choice, with one, and only the choice without any note of the song.
struct SongAndChoice {
    explicit SongAndChoice(const Act& arrange)
    {
        for (ChoiceRig* rig : {&song, &both, &choice}) {
            rig->openTwoColumnsAndInstruments();
            arrange(*rig);
        }
        choice.clearNotes();
        for (ChoiceRig* rig : {&song, &both, &choice})
            rig->workspace.togglePlay();
    }

    void forEach(const Act& act)
    {
        for (ChoiceRig* rig : {&song, &both, &choice})
            act(*rig);
    }

    /// The song keeps every note either way.
    void check(void (ChoiceRig::*hear)(), bool isHeard, int frames = 4 * Rig::framesPerStep)
    {
        (both.*hear)();
        if (isHeard)
            choice.hearPresetAgain();
        const auto songAlone = song.record(frames), choiceAlone = choice.record(frames), heard = both.record(frames);
        CHECK(distance(heard, songAlone, choiceAlone) < 0.00001f);
        if (isHeard)
            REQUIRE(isHeardIn(choiceAlone));
    }

    ChoiceRig song, both, choice;
};

} // namespace

TEST_CASE("while the song plays notes of the instrument, a choice adds nothing to it and cuts nothing off")
{
    const auto song = songWith([](ChoiceRig&) {});
    REQUIRE(isHeardIn(song));
    CHECK(songWith([](ChoiceRig& rig) { rig.workspace.setInstrument(anotherOne); }) == song);
    CHECK(songWith([](ChoiceRig& rig) { rig.hearWaveform(); }) == song);
    CHECK(songWith([](ChoiceRig& rig) { rig.hearPreset(); }) == song);
    CHECK(songWith([](ChoiceRig& rig) {
              rig.workspace.setInstrument(anotherOne);
              rig.hearPreset();
              rig.hearPreset();
          }) == song);
}

TEST_CASE("while the song plays, a preset is left to the song only when its column has audible notes of the instrument")
{
    struct Song {
        const char* name;
        Act arrange;
        bool letsPresetBeHeard; ///< By itself, so the choice adds nothing.
    };
    const Note mine = quietNote(48), other = quietNote(48, anotherOne);
    const std::vector<Song> songs{
        {"an empty column", [](ChoiceRig&) {}, false},
        {"notes of another instrument",
         [=](ChoiceRig& rig) {
             rig.put(0, 0, other);
             rig.put(0, 2, other);
             rig.put(13, 1, other);
         },
         false},
        {"a note on the cursor's track", [=](ChoiceRig& rig) { rig.put(0, 0, mine); }, true},
        {"the last slot of the lowest pattern", [=](ChoiceRig& rig) { rig.put(15, 31, mine); }, true},
        {"one note among those of another instrument",
         [=](ChoiceRig& rig) {
             rig.put(0, 0, other);
             rig.put(6, 3, mine);
         },
         true},
        {"only on a muted track",
         [=](ChoiceRig& rig) {
             rig.put(3, 0, mine);
             rig.put(5, 0, other);
             rig.apply(setMuted(3, true));
         },
         false},
        {"on a muted track and on another one",
         [=](ChoiceRig& rig) {
             rig.put(3, 0, mine);
             rig.put(4, 1, mine);
             rig.apply(setMuted(3, true));
         },
         true},
        {"only on a track that SOLO on another one silences",
         [=](ChoiceRig& rig) {
             rig.put(3, 0, mine);
             rig.put(0, 0, other);
             rig.apply(setSolo(0, true));
         },
         false},
        {"on the track that is on SOLO",
         [=](ChoiceRig& rig) {
             rig.put(0, 0, mine);
             rig.apply(setSolo(0, true));
         },
         true},
        {"only after a break, where nothing plays",
         [=](ChoiceRig& rig) {
             rig.put(0, 0, other);
             rig.put(2, 9, mine);
             rig.put(7, 9, PatternBreak{});
         },
         false},
        {"before a break",
         [=](ChoiceRig& rig) {
             rig.put(2, 8, mine);
             rig.put(7, 9, PatternBreak{});
         },
         true},
        {"only in another column",
         [=](ChoiceRig& rig) {
             rig.put(0, 0, other);
             REQUIRE(rig.app.editor.apply(setSlot(1, {0, 0}, mine)).ok());
         },
         false},
    };
    for (const auto& [name, arrange, letsPresetBeHeard] : songs) {
        CAPTURE(name);
        SongAndChoice another{arrange}, again{arrange}, waveform{arrange};
        for (SongAndChoice* each : {&another, &again, &waveform})
            each->forEach([](ChoiceRig& rig) { rig.record(Rig::framesPerStep / 2); });
        another.check(&ChoiceRig::hearPreset, !letsPresetBeHeard);
        again.check(&ChoiceRig::hearPresetAgain, true);
        waveform.check(&ChoiceRig::hearWaveform, false);
    }
}

TEST_CASE("the column that is heard decides about a preset, and not the one on screen or the one that comes next")
{
    for (const bool firstHasNotes : {true, false}) {
        CAPTURE(firstHasNotes);
        for (const bool showsTheOther : {false, true}) {
            CAPTURE(showsTheOther);
            SongAndChoice both{[&](ChoiceRig& rig) {
                REQUIRE(rig.app.editor.apply(setSlot(firstHasNotes ? 0 : 1, {0, 0}, quietNote(48))).ok());
            }};
            both.forEach([&](ChoiceRig& rig) {
                rig.record(Rig::framesPerStep);
                rig.workspace.showPlace(showsTheOther ? 1 : 0);
            });
            both.check(&ChoiceRig::hearPreset, !firstHasNotes, Rig::framesPerStep);
            both.forEach([](ChoiceRig& rig) { rig.playStepByStep(stepCount - 3); }); // Up to its last step but one.
            REQUIRE(both.both.workspace.playhead().place == 0);
            both.check(&ChoiceRig::hearPreset, !firstHasNotes, Rig::framesPerStep);
            both.forEach([](ChoiceRig& rig) { rig.playStepByStep(2); });
            REQUIRE(both.both.workspace.playhead().place == 1);
            both.check(&ChoiceRig::hearPreset, firstHasNotes, Rig::framesPerStep);
        }
    }
}

TEST_CASE("an edit while the song plays counts at once for the next preset")
{
    SongAndChoice both{[](ChoiceRig& rig) { rig.put(5, 8, quietNote(48)); }};
    both.forEach([](ChoiceRig& rig) { rig.record(Rig::framesPerStep); });
    both.check(&ChoiceRig::hearPreset, false, Rig::framesPerStep);
    for (ChoiceRig* rig : {&both.song, &both.both})
        rig->put(5, 8, Empty{});
    both.check(&ChoiceRig::hearPreset, true, Rig::framesPerStep);
}

TEST_CASE("a preset that is heard takes no note of the song, wherever it starts")
{
    SongAndChoice song{[](ChoiceRig& rig) { // Long and short notes, glides and a stop on the cursor's track.
        rig.put(0, 0, quietNote(48, anotherOne));
        rig.put(0, 3, quietNote(52, anotherOne, true));
        rig.put(0, 4, quietNote(50, anotherOne));
        rig.put(0, 5, Stop{});
        rig.put(0, 6, quietNote(55, anotherOne, true));
        rig.put(1, 2, quietNote(60, anotherOne));
    }};
    for (int part = 0; part < 16; ++part) { // Two in each step, on the notes and between them.
        CAPTURE(part);
        song.check(part % 4 == 3 ? &ChoiceRig::hearPresetAgain : &ChoiceRig::hearPreset, true, Rig::framesPerStep / 2);
    }
}

TEST_CASE("a preset chosen right at the change of the column costs the song no note, on whichever side it falls")
{
    constexpr int column = stepCount * Rig::framesPerStep;
    for (const int offset : {-480, -1, 0, 1, 480}) {
        CAPTURE(offset);
        SongAndChoice song{[](ChoiceRig& rig) {
            rig.put(0, 30, quietNote(48));
            rig.apply(setSlot(1, {0, 0}, quietNote(50, anotherOne)));
        }};
        song.forEach([&](ChoiceRig& rig) { rig.record(column + offset); });
        song.both.hearPreset();
        song.choice.hearPresetAgain();
        constexpr int frames = 2 * Rig::framesPerStep;
        const auto alone = song.song.record(frames), choice = song.choice.record(frames);
        const auto heard = song.both.record(frames);
        CHECK((heard == alone || distance(heard, alone, choice) < 0.00001f));
    }
}

TEST_CASE("a preset leaves nothing ringing, whatever the song does meanwhile")
{
    struct Event {
        const char* name;
        Act act;
        bool endsItAtOnce = false;
    };
    const auto toggle = [](ChoiceRig& rig) { rig.workspace.togglePlay(); };
    const std::vector<Event> events{
        {"nothing", [](ChoiceRig&) {}},
        {"stop", toggle, true},
        {"stop and play",
         [=](ChoiceRig& rig) {
             toggle(rig);
             toggle(rig);
         },
         true},
        {"another song", [](ChoiceRig& rig) { REQUIRE(rig.workspace.openSong(makeNewSong()).ok()); }, true},
        {"the song starts again", [](ChoiceRig& rig) { rig.playStepByStep(2 * stepCount); }},
        {"another column is shown", [](ChoiceRig& rig) { rig.workspace.showPlace(1); }},
        {"the cursor goes to another track", [](ChoiceRig& rig) { rig.workspace.tapSlot({5, 3}); }},
        {"another instrument", [](ChoiceRig& rig) { rig.workspace.setInstrument(anotherOne); }},
    };
    for (const auto& [name, act, endsItAtOnce] : events) {
        CAPTURE(name);
        ChoiceRig rig;
        rig.openTwoColumnsAndInstruments();
        rig.workspace.togglePlay();
        rig.runSteps(1);
        rig.hearPreset();
        REQUIRE(rig.sounds());
        act(rig);
        rig.runSteps(1); // Longer than the fade-out.
        CHECK(rig.sounds() == !endsItAtOnce);
        rig.waitForTimers(600);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
    }
}

TEST_CASE("the current instrument changes, whether the song plays or not")
{
    for (const bool plays : {false, true}) {
        CAPTURE(plays);
        ChoiceRig rig;
        if (plays)
            rig.workspace.togglePlay();
        rig.workspace.setInstrument(anotherOne);
        CHECK(rig.workspace.instrument() == anotherOne);
    }
}

TEST_CASE("a chosen sound is as loud as a key, and ends by itself after half a second")
{
    for (const auto& [name, hear, plays] : heardWays) {
        CAPTURE(name);
        ChoiceRig choice;
        ChoiceRig key;
        choice.chosen = {.pitch = Pitch(72)};
        for (ChoiceRig* rig : {&choice, &key})
            if (plays)
                rig->workspace.togglePlay();
        (choice.*hear)();
        key.workspace.pressKey(choice.chosen.pitch);
        CHECK(choice.record(12000) == key.record(12000));

        choice.waitForTimers(400);
        CHECK(choice.sounds());
        choice.waitForTimers(200);
        choice.runSteps(1);
        CHECK_FALSE(choice.sounds());
    }
}

TEST_CASE("each sound that is chosen takes over from the one before")
{
    for (const auto& [name, hear, plays] : heardWays) {
        CAPTURE(name);
        ChoiceRig rig;
        if (plays)
            rig.workspace.togglePlay();
        (rig.*hear)();
        rig.waitForTimers(300);
        (rig.*hear)();
        rig.waitForTimers(300);
        rig.runSteps(1);
        CHECK(rig.sounds()); // The first one would have ended by now.
        rig.waitForTimers(300);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
    }
}

TEST_CASE("a chosen sound leaves alone what is held on its track")
{
    const auto heldWith = [](const Way& way, bool choosesToo) {
        ChoiceRig rig;
        if (way.plays)
            rig.workspace.togglePlay();
        const Press key = rig.workspace.pressKey(Pitch(60));
        std::vector<float> all = rig.record(4800);
        if (choosesToo)
            (rig.*way.hear)();
        const std::vector<float> rest = rig.record(4800);
        all.insert(all.end(), rest.begin(), rest.end());
        rig.workspace.letGo(key);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
        return all;
    };
    for (const Way& way : heardWays) {
        CAPTURE(way.name);
        CHECK(heldWith(way, true) == heldWith(way, false));
    }
}

TEST_CASE("play ends a chosen sound that still sounds")
{
    ChoiceRig rig;
    rig.hearPreset();
    CHECK(rig.sounds());
    rig.workspace.togglePlay(); // The pattern is empty.
    REQUIRE(rig.workspace.isPlaying());
    rig.runSteps(1);
    CHECK_FALSE(rig.sounds());
}

TEST_CASE("a piano key is heard after a choice, whether the song plays or not")
{
    for (const auto& [name, hear, plays] : heardWays) {
        CAPTURE(name);
        ChoiceRig rig;
        if (plays)
            rig.workspace.togglePlay();
        rig.workspace.setInstrument(chosenOne);
        (rig.*hear)();
        const Press key = rig.workspace.pressKey(Pitch(60));
        rig.waitForTimers(600); // Longer than a chosen sound.
        rig.runSteps(1);
        CHECK(rig.sounds());
        rig.workspace.letGo(key);
        rig.runSteps(1);
        CHECK_FALSE(rig.sounds());
    }
}
