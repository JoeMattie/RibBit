#include "WritingRig.h"

#include "controls/WaitingKeys.h"

#include <algorithm>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// One key, with the times in milliseconds at which it goes down and up.
struct Played {
    int pitch;
    int down;
    int up;
};

/// Moves the time by hand and plays keys, each with a finger of its own.
struct MelodyRig : WritingRig {
    using WritingRig::WritingRig;

    void goTo(int milliseconds) { clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{milliseconds}}; }

    /// Calls `afterEach` with the number of keys that are down, after each key that went down or up.
    void play(const std::vector<Played>& keys, const std::function<void(int keysDown)>& afterEach = {})
    {
        struct Event {
            int time;
            bool isUp;
            int finger;
        };
        std::vector<Event> events;
        for (int finger = 1; finger <= static_cast<int>(keys.size()); ++finger) {
            const Played& key = keys.at(static_cast<std::size_t>(finger - 1));
            events.push_back({key.down, false, finger});
            events.push_back({key.up, true, finger});
        }
        std::ranges::stable_sort(events, {}, [](const Event& event) { return std::pair(event.time, event.isUp); });
        int down = 0;
        for (const Event& event : events) {
            goTo(event.time);
            event.isUp ? lift(event.finger)
                       : touch(event.finger, keys.at(static_cast<std::size_t>(event.finger - 1)).pitch);
            down += event.isUp ? -1 : 1;
            if (afterEach)
                afterEach(down);
        }
    }

    int countOfTracksHeard() { return juce::StringArray::fromTokens(tracksHeard(), false).size(); }

    /// Until the waiting keys have been looked at again, long after they came.
    bool letTimePass(const std::function<bool()>& isSo)
    {
        clock += std::chrono::seconds{1};
        return waitUntil(isSo);
    }

    /// A bass on the next track, on every step.
    void putBass()
    {
        for (int step = 0; step < stepCount; ++step)
            put(1, step, bass);
    }
    bool isBassWhole() const
    {
        for (int step = 0; step < stepCount; ++step)
            if (at(1, step) != Slot{bass})
                return false;
        return true;
    }
    static constexpr Note bass{.pitch = Pitch(36)};
};

/// Keys one after the other, so long apart, and each overlaps the next by so much.
std::vector<Played> melody(int count, int distance, int overlap)
{
    constexpr std::array pitches{48, 52, 50, 55, 53, 57, 60, 59};
    std::vector<Played> keys;
    for (int key = 0; key < count; ++key)
        keys.push_back({pitches.at(static_cast<std::size_t>(key) % pitches.size()), 1000 + key * distance,
                        1000 + (key + 1) * distance + overlap});
    return keys;
}

juce::String nameOf(const Played& key)
{
    return piano::nameOf(Pitch(key.pitch));
}

/// Three keys, and three others that come before the first of them has gone up.
std::vector<Played> twoChords(int beforeFirstUp, int apart, int upApart)
{
    constexpr int up = 2000;
    const int down = up - beforeFirstUp;
    return {{48, 1000, up},   {52, 1010, up + upApart}, {55, 1020, up + 2 * upApart},
            {53, down, 3000}, {57, down + apart, 3000}, {60, down + 2 * apart, 3000}};
}

} // namespace

TEST_CASE("a melody without gaps has each note on a step of its own, on one track, heard at once and with its own Undo")
{
    for (const bool hasTwoRows : {false, true})
        for (const int distance : {110, 160, 400})
            for (const int overlap : {1, 20, 50, 80, 100}) {
                CAPTURE(hasTwoRows);
                CAPTURE(distance);
                CAPTURE(overlap);
                MelodyRig rig(true, hasTwoRows);
                rig.putBass();
                const int undoBefore = static_cast<int>(stepCount);
                const auto keys = melody(8, distance, overlap);
                rig.play(keys, [&rig](int keysDown) {
                    CHECK(rig.countOfTracksHeard() == keysDown);
                    CHECK(rig.isBassWhole());
                });
                for (int step = 1; step <= 8; ++step)
                    CHECK(rig.slotsOn(step) == nameOf(keys.at(static_cast<std::size_t>(step - 1))) + " C-0 - -");
                CHECK(rig.cursor() == "1:9");
                CHECK(rig.notesWritten() == 8 + stepCount);
                for (int step = 8; step >= 1; --step) {
                    CHECK(rig.slotsOn(step) != "- C-0 - -");
                    rig.app.workspace.undo();
                    CHECK(rig.slotsOn(step) == "- C-0 - -");
                    CHECK(rig.notesWritten() == step - 1 + stepCount);
                }
                CHECK(rig.undoAll() == undoBefore);
            }
}

TEST_CASE("twelve keys with overlaps of any length lose no note and stay silent on none")
{
    for (const int distance : {130, 200, 500})
        for (const int overlap : {-20, 0, 20, 100, 110, 125, 150, 250}) {
            CAPTURE(distance);
            CAPTURE(overlap);
            MelodyRig rig;
            const auto keys = melody(12, distance, overlap);
            rig.play(keys, [&rig](int keysDown) { CHECK(rig.countOfTracksHeard() == keysDown); });
            CHECK(rig.notesWritten() == 12);
            if (overlap <= 100)
                CHECK(rig.cursor() == "1:13");
            else
                CHECK(rig.undoAll() < 12); // Some of them stand together.
        }
}

TEST_CASE("wiping along the keys loses no note")
{
    MelodyRig rig;
    rig.play(melody(12, 40, 15), [&rig](int keysDown) { CHECK(rig.countOfTracksHeard() == keysDown); });
    CHECK(rig.notesWritten() == 12);
    CHECK(rig.slotsOn(3) != "- - - -");
    CHECK(rig.slotsOn(4) == "- - - -");
}

TEST_CASE("an overlap of up to 100 ms is a melody, and a longer one is a chord")
{
    for (const auto& [overlap, isMelody] :
         {std::pair{1, true}, {20, true}, {80, true}, {100, true}, {101, false}, {120, false}}) {
        CAPTURE(overlap);
        MelodyRig rig;
        rig.play({{48, 1000, 1500 + overlap}, {52, 1500, 2000}});
        CHECK(rig.slotsOn(1) == (isMelody ? "C-1 - - -" : "C-1 E-1 - -"));
        CHECK(rig.slotsOn(2) == (isMelody ? "E-1 - - -" : "- - - -"));
        CHECK(rig.cursor() == (isMelody ? "1:3" : "1:2"));
        CHECK(rig.undoAll() == (isMelody ? 2 : 1));
    }
}

TEST_CASE("keys that come at most 50 ms after each other are a chord, however quickly they go up")
{
    for (const int apart : {0, 10, 15, 50}) {
        std::vector<int> pitches{48, 52, 55};
        do {
            std::vector<int> order{0, 1, 2};
            do {
                CAPTURE(apart);
                MelodyRig rig;
                std::vector<Played> keys;
                for (int key = 0; key < 3; ++key)
                    keys.push_back({pitches.at(static_cast<std::size_t>(key)), 1000 + key * apart,
                                    1000 + 2 * apart + 5 + 10 * order.at(static_cast<std::size_t>(key))});
                rig.play(keys);
                CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
                CHECK(rig.notesWritten() == 3);
                CHECK(rig.cursor() == "1:2");
                CHECK(rig.undoAll() == 1);
            } while (std::ranges::next_permutation(order).found);
        } while (std::ranges::next_permutation(pitches).found);
    }
    MelodyRig rig;
    rig.play({{48, 1000, 1080}, {52, 1051, 1090}}); // 51 ms apart.
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.slotsOn(2) == "E-1 - - -");
}

TEST_CASE("a chord that is played into the next one gives two steps, and all six keys are heard")
{
    for (const bool hasAutoStep : {true, false})
        for (const int before : {10, 40, 50, 90})
            for (const int apart : {0, 10, 25})
                for (const int upApart : {0, 10, 30}) {
                    CAPTURE(hasAutoStep);
                    CAPTURE(before);
                    CAPTURE(apart);
                    CAPTURE(upApart);
                    MelodyRig rig(hasAutoStep);
                    int mostKeys = 0;
                    rig.play(twoChords(before, apart, upApart), [&](int keysDown) {
                        mostKeys = std::max(mostKeys, keysDown);
                        CHECK(rig.countOfTracksHeard() == std::min(keysDown, 4));
                    });
                    CHECK(mostKeys > 3);
                    if (hasAutoStep)
                        CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
                    CHECK(rig.slotsOn(hasAutoStep ? 2 : 1) == "F-1 A-1 C-2 -");
                    CHECK(rig.notesWritten() == (hasAutoStep ? 6 : 3));
                    CHECK(rig.cursor() == (hasAutoStep ? "1:3" : "1:1"));
                    rig.app.workspace.undo();
                    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
                    CHECK(rig.notesWritten() == 3);
                    CHECK(rig.undoAll() == 1);
                }
}

TEST_CASE("all keys of the next chord sound once the first old key is up, also while others are still down")
{
    for (const bool isWriting : {true, false})
        for (const int oldKeys : {3, 4}) {
            CAPTURE(isWriting);
            CAPTURE(oldKeys);
            MelodyRig rig;
            rig.app.workspace.setWriting(isWriting);
            rig.goTo(1000);
            for (int finger = 1; finger <= oldKeys; ++finger)
                rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
            rig.goTo(1960);
            for (const auto& [finger, pitch] : {std::pair{5, 50}, {6, 53}, {7, 57}})
                rig.touch(finger, pitch);
            CHECK(rig.tracksHeard() == "1 2 3 4");
            rig.goTo(2000);
            rig.lift(1);
            CHECK(rig.tracksHeard() == "1 2 3 4");
            CHECK(rig.slotsOn(2) == (isWriting ? "D-1 F-1 A-1 -" : "- - - -"));
            rig.goTo(2010);
            for (int finger = 2; finger <= oldKeys; ++finger)
                rig.lift(finger);
            CHECK(rig.countOfTracksHeard() == 3);
            CHECK(rig.keysDown() == "D-1 F-1 A-1");
            rig.goTo(3000);
            for (const int finger : {5, 6, 7})
                rig.lift(finger);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.notesWritten() == (isWriting ? oldKeys + 3 : 0));
        }
}

TEST_CASE("a key that has taken the track of an old one ends when it goes up, also while the old one is still down")
{
    for (const bool isWriting : {true, false}) {
        CAPTURE(isWriting);
        MelodyRig rig;
        rig.app.workspace.setWriting(isWriting);
        rig.goTo(1000);
        rig.holdFingers(4);
        rig.goTo(1960);
        for (const auto& [finger, pitch] : {std::pair{5, 50}, {6, 53}, {7, 57}})
            rig.touch(finger, pitch);
        rig.goTo(2000);
        rig.lift(1); // The new keys sound on its track and on two that old keys still had.
        rig.goTo(2500);
        for (const int finger : {5, 6, 7})
            rig.lift(finger);
        CHECK(rig.countOfTracksHeard() == 1);
        rig.letGoOfFingers(4);
        CHECK(rig.tracksHeard() == "");
    }
}

TEST_CASE("with Write off, an old key that goes up late does not free the tracks of the new chord")
{
    MelodyRig rig;
    rig.app.workspace.setWriting(false);
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1990);
    rig.touch(5, 62);
    rig.goTo(2000);
    rig.lift(1);
    rig.goTo(2060);
    rig.touch(6, 64);
    rig.goTo(2070);
    rig.lift(3);
    for (const auto& [finger, pitch] : {std::pair{7, 65}, {8, 67}, {9, 57}}) {
        rig.clock += std::chrono::milliseconds{70};
        rig.touch(finger, pitch);
    }
    CHECK(rig.letTimePass([&rig] { return !rig.keysDown().contains("A-1"); })); // One too many.
}

TEST_CASE("switching Write on does not write a key that came just before")
{
    MelodyRig rig;
    rig.app.workspace.setWriting(false);
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    rig.app.workspace.setWriting(true);
    rig.goTo(1520);
    rig.lift(1);
    CHECK(rig.tracksHeard() == "2");
    rig.lift(2);
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("a fifth key is silent and unwritten to the end, whether it comes with the others or later")
{
    for (const bool isWriting : {true, false})
        for (const int later : {0, 40, 60, 500}) {
            CAPTURE(isWriting);
            CAPTURE(later);
            MelodyRig rig;
            rig.app.workspace.setWriting(isWriting);
            rig.goTo(1000);
            for (int finger = 1; finger <= 4; ++finger)
                rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
            rig.goTo(1000 + later);
            rig.touch(5, 62);
            CHECK(rig.tracksHeard() == "1 2 3 4");
            if (later == 60) {
                rig.goTo(1170); // Too late to be the next one, and nobody has looked at it since.
                rig.lift(1);
                CHECK(rig.tracksHeard() == "2 3 4");
            }
            CHECK(rig.letTimePass([&rig] { return !rig.keysDown().contains("D-2"); }));
            for (int finger = 1; finger <= 4; ++finger)
                rig.lift(finger);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.keysDown() == "");
            rig.lift(5);
            CHECK(rig.notesWritten() == (isWriting ? 4 : 0));
            CHECK(rig.cursor() == (isWriting ? "1:2" : "1:1"));
            rig.touch(5, 62);
            CHECK(rig.tracksHeard() == "1");
        }
}

TEST_CASE("a fifth key that comes with the others does not turn up on the next step when they go up quickly")
{
    MelodyRig rig;
    rig.play({{48, 1000, 1070}, {52, 1010, 1075}, {55, 1020, 1080}, {59, 1030, 1085}, {62, 1040, 1300}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
    CHECK(rig.notesWritten() == 4);
}

TEST_CASE("a fifth key begins the next chord at once when one of the first four is up already")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1500);
    rig.lift(2);
    rig.goTo(2000);
    rig.touch(5, 62);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
    CHECK(rig.slotsOn(2) == "D-2 - - -");
    CHECK(rig.tracksHeard() == "1 2 3 4");
    CHECK(rig.cursor() == "1:2");
    rig.goTo(3000);
    for (const int finger : {1, 3, 4})
        rig.lift(finger); // They do not count for the new chord.
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.tracksHeard() == "2");
    rig.lift(5);
    CHECK(rig.cursor() == "1:3");
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("a key that is held while others are tapped is one chord with them, and keys that are added one by one")
{
    MelodyRig rig;
    rig.play({{48, 1000, 3000}, {52, 1300, 1400}, {55, 1600, 1620}, {59, 2950, 2990}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);

    MelodyRig slow;
    slow.play({{48, 1000, 3000}, {52, 1300, 3010}, {55, 1600, 3020}});
    CHECK(slow.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(slow.undoAll() == 1);
}

TEST_CASE("tapped keys that overlap each other are a melody over the held key")
{
    MelodyRig rig;
    rig.play({{48, 1000, 5000}, {52, 1300, 1620}, {55, 1600, 1920}, {53, 1900, 2200}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
    CHECK(rig.slotsOn(2) == "G-1 - - -");
    CHECK(rig.slotsOn(3) == "F-1 - - -");
    CHECK(rig.cursor() == "1:4"); // The held key does not count any more.
}

TEST_CASE("a tapped key belongs to the chord before, and only what comes after it is next")
{
    MelodyRig overlapping;
    overlapping.play({{48, 1000, 5000}, {52, 1300, 1380}, {55, 1360, 1700}});
    CHECK(overlapping.slotsOn(1) == "C-1 E-1 - -");
    CHECK(overlapping.slotsOn(2) == "G-1 - - -");

    MelodyRig tapped;
    tapped.play({{48, 1000, 1400}, {52, 1300, 1320}, {55, 1380, 1700}});
    CHECK(tapped.slotsOn(1) == "C-1 E-1 - -");
    CHECK(tapped.slotsOn(2) == "G-1 - - -");

    MelodyRig later;
    later.play({{48, 1000, 1390}, {52, 1300, 1400}, {55, 1360, 1700}});
    CHECK(later.slotsOn(1) == "C-1 - - -");
    CHECK(later.slotsOn(2) == "E-1 - - -");
    CHECK(later.slotsOn(3) == "G-1 - - -");
}

TEST_CASE("a tapped key does not hold up the end of its chord")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1300);
    rig.touch(2, 52);
    rig.goTo(1360);
    rig.touch(3, 55);
    rig.goTo(1380);
    rig.lift(3); // E still waits, so G does too.
    CHECK(rig.letTimePass([&rig] { return rig.slotsOn(1) == "C-1 E-1 G-1 -"; }));
    rig.letGoOfFingers(2);
    CHECK(rig.cursor() == "1:2");
}

TEST_CASE("keys that come together stay together when there are too many for the older chord")
{
    MelodyRig rig;
    rig.play({{48, 1000, 1500},
              {52, 1000, 1610},
              {55, 1000, 1610},
              {50, 1600, 2000},
              {53, 1600, 2000},
              {57, 1610, 2000},
              {60, 1610, 2000}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "D-1 F-1 A-1 C-2");
    CHECK(rig.cursor() == "1:3");
}

TEST_CASE("quick taps over held keys are all written, also when there are more than a chord can have")
{
    MelodyRig rig;
    rig.play(
        {{48, 1000, 3000}, {50, 1000, 3000}, {52, 1300, 1315}, {53, 1300, 1600}, {55, 1380, 1500}, {57, 1460, 1560}});
    CHECK(rig.notesWritten() == 6);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("a pitch comes again while its old key is still down, and leaves the track to the key that has it now")
{
    MelodyRig rig;
    rig.app.workspace.setWriting(false);
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1900);
    rig.touch(5, 62);
    rig.touch(6, 64);
    rig.goTo(1950);
    rig.lift(1); // D is on track 1 now, and the new E has taken track 2 from the old one.
    rig.goTo(2050);
    rig.touch(7, 52);
    rig.goTo(3000);
    for (const int finger : {2, 3, 4, 5, 7})
        rig.lift(finger);
    CHECK(rig.tracksHeard() == "2");
    rig.lift(6);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("a pitch that is tapped twice beside another key takes no place from it")
{
    MelodyRig rig;
    rig.play({{60, 1000, 3000}, {64, 1000, 3000}, {57, 1605, 1620}, {55, 1610, 1730}, {57, 1655, 1750}});
    CHECK(rig.slotsOn(1) == "G-1 A-1 C-2 E-2");
    CHECK(rig.notesWritten() == 4);
}

TEST_CASE("a tapped key belongs to the chord before, and the note after it ends when its key is up")
{
    MelodyRig rig;
    rig.play({{48, 1000, 2050}, {52, 1930, 2100}, {55, 1985, 1995}, {59, 2036, 2060}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "B-1 - - -");
    CHECK(rig.cursor() == "1:3");
}

TEST_CASE("two keys, one after the other, that begin while four are held sound and are written")
{
    for (const bool isWriting : {true, false}) {
        CAPTURE(isWriting);
        MelodyRig rig;
        rig.app.workspace.setWriting(isWriting);
        rig.goTo(1000);
        rig.holdFingers(4);
        rig.goTo(1960);
        rig.touch(5, 62);
        rig.goTo(2020);
        rig.touch(6, 53);
        rig.goTo(2030);
        rig.letGoOfFingers(4);
        CHECK(rig.countOfTracksHeard() == 2);
        CHECK(rig.keysDown() == "F-1 D-2");
        if (isWriting)
            CHECK(rig.letTimePass([&rig] { return rig.slotsOn(2) == "F-1 D-2 - -"; }));
        rig.goTo(4000);
        rig.lift(5);
        rig.lift(6);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.notesWritten() == (isWriting ? 6 : 0));
    }
}

TEST_CASE("while four keys are held, tapped keys beside them do not end their chord")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1300);
    rig.touch(5, 62);
    rig.touch(6, 64);
    rig.goTo(1320);
    rig.lift(5);
    rig.goTo(1390);
    rig.touch(7, 65);
    CHECK(rig.cursor() == "1:1");
    CHECK(rig.keysDown().startsWith("C-1 E-1 G-1 B-1"));
    CHECK(rig.letTimePass([&rig] { return rig.keysDown() == "C-1 E-1 G-1 B-1"; }));
    CHECK(rig.notesWritten() == 4);
}

TEST_CASE("a chord that is rolled slowly and let go quickly is torn, but not when it is held")
{
    MelodyRig quick;
    quick.play({{48, 1000, 1200}, {52, 1060, 1200}, {55, 1120, 1200}});
    CHECK(quick.slotsOn(1) == "C-1 E-1 - -");
    CHECK(quick.slotsOn(2) == "G-1 - - -");
    MelodyRig held;
    held.play({{48, 1000, 1300}, {52, 1060, 1300}, {55, 1120, 1300}});
    CHECK(held.slotsOn(1) == "C-1 E-1 G-1 -");
}

TEST_CASE("a key that may be the next note is heard at once and written when it is known where it belongs")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "1 2");
    CHECK(rig.keysDown() == "C-1 E-1");
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.letTimePass([&rig] { return rig.slotsOn(1) == "C-1 E-1 - -"; }));
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(1);
    CHECK(rig.slotsOn(2) == "- - - -");
    rig.lift(2);
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE(
    "after a moment in which the screen was busy, a key that went up in it is heard of before a waiting key settles")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    rig.goTo(1900);
    const auto lookOnce = [] {
        juce::Thread::sleep(20);
        juce::Timer::callPendingTimersSynchronously();
    };
    lookOnce();
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    lookOnce();
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
}

TEST_CASE("a key that is tapped while others are held ends when it goes up")
{
    for (const auto& [isWriting, held, length] : {std::tuple{true, 1, 40},
                                                  {true, 1, 100},
                                                  {true, 1, 115},
                                                  {true, 1, 500},
                                                  {true, 4, 40},
                                                  {true, 4, 115},
                                                  {false, 1, 40},
                                                  {false, 1, 100},
                                                  {false, 1, 115},
                                                  {false, 1, 500},
                                                  {false, 4, 40},
                                                  {false, 4, 115}}) {
        CAPTURE(isWriting);
        CAPTURE(held);
        CAPTURE(length);
        MelodyRig rig;
        rig.app.workspace.setWriting(isWriting);
        rig.goTo(1000);
        rig.holdFingers(held);
        const auto before = rig.tracksHeard();
        rig.goTo(1300);
        rig.touch(5, 62);
        CHECK(rig.countOfTracksHeard() == std::min(held + 1, 4));
        rig.goTo(1300 + length);
        rig.lift(5);
        CHECK(rig.tracksHeard() == before);
        rig.goTo(2000);
        rig.letGoOfFingers(held);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.notesWritten() == (isWriting ? std::min(held + 1, 4) : 0));
    }
}

TEST_CASE("a key with no instrument decides nothing about a key that waits")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.goTo(1520);
    rig.touch(3, 53); // A new one, and one that slides.
    rig.touch(1, 50);
    CHECK(rig.keysDown() == "C-1 E-1");
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    rig.goTo(1540);
    rig.lift(1);
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.slotsOn(2) == "E-1 - - -");
    rig.lift(2);
    CHECK(rig.cursor() == "1:3");
}

TEST_CASE("a finger whose key was one too many plays the next melody like any other")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1500);
    rig.touch(5, 62);
    CHECK(rig.letTimePass([&rig] { return !rig.keysDown().contains("D-2"); }));
    rig.letGoOfFingers(5);
    rig.goTo(4000);
    rig.touch(1, 48);
    rig.goTo(4500);
    rig.touch(5, 52);
    rig.goTo(4540);
    rig.lift(1);
    CHECK(rig.slotsOn(2) == "C-1 - - -");
    CHECK(rig.slotsOn(3) == "E-1 - - -");
}

TEST_CASE("with Auto step off, each note of a melody writes over the one before, as single keys do")
{
    MelodyRig rig(false);
    rig.putBass();
    rig.play({{48, 1000, 1530}, {52, 1500, 2030}, {55, 2000, 2500}}, [&rig](int) { CHECK(rig.isBassWhole()); });
    CHECK(rig.slotsOn(1) == "G-1 C-0 - -");
    CHECK(rig.cursor() == "1:1");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(1) == "E-1 C-0 - -");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(1) == "C-1 C-0 - -");
}

TEST_CASE("in a melody of chords, the selection fits each chord when the next one begins, and the last when it is up")
{
    for (const bool hasAutoStep : {true, false}) {
        CAPTURE(hasAutoStep);
        MelodyRig rig(hasAutoStep);
        const auto tall = [&](int tracks, int step) {
            return SlotRect{.track = 0, .step = hasAutoStep ? step : 0, .tracks = tracks, .steps = 1};
        };
        rig.play({{48, 1000, 1540}, {52, 1005, 1545}, {55, 1010, 1550}, {53, 1500, 2030}, {57, 2000, 2500}},
                 [&rig, &tall](int keysDown) {
                     if (rig.clock.time_since_epoch() < std::chrono::milliseconds{1540})
                         CHECK(rig.app.workspace.selection() == tall(1, 0));
                     else if (rig.clock.time_since_epoch() == std::chrono::milliseconds{1550})
                         CHECK(rig.app.workspace.selection() == tall(3, 1)); // F is held, and C, E and G are over.
                     else if (keysDown == 0)
                         CHECK(rig.app.workspace.selection() == tall(1, 3));
                 });
    }
}

TEST_CASE("a chord that is struck again while one finger is still down is two chords")
{
    MelodyRig rig;
    rig.play(
        {{48, 1000, 1500}, {52, 1005, 1510}, {55, 1010, 1565}, {48, 1560, 2000}, {52, 1570, 2000}, {55, 1580, 2000}});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "C-1 E-1 G-1 -");
    CHECK(rig.notesWritten() == 6);
}

TEST_CASE("a keyboard that sends every key twice writes the same melody and the same chords")
{
    const auto twice = [](const std::vector<Played>& keys) {
        std::vector<Played> all;
        for (const Played& key : keys)
            for (const int later : {0, 1})
                all.push_back({key.pitch, key.down + later, key.up + later});
        return all;
    };
    MelodyRig rig;
    const auto keys = melody(8, 200, 30);
    rig.play(twice(keys), [&rig](int keysDown) { CHECK((rig.countOfTracksHeard() > 0) == (keysDown > 0)); });
    for (int step = 1; step <= 8; ++step)
        CHECK(rig.slotsOn(step) == nameOf(keys.at(static_cast<std::size_t>(step - 1))) + " - - -");
    CHECK(rig.notesWritten() == 8);

    MelodyRig chords;
    chords.play(twice(twoChords(40, 10, 10)));
    CHECK(chords.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(chords.slotsOn(2) == "F-1 A-1 C-2 -");
}

TEST_CASE("while the song plays, a melody without gaps is written as without it, and the song never misses a note")
{
    MelodyRig rig;
    rig.putBass();
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    const auto keys = melody(8, 200, 60);
    rig.play(keys, [&rig](int) {
        rig.runSteps(1);
        CHECK(rig.isBassWhole());
    });
    for (int step = 1; step <= 8; ++step)
        CHECK(rig.slotsOn(step) == nameOf(keys.at(static_cast<std::size_t>(step - 1))) + " C-0 - -");
}

TEST_CASE("what ends a chord takes a waiting key with it")
{
    const auto wait = [](MelodyRig& rig) {
        rig.goTo(1000);
        rig.touch(1, 48);
        rig.goTo(1500);
        rig.touch(2, 52);
        REQUIRE(rig.slotsOn(1) == "C-1 - - -");
        rig.goTo(1510);
    };
    const std::vector<std::pair<const char*, std::function<void(MelodyRig&)>>> events{
        {"cursor", [](auto& rig) { rig.cursorOn(1, 9); }},
        {"Write", [](auto& rig) { rig.app.workspace.setWriting(false); }},
        {"Stop note", [](auto& rig) { rig.app.workspace.enterStop(); }},
        {"window", [](auto& rig) { goBehind(rig); }},
        {"Stop", [](auto& rig) { playAndStop(rig); }},
        {"other keys", [](auto& rig) { swapKeys(rig); }},
        {"a drag on the grid", [](auto& rig) { rig.app.workspace.setDragging(true); }},
        {"a slide", [](auto& rig) { rig.touch(2, 53); }}};
    for (const auto& [name, event] : events) {
        CAPTURE(name);
        MelodyRig rig;
        wait(rig);
        event(rig);
        CHECK(rig.slotsOn(1) == (std::string(name) == "a slide" ? "C-1 F-1 - -" : "C-1 E-1 - -"));
        rig.goTo(1520);
        rig.lift(1);
        rig.lift(2);
        CHECK(rig.notesWritten() == 2);
        CHECK(rig.tracksHeard() == "");
    }
}

TEST_CASE("a change of velocity decides nothing about a waiting key, which keeps the velocity of its press")
{
    for (const bool isNextNote : {true, false}) {
        CAPTURE(isNextNote);
        MelodyRig rig;
        rig.goTo(1000);
        rig.touch(1, 48);
        rig.goTo(1500);
        rig.touch(2, 52);
        rig.app.workspace.setVelocity(Velocity(40));
        CHECK(rig.app.workspace.hasWaitingKeys());
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        rig.goTo(isNextNote ? 1550 : 1700);
        rig.lift(1);
        REQUIRE(rig.slotsOn(1) == (isNextNote ? "C-1 - - -" : "C-1 E-1 - -"));
        REQUIRE(rig.slotsOn(2) == (isNextNote ? "E-1 - - -" : "- - - -"));
        rig.lift(2);
        CHECK(rig.cursor() == (isNextNote ? "1:3" : "1:2"));
        CHECK(rig.noteAt(0, 0)->velocity == Velocity(40));
        CHECK((isNextNote ? rig.noteAt(0, 1) : rig.noteAt(1, 0))->velocity == Velocity(127));
        CHECK(rig.undoAll() == 3);
    }
}

TEST_CASE("Undo takes out a waiting key with its chord, and another song never gets it")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    SUBCASE("Undo")
    {
        rig.app.workspace.undo();
        CHECK(rig.notesWritten() == 0);
        rig.app.workspace.redo();
        CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
    }
    SUBCASE("another song")
    {
        openAnotherSong(rig);
        rig.goTo(1510);
        rig.letGoOfFingers(2);
        CHECK(rig.notesWritten() == 0);
    }
}

TEST_CASE("the piano's letters write a melody as fingers do")
{
    MelodyRig rig;
    int time = 1000;
    rig.goTo(time);
    rig.press('Z');
    for (const char* pair : {"ZX", "XC", "CV"}) {
        rig.goTo(time += 300);
        rig.press(pair[1]);
        rig.goTo(time + 40);
        rig.letGoOf(pair[0]);
    }
    rig.goTo(time + 500);
    rig.letGoOf('V');
    for (int step = 1; step <= 4; ++step)
        CHECK(rig.slotsOn(step).endsWith(" - - -"));
    CHECK(rig.notesWritten() == 4);
    CHECK(rig.cursor() == "1:5");
}

TEST_CASE("Cut takes a waiting key with it, so that Paste brings back the whole chord")
{
    MelodyRig rig;
    rig.app.workspace.select({.track = 0, .step = 0, .tracks = 2, .steps = 1});
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1500);
    rig.touch(2, 52);
    REQUIRE(rig.slotsOn(1) == "C-1 - - -"); // The second one still waits.
    rig.goTo(1510);
    rig.app.workspace.cut();
    CHECK(rig.slotsOn(1) == "- - - -");
    rig.letGoOfFingers(2);
    rig.cursorOn(1, 9);
    rig.app.workspace.paste();
    CHECK(rig.slotsOn(9) == "C-1 E-1 - -");
}

TEST_CASE("a key that was only tapped belongs to the chord before, also when the next note is down by then")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1930);
    rig.touch(2, 52);
    rig.goTo(1985);
    rig.touch(3, 55);
    rig.goTo(1995);
    rig.lift(3);
    rig.goTo(2036);
    rig.touch(4, 59);
    rig.goTo(2050);
    rig.lift(1);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "B-1 - - -");
    CHECK(rig.cursor() == "1:2"); // The key of the last note is still down.
    rig.goTo(2055);
    rig.touch(5, 62);
    CHECK(rig.slotsOn(2) == "B-1 D-2 - -");
    rig.lift(2);
    rig.lift(4);
    rig.lift(5);
    CHECK(rig.cursor() == "1:3");
}

TEST_CASE("a key that comes right after a finger has slid is one more note of the new chord")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.touch(1, 48);
    rig.goTo(1200);
    rig.touch(1, 50); // The finger slides.
    rig.goTo(1210);
    rig.touch(2, 52);
    rig.goTo(1220);
    rig.lift(1);
    rig.goTo(1500);
    rig.lift(2);
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.slotsOn(2) == "D-1 E-1 - -");
    CHECK(rig.cursor() == "1:3");
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("a finger whose key was one too many stays silent when it slides onto a key that is held")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(4);
    rig.goTo(1500);
    rig.touch(5, 62);
    rig.goTo(1520);
    rig.touch(5, 48); // On the key of the first finger.
    rig.goTo(1800);
    rig.letGoOfFingers(4);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.cursor() == "1:2");
    rig.lift(5);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
}

TEST_CASE("a refused excess finger leaves the waiting key before it on the next step")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(3);
    rig.goTo(1500);
    rig.touch(4, 59);
    rig.goTo(1510);
    rig.touch(5, 62);
    rig.goTo(1520);
    rig.touch(5, 48); // Refused: the fifth finger slides onto the first key.
    rig.goTo(1540);
    rig.lift(1);
    rig.goTo(1600);
    rig.lift(2);
    rig.lift(3);
    rig.lift(4);
    rig.lift(5);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "B-1 - - -");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "- - - -");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(1) == "- - - -");
    rig.app.workspace.redo();
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(2) == "- - - -");
    rig.app.workspace.redo();
    CHECK(rig.slotsOn(2) == "B-1 - - -");
}

TEST_CASE("a refused excess finger does not join the next chord when it slides in the same group")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(3);
    rig.goTo(1500);
    rig.touch(4, 59);
    rig.goTo(1510);
    rig.touch(5, 62);
    rig.goTo(1520);
    rig.touch(5, 48); // Refused: the fifth finger slides onto the first key.
    rig.goTo(1540);
    rig.lift(1);
    rig.goTo(1600);
    rig.lift(2);
    rig.lift(3);
    rig.lift(4);
    rig.lift(5);
    for (int step = 1; step <= 4; ++step)
        CHECK_FALSE(rig.slotsOn(step).contains("D-2"));
}

TEST_CASE("a refused excess finger in a later group stays out of the next chord")
{
    MelodyRig rig;
    rig.goTo(1000);
    rig.holdFingers(3);
    rig.goTo(1400);
    rig.touch(4, 59);
    rig.goTo(1460);
    rig.touch(5, 62);
    rig.goTo(1470);
    rig.touch(5, 48); // Refused: the fifth finger slides onto the first key.
    rig.goTo(1480);
    rig.lift(1);
    rig.goTo(1600);
    rig.lift(2);
    rig.lift(3);
    rig.lift(4);
    rig.lift(5);
    for (int step = 1; step <= 4; ++step)
        CHECK_FALSE(rig.slotsOn(step).contains("D-2"));
}

TEST_CASE("a waiting key that is up is not found by its pitch")
{
    WaitingKeys keys;
    const auto at = [](int milliseconds) {
        return WaitingKeys::Time{std::chrono::milliseconds{milliseconds}};
    };
    const Note c{.pitch = Pitch(60)};
    REQUIRE(keys.press({.press = Press{1}, .note = c}, at(0), true));
    REQUIRE(keys.press({.press = Press{2}, .note = c}, at(10), true));
    keys.letGo(Press{1}, at(20));
    CHECK(keys.keyWith(Pitch(60)) == Press{2});
}

TEST_CASE("choosing another scale does not decide a waiting key")
{
    for (const bool withLetters : {true, false}) {
        CAPTURE(withLetters);
        MelodyRig rig;
        rig.app.toggles.setComputerKeysPlayNotes(withLetters);
        rig.goTo(1000);
        rig.touch(1, 48);
        rig.goTo(1500);
        rig.touch(2, 52);
        REQUIRE(rig.slotsOn(1) == "C-1 - - -");
        rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        rig.goTo(1510);
        rig.lift(1);
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        CHECK(rig.slotsOn(2) == "E-1 - - -");
        rig.lift(2);
        CHECK(rig.tracksHeard() == "");
    }
}

TEST_CASE("random keys with moving pauses end in a clean song and leave every written key once")
{
    constexpr int sequenceCount = 160;
    const std::array pitches{Pitch(36), Pitch(48), Pitch(52), Pitch(55), Pitch(59),
                            Pitch(62), Pitch(67), Pitch(72), Pitch(76), Pitch(79), Pitch(84)};
    constexpr std::array pauses{0, 10, 30, 49, 50, 51, 70, 90, 99, 100, 101, 140};
    MelodyRig rig;
    std::mt19937 random(20261226);
    const auto next = [&random](int count) { return static_cast<int>(random() % static_cast<unsigned>(count)); };
    struct Refused final : Workspace::Listener {
        void keyStaysSilent(Press press) override { presses.push_back(press); }
        std::vector<Press> presses;
    } refused;
    rig.app.workspace.addListener(&refused);
    struct Held {
        Press press;
        Pitch pitch;
    };
    std::array<std::optional<Held>, 5> held;
    std::vector<std::pair<Press, Pitch>> accepted;
    std::string trace;

    for (int sequence = 0; sequence < sequenceCount; ++sequence) {
        trace = "sequence " + std::to_string(sequence) + ":";
        held.fill(std::nullopt);
        accepted.clear();
        refused.presses.clear();
        Song song = songWithFourPatterns();
        song.tempo = Tempo(280);
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.goTo(1000);
        const int actionCount = 4 + next(5);
        std::vector<Pitch> usedInSequence;
        for (int action = 0; action < actionCount; ++action) {
            const int pause = pauses.at(static_cast<std::size_t>(next(static_cast<int>(pauses.size()))));
            rig.clock += std::chrono::milliseconds{pause};
            trace += " +" + std::to_string(pause);
            std::vector<int> active;
            for (int at = 0; at < static_cast<int>(held.size()); ++at)
                if (held.at(static_cast<std::size_t>(at)))
                    active.push_back(at);
            int choice = next(5);
            if (active.empty() && (choice == 1 || choice == 2))
                choice = 0;
            if (choice == 2 && active.size() != 1)
                choice = active.empty() ? 0 : 1;
            switch (choice) {
            case 0: { // A key goes down.
                std::vector<int> free;
                for (int at = 0; at < static_cast<int>(held.size()); ++at)
                    if (!held.at(static_cast<std::size_t>(at)))
                        free.push_back(at);
                if (free.empty())
                    break;
                std::vector<Pitch> used;
                for (const int at : active)
                    used.push_back(held.at(static_cast<std::size_t>(at))->pitch);
                std::vector<Pitch> choices;
                for (const Pitch pitch : pitches)
                    if (std::ranges::find(used, pitch) == used.end() &&
                        std::ranges::find(usedInSequence, pitch) == usedInSequence.end())
                        choices.push_back(pitch);
                if (choices.empty())
                    break;
                const Pitch pitch = choices.at(static_cast<std::size_t>(next(static_cast<int>(choices.size()))));
                const Press press = rig.app.workspace.pressKey(pitch);
                trace += " press " + std::to_string(pitch.value()) + ";";
                if (press != Press::none)
                    usedInSequence.push_back(pitch);
                if (press != Press::none) {
                    held.at(static_cast<std::size_t>(free.front())) = Held{.press = press, .pitch = pitch};
                    accepted.emplace_back(press, pitch);
                }
                break;
            }
            case 1: { // A key goes up.
                const int at = active.at(static_cast<std::size_t>(next(static_cast<int>(active.size()))));
                const Held old = *held.at(static_cast<std::size_t>(at));
                trace += " let go " + std::to_string(old.pitch.value()) + ";";
                rig.app.workspace.letGo(old.press);
                held.at(static_cast<std::size_t>(at)).reset();
                break;
            }
            case 2: { // One finger slides to another key.
                const int at = active.front();
                const Held old = *held.at(static_cast<std::size_t>(at));
                std::vector<Pitch> choices;
                for (const Pitch pitch : pitches)
                    if (pitch != old.pitch)
                        choices.push_back(pitch);
                const Pitch pitch = choices.at(static_cast<std::size_t>(next(static_cast<int>(choices.size()))));
                trace += " slide " + std::to_string(old.pitch.value()) + " to " + std::to_string(pitch.value()) + ";";
                const Press press = rig.app.workspace.pressKey(pitch, old.press);
                rig.app.workspace.letGo(old.press);
                if (press == old.press)
                    break; // A key with no instrument: the finger stays on the key it came from.
                held.at(static_cast<std::size_t>(at)).reset();
                if (press != Press::none) {
                    held.at(static_cast<std::size_t>(at)) = Held{.press = press, .pitch = pitch};
                    accepted.emplace_back(press, pitch);
                    usedInSequence.push_back(pitch);
                }
                break;
            }
            case 3: { // Choose an instrument that exists, or one that does not.
                const InstrumentNumber chosen = next(2) == 0 ? InstrumentNumber(1) : InstrumentNumber(9);
                trace += " instrument " + std::to_string(chosen.value()) + ";";
                rig.app.workspace.setInstrument(chosen);
                break;
            }
            default: { // Move onto the next step, which may hear its notes.
                if (next(3) == 0) {
                    trace += " step;";
                    rig.app.workspace.stepForward();
                }
                break;
            }
            }
        }
        for (int at = 0; at < static_cast<int>(held.size()); ++at) {
            if (!held.at(static_cast<std::size_t>(at)))
                continue;
            trace += " up" + std::to_string(held.at(static_cast<std::size_t>(at))->pitch.value());
            rig.app.workspace.letGo(held.at(static_cast<std::size_t>(at))->press);
            held.at(static_cast<std::size_t>(at)).reset();
        }
        trace += ";";
        CAPTURE(trace);
        CHECK_FALSE(rig.app.workspace.hasWaitingKeys());
        CHECK_FALSE(rig.app.workspace.hasOpenChord());
        CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());

        // Cut and Paste one written note back where it was.
        std::vector<SlotPosition> notes;
        const SlotGrid grid = rig.app.workspace.shownSlots();
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                if (std::holds_alternative<Note>(grid.at({track, step})))
                    notes.push_back({track, step});
        if (!notes.empty() && next(2) == 0) {
            const SlotPosition slot = notes.at(static_cast<std::size_t>(next(static_cast<int>(notes.size()))));
            rig.app.workspace.select(SlotRect::single(slot));
            rig.app.workspace.cut();
            rig.app.workspace.paste();
            CHECK(std::holds_alternative<Note>(rig.app.workspace.shownSlots().at(slot)));
        }

        // Hear a note of a step for its beat, and let the preview end by itself.
        if (!notes.empty() && next(5) == 0) {
            const SlotPosition slot = notes.at(static_cast<std::size_t>(next(static_cast<int>(notes.size()))));
            rig.app.toggles.set(Toggle::hearStep, true);
            rig.app.workspace.select(SlotRect::single(slot));
            rig.app.workspace.stepBack();
            rig.app.workspace.stepForward();
            Rig::waitForTimers(700);
        }
        CAPTURE(trace);
        CHECK_FALSE(rig.app.workspace.hasWaitingKeys());
        CHECK_FALSE(rig.app.workspace.hasOpenChord());
        CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());

        std::vector<int> written;
        const SlotGrid endGrid = rig.app.workspace.shownSlots();
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                if (const auto* note = std::get_if<Note>(&endGrid.at({track, step})))
                    written.push_back(note->pitch.value());
        std::vector<int> expected;
        for (const auto& [press, pitch] : accepted)
            if (std::ranges::find(refused.presses, press) == refused.presses.end())
                expected.push_back(pitch.value());
        std::ranges::sort(written);
        std::ranges::sort(expected);
        CAPTURE(written);
        CAPTURE(expected);
        CHECK(written == expected);
    }
    rig.app.workspace.removeListener(&refused);
}
