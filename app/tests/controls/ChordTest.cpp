#include "../Messages.h"
#include "HeldLetters.h"

#include "core/edit/InstrumentCommands.h"
#include "core/edit/SongCommands.h"
#include "keyboard/TwoRowLayout.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

using Source = juce::MouseInputSource::InputSourceType;

/// C-1, E-1, G-1, B-1 and D-2. All of them are in view at the start.
constexpr std::array chord{48, 52, 55, 59, 62};

/// The keys with Write off, in a window. Fingers count from 1, and so do tracks, as on the screen.
struct ChordRig : HeldLetters {
    explicit ChordRig(bool withTwoRows = true) : HeldLetters(withTwoRows)
    {
        isGerman = false;
        window.setWantsKeyboardFocus(true); // As the real one does.
        window.grabKeyboardFocus();
    }

    ~ChordRig() // JUCE has one mouse for all windows, so it must not stay down for the next test.
    {
        for (const auto& used : places)
            window.release(keys(), time += 100, used.second, used.first);
    }

    bool hasTwoRows() { return app.toggles.isOn(Toggle::twoRowKeyboard); }
    Piano& keys() { return find<Piano>(area, hasTwoRows() ? "Two rows of keys" : "Piano keys"); }
    void cursorOnTrack(int track) { app.workspace.tapSlot({track - 1, 0}); }

    /// A finger comes down on a key, or slides there.
    void touch(int finger, int pitch) { keys().touch(finger, Pitch(pitch)); }
    void lift(int finger) { keys().lift(finger); }
    void holdFingers(int count)
    {
        for (int finger = 1; finger <= count; ++finger)
            touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
    }

    /// The mouse goes down on a key, or slides there. In the two rows, that is a key of the bottom row.
    void mouseOn(int pitch, Source source = Source::mouse)
    {
        window.press(keys(), time += 1000, places[source] = fromMiddle(pitch), source);
    }
    void mouseUp(Source source = Source::mouse) { window.release(keys(), time += 100, places[source], source); }

    /// The tracks that sound now, such as "1 2 4".
    juce::String tracksHeard()
    {
        runSteps(1); // By then, what was let go has faded.
        app.engine.takeLevels();
        run(1000);
        const auto levels = app.engine.takeLevels();
        juce::StringArray heard;
        for (int track = 1; track <= trackCount; ++track)
            if (levels.tracks.at(static_cast<std::size_t>(track - 1)) > silent)
                heard.add(juce::String(track));
        return heard.joinIntoString(" ");
    }

    /// The keys that are drawn as held, from the lowest on, such as "C-1 E-1".
    juce::String keysDown()
    {
        const auto picture = pictureOfKeys();
        const TwoRowLayout twoRows;
        const PianoLayout onePiano;
        const KeyLayout& layout = hasTwoRows() ? static_cast<const KeyLayout&>(twoRows) : onePiano;
        std::map<int, int> pixels; // Of each key.
        for (const int y : {6, picture.getHeight() - 6})
            for (int x = 0; x < picture.getWidth(); ++x)
                if (picture.getPixelAt(x, y) == look::colour::active)
                    if (const auto key =
                            layout.keyAt(juce::Point{x, y}.toFloat(), keys().firstKey(), picture.getBounds().toFloat()))
                        ++pixels[key->pitch.value()];
        juce::StringArray names;
        for (const auto& [pitch, count] : pixels)
            if (count > 2) // Or it is only the edge of its neighbour.
                names.add(piano::nameOf(Pitch(pitch)));
        return names.joinIntoString(" ");
    }

    int notesWritten()
    {
        deliverChanges();
        int notes = 0;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                notes += noteAt(track, step) != nullptr ? 1 : 0;
        return notes;
    }

private:
    juce::Point<int> fromMiddle(int pitch)
    {
        const auto place = keys().getLocalBounds().toFloat();
        const Pitch first = keys().firstKey();
        const float width = place.getWidth() / 25.0f;
        const auto key =
            hasTwoRows() ? place.withWidth(width).translated(static_cast<float>(pitch - first.value() + 1) * width, 0)
                         : piano::keyBounds(Pitch(pitch), piano::whiteKeyOf(first), 14, place);
        return key.getCentre().withY(key.getBottom() - 5).roundToInt() - keys().getLocalBounds().getCentre();
    }

    juce::int64 time = 1000;
    std::map<Source, juce::Point<int>> places;
};

/// The notes in one second of sound that consists of sine waves, measured by their frequencies. A note that is out of
/// tune by more than 2 cents gets a question mark.
juce::String notesIn(const std::vector<float>& sound)
{
    constexpr int lowest = 60;
    constexpr int highest = 500;      // In Hz, so at least an octave more than the chord on both sides.
    constexpr std::size_t apart = 16; // Enough for sine waves up to 1500 Hz.
    std::vector<double> strengths;
    for (int frequency = lowest; frequency <= highest; ++frequency) {
        double real = 0;
        double imaginary = 0;
        for (std::size_t frame = 0; frame < sound.size(); frame += apart) {
            const double angle = 2 * std::numbers::pi * static_cast<double>(frame) / static_cast<double>(sound.size());
            // The Blackman-Harris window: a sine wave shows within 4 Hz of its frequency and nowhere else.
            const double window =
                0.35875 - 0.48829 * std::cos(angle) + 0.14128 * std::cos(2 * angle) - 0.01168 * std::cos(3 * angle);
            const double sample = window * static_cast<double>(sound[frame]);
            real += sample * std::cos(frequency * angle);
            imaginary += sample * std::sin(frequency * angle);
        }
        strengths.push_back(std::hypot(real, imaginary));
    }

    const double loudest = *std::ranges::max_element(strengths);
    juce::StringArray notes;
    for (std::size_t place = 1; place + 1 < strengths.size(); ++place) {
        const double here = strengths[place];
        if (here < loudest / 100 || here < strengths[place - 1] || here <= strengths[place + 1])
            continue;
        const double left = std::log(strengths[place - 1] / here);
        const double right = std::log(strengths[place + 1] / here);
        const double top = (left - right) / (left + right) / 2; // Of the curve through these three.
        const double pitch = 69 + 12 * std::log2((lowest + static_cast<double>(place) + top) / 440);
        const int nearest = juce::roundToInt(pitch);
        notes.add(piano::nameOf(Pitch(nearest)) + (std::abs(pitch - nearest) > 0.02 ? "?" : ""));
    }
    return notes.joinIntoString(" ");
}

} // namespace

TEST_CASE("held keys sound together, each on a track of its own from the cursor's on, round the 4 tracks of its row")
{
    struct Case {
        int cursor;
        std::array<const char*, 5> heard; // With 1 to 5 keys.
    };
    for (const Case& now :
         {Case{1, {"1", "1 2", "1 2 3", "1 2 3 4", "1 2 3 4"}}, Case{4, {"4", "1 4", "1 2 4", "1 2 3 4", "1 2 3 4"}},
          Case{6, {"6", "6 7", "6 7 8", "5 6 7 8", "5 6 7 8"}},
          Case{13, {"13", "13 14", "13 14 15", "13 14 15 16", "13 14 15 16"}},
          Case{16, {"16", "13 16", "13 14 16", "13 14 15 16", "13 14 15 16"}}})
        for (const bool hasTwoRows : {true, false})
            for (const bool byLetters : {true, false}) {
                CAPTURE(now.cursor);
                CAPTURE(hasTwoRows);
                CAPTURE(byLetters);
                ChordRig rig(hasTwoRows);
                rig.cursorOnTrack(now.cursor);
                for (std::size_t key = 0; key < now.heard.size(); ++key) {
                    if (byLetters)
                        rig.press("ASDFG"[key]);
                    else
                        rig.touch(static_cast<int>(key) + 1, chord.at(key));
                    CHECK(rig.tracksHeard() == now.heard.at(key));
                }
            }
}

TEST_CASE("Z, A and F on the two rows sound as C major, and each of them can be let go of alone")
{
    const auto record = [](ChordRig& rig) {
        rig.runSteps(2); // Until the start of the notes and what was let go is over.
        std::vector<float> left(static_cast<std::size_t>(Rig::sampleRate));
        std::vector<float> right(left.size());
        rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
        return left;
    };
    struct Case {
        char letGo;
        const char* left;
    };
    for (const Case& now : {Case{'Z', "E-1 G-1"}, Case{'A', "C-1 G-1"}, Case{'F', "C-1 E-1"}}) {
        CAPTURE(now.letGo);
        ChordRig rig;
        REQUIRE(rig.app.editor.apply(addInstrument({.name = "Sine", .controls = {{"waveform", "sine"}}})).ok());
        rig.app.workspace.setInstrument(InstrumentNumber(2)); // All three have to use it, or there are more tones.
        for (const char letter : {'Z', 'A', 'F'})
            rig.press(letter);
        CHECK(notesIn(record(rig)) == "C-1 E-1 G-1");
        CHECK(rig.keysDown() == "C-1 E-1 G-1");
        rig.letGoOf(now.letGo);
        CHECK(notesIn(record(rig)) == now.left);
        CHECK(rig.keysDown() == now.left);
    }
}

TEST_CASE("letting go of the keys of a chord ends one note each, in every order")
{
    std::array order{1, 2, 3, 4};
    do
        for (const bool byLetters : {true, false}) {
            CAPTURE(byLetters);
            ChordRig rig;
            for (int key = 1; key <= 4; ++key)
                byLetters ? rig.press("ASDF"[key - 1]) : rig.touch(key, chord.at(static_cast<std::size_t>(key - 1)));
            juce::StringArray left{"1", "2", "3", "4"};
            for (const int key : order) {
                CAPTURE(key);
                byLetters ? rig.letGoOf("ASDF"[key - 1]) : rig.lift(key);
                left.removeString(juce::String(key));
                CHECK(rig.tracksHeard() == left.joinIntoString(" "));
            }
        }
    while (std::next_permutation(order.begin(), order.end()));
}

TEST_CASE("a fifth key stays silent and up, also when a track is free again, until it is pressed again")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        ChordRig rig(hasTwoRows);
        Ear ear(rig.app.workspace);
        rig.holdFingers(5);
        CHECK(rig.tracksHeard() == "1 2 3 4");
        CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1");

        rig.lift(2);
        CHECK(rig.tracksHeard() == "1 3 4");
        rig.touch(5, 64); // It slides on.
        CHECK(rig.tracksHeard() == "1 3 4");
        CHECK(rig.keysDown() == "C-1 G-1 B-1");

        rig.lift(5);
        rig.touch(5, 62);
        CHECK(rig.tracksHeard() == "1 2 3 4");
        CHECK(rig.keysDown() == "C-1 G-1 B-1 D-2");
        CHECK(ear.message.isEmpty());
    }
}

TEST_CASE("a fifth letter stays silent while it repeats, also when a track is free again")
{
    ChordRig rig;
    for (const char letter : {'A', 'S', 'D', 'F', 'G'})
        rig.press(letter);
    const auto four = rig.keysDown();
    CHECK(four == "E-1 F-1 F#1 G-1");
    rig.letGoOf('S');
    rig.repeat('G');
    CHECK(rig.tracksHeard() == "1 3 4");
    CHECK(rig.keysDown() == "E-1 F#1 G-1");
    rig.letGoOf('G');
    rig.press('G');
    CHECK(rig.tracksHeard() == "1 2 3 4");
    CHECK(rig.keysDown() == "E-1 F#1 G-1 G#1");
}

TEST_CASE("a finger that slides over the keys stays on its track")
{
    for (const bool hasTwoRows : {true, false})
        for (const bool isSlow : {true, false}) {
            CAPTURE(hasTwoRows);
            CAPTURE(isSlow);
            ChordRig rig(hasTwoRows);
            rig.holdFingers(2);
            const auto slideTo = [&](int pitch, const char* heard) {
                CAPTURE(pitch);
                rig.touch(2, pitch);
                if (isSlow)
                    CHECK(rig.tracksHeard() == heard);
            };
            for (int pitch = 53; pitch < 59; ++pitch)
                slideTo(pitch, "1 2");
            CHECK(rig.tracksHeard() == "1 2");
            CHECK(rig.keysDown() == "C-1 A#1");

            rig.lift(1); // The cursor's track is free, and yet the slide does not go there.
            for (int pitch = 57; pitch > 50; --pitch)
                slideTo(pitch, "2");
            CHECK(rig.tracksHeard() == "2");
            rig.touch(1, 48);
            CHECK(rig.tracksHeard() == "1 2");
        }
}

TEST_CASE("the mouse plays one key at a time, keeps its track in a slide and counts as one of the keys")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        ChordRig rig(hasTwoRows);
        const char letterOfC = hasTwoRows ? 'Z' : 'A';
        rig.press(letterOfC);
        rig.mouseOn(48); // The same key, and yet it counts as two.
        CHECK(rig.tracksHeard() == "1 2");
        CHECK(rig.keysDown() == "C-1");
        for (const int pitch : {50, 52, 53, 55}) {
            rig.mouseOn(pitch);
            CHECK(rig.tracksHeard() == "1 2");
        }
        CHECK(rig.keysDown() == "C-1 G-1");
        rig.letGoOf(letterOfC);
        CHECK(rig.tracksHeard() == "2");
        rig.press(letterOfC);
        CHECK(rig.tracksHeard() == "1 2");
        rig.mouseUp();
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.keysDown() == "C-1");
    }
}

TEST_CASE("the mouse and the first finger on a touch screen are two keys")
{
    ChordRig rig;
    rig.mouseOn(48);
    rig.mouseOn(52, Source::touch);
    if (juce::Desktop::getInstance().getNumMouseSources() < 2) {
        MESSAGE("Not tested, because this system has no touch screens.");
        return;
    }
    CHECK(rig.tracksHeard() == "1 2");
    CHECK(rig.keysDown() == "C-1 E-1");
    rig.mouseUp(Source::touch);
    CHECK(rig.tracksHeard() == "1");
    rig.mouseUp();
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("the next key looks for a free track from where the cursor is by then, and the held ones stay")
{
    ChordRig rig;
    rig.touch(1, 48);
    rig.cursorOnTrack(3);
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "1 3");
    rig.touch(3, 55);
    CHECK(rig.tracksHeard() == "1 3 4");
    rig.cursorOnTrack(8);
    rig.touch(4, 59);
    CHECK(rig.tracksHeard() == "1 3 4 8");
    rig.touch(5, 62);
    CHECK(rig.tracksHeard() == "1 3 4 5 8");
    for (const int finger : {1, 2, 3, 4, 5})
        rig.lift(finger);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("playing chords changes no song")
{
    ChordRig rig;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    const Song before = rig.app.editor.song();
    rig.holdFingers(5);
    rig.touch(2, 53);
    for (const int finger : {1, 2, 3, 4, 5})
        rig.lift(finger);
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
}

namespace {

/// How loud each track is, from moment to moment.
using Loudness = std::vector<std::array<float, trackCount>>;

constexpr int momentsPerStep = 4;

void listen(ChordRig& rig, int steps, Loudness& heard)
{
    for (int moment = 0; moment < steps * momentsPerStep; ++moment) {
        rig.process(Rig::framesPerStep / momentsPerStep);
        heard.push_back(rig.app.engine.takeLevels().tracks);
    }
}

/// Plays with four keys on the tracks 1 to 4, and then with each of them alone and the cursor on its track. That has to
/// sound the same on that track. Returns what the four sound like.
Loudness playLikeSingleKeys(const std::function<Loudness(ChordRig&, const std::vector<int>& fingers)>& play)
{
    ChordRig rig;
    const Loudness together = play(rig, {1, 2, 3, 4});
    for (int track = 1; track <= 4; ++track) {
        CAPTURE(track);
        ChordRig single;
        single.cursorOnTrack(track);
        const Loudness alone = play(single, {track});
        REQUIRE(alone.size() == together.size());
        const auto place = static_cast<std::size_t>(track - 1);
        for (std::size_t moment = 0; moment < alone.size(); ++moment) {
            CAPTURE(moment);
            CHECK(together[moment].at(place) == doctest::Approx(alone[moment].at(place)));
        }
    }
    return together;
}

void hold(ChordRig& rig, const std::vector<int>& fingers)
{
    for (const int finger : fingers)
        rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
}

/// The tracks that sound in the last moment of a step, which counts from 0.
juce::String heardAtEndOf(int step, const Loudness& loudness)
{
    const auto& tracks = loudness.at(static_cast<std::size_t>((step + 1) * momentsPerStep - 1));
    juce::StringArray heard;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (tracks.at(track) > silent)
            heard.add(juce::String(track + 1));
    return heard.joinIntoString(" ");
}

} // namespace

TEST_CASE("every note of a chord has the velocity that is set")
{
    const auto playWith = [](int velocity) {
        return playLikeSingleKeys([velocity](ChordRig& rig, const auto& fingers) {
            rig.app.workspace.setVelocity(Velocity(velocity));
            hold(rig, fingers);
            Loudness heard;
            listen(rig, 2, heard);
            return heard;
        });
    };
    const auto soft = playWith(40).back();
    const auto loud = playWith(127).back();
    for (std::size_t track = 0; track < 4; ++track) {
        CAPTURE(track);
        CHECK(soft.at(track) > silent);
        CHECK(soft.at(track) < loud.at(track) / 2);
    }
}

TEST_CASE("MUTE, SOLO and the fader of a track count for its note of a chord")
{
    const auto heard = playLikeSingleKeys([](ChordRig& rig, const auto& fingers) {
        Loudness all;
        const auto change = [&](const Command& command) {
            REQUIRE(rig.app.editor.apply(command).ok());
            rig.deliverChanges();
            listen(rig, 2, all);
        };
        change(setMuted(1, true));
        hold(rig, fingers);
        listen(rig, 2, all);
        change(setMuted(1, false));
        change(setTrackVolume(2, Volume(0)));
        change(setTrackVolume(2, Volume(20)));
        change(setSolo(3, true));
        return all;
    });
    CHECK(heardAtEndOf(3, heard) == "1 3 4");
    CHECK(heardAtEndOf(5, heard) == "1 2 3 4");
    CHECK(heardAtEndOf(7, heard) == "1 2 4");
    CHECK(heardAtEndOf(9, heard) == "1 2 3 4");
    CHECK(heardAtEndOf(11, heard) == "4");
}

TEST_CASE("while the song plays, each key of a chord takes over its track as one key does, and the song goes on there")
{
    constexpr int start = 3;
    constexpr int nextNotes = 8;
    constexpr int stops = 14;
    const auto playAndHoldFor = [](int steps) {
        return playLikeSingleKeys([steps](ChordRig& rig, const auto& fingers) {
            for (int track = 0; track < 4; ++track) {
                rig.put(track, 1, noteWith(72));
                rig.put(track, stops, Stop{});
            }
            for (int track = 0; track < 2; ++track)
                rig.put(track, nextNotes, noteWith(76));
            rig.app.workspace.togglePlay();
            Loudness all;
            listen(rig, start, all);
            hold(rig, fingers);
            listen(rig, steps, all);
            for (const int finger : fingers)
                rig.lift(finger);
            listen(rig, stops + 2 - start - steps, all);
            return all;
        });
    };
    const auto isShort = playAndHoldFor(2);
    CHECK(heardAtEndOf(4, isShort) == "1 2 3 4");
    CHECK(heardAtEndOf(6, isShort) == "");
    CHECK(heardAtEndOf(nextNotes, isShort) == "1 2");
    CHECK(heardAtEndOf(stops, isShort) == "");

    const auto isLong = playAndHoldFor(8); // Over the song's next notes, which take their tracks back.
    CHECK(heardAtEndOf(10, isLong) == "1 2 3 4");
    CHECK(heardAtEndOf(12, isLong) == "1 2");
    CHECK(heardAtEndOf(stops, isLong) == "");
}

namespace {

/// Something that happens while keys are held.
struct Event {
    std::string name;
    std::function<void(ChordRig&)> happen;
    const char* stillHeard = "1 2 3 4";
};

void goBehind(ChordRig& rig)
{
    rig.window.loseFocus();
    deliverMessages();
    rig.waitUntil([&rig] { return rig.tracksHeard().isEmpty(); });
}

void playAndStop(ChordRig& rig)
{
    rig.app.workspace.togglePlay();
    rig.runSteps(2);
    rig.app.workspace.togglePlay();
    REQUIRE_FALSE(rig.app.workspace.isPlaying());
}

void comeBack(ChordRig& rig)
{
    rig.window.regainFocus();
    deliverMessages();
}

void swapKeys(ChordRig& rig)
{
    rig.app.toggles.set(Toggle::twoRowKeyboard, !rig.hasTwoRows());
}

void openAnotherSong(ChordRig& rig)
{
    rig.openTwoColumns();
}

/// What lets go of every key, also of one that is still down.
const std::vector<Event>& eventsThatLetGo()
{
    static const std::vector<Event> events{
        {"Stop", playAndStop},
        {"the other set of keys", swapKeys},
        {"another song", openAnotherSong},
        {"another window comes in front and goes again",
         [](auto& rig) {
             goBehind(rig);
             comeBack(rig);
         }},
    };
    return events;
}

} // namespace

TEST_CASE(
    "whatever happens while a chord is held, each key ends when it goes up, and its track is free for the next one")
{
    const std::vector events{
        Event{"nothing", [](auto&) {}},
        Event{"another window comes in front", goBehind, ""},
        Event{"another window comes in front and goes again",
              [](auto& rig) {
                  goBehind(rig);
                  comeBack(rig);
              },
              ""},
        Event{"another computer keyboard is chosen",
              [](auto& rig) {
                  rig.isGerman = true;
                  rig.waitUntil([&rig] { return rig.tracksHeard() == "1 2 4"; });
              },
              "1 2 4"},
        Event{"Play", [](auto& rig) { rig.app.workspace.togglePlay(); }},
        Event{"Stop", playAndStop, ""},
        Event{"the song ends",
              [](auto& rig) {
                  rig.app.workspace.setLooping(true);
                  rig.app.workspace.togglePlay();
                  rig.runSteps(1);
                  rig.put(8, 0, PatternBreak{}); // Now there is nothing left to play.
                  rig.playStepByStep(2);
                  REQUIRE_FALSE(rig.app.workspace.isPlaying());
              },
              ""},
        Event{"an octave up", [](auto& rig) { click(rig.area, "Octave up"); }},
        Event{"an octave down", [](auto& rig) { click(rig.area, "Octave down"); }},
        Event{"the other set of keys", swapKeys, ""},
        Event{"the other set of keys and back",
              [](auto& rig) {
                  swapKeys(rig);
                  swapKeys(rig);
              },
              ""},
        Event{"Write on", [](auto& rig) { click(rig.area, "Write notes"); }},
        Event{"Write on and off",
              [](auto& rig) {
                  click(rig.area, "Write notes");
                  click(rig.area, "Write notes");
              }},
        Event{"Computer off", [](auto& rig) { click(rig.area, "Computer keys"); }, "1 2 4"},
        Event{"the cursor on another row", [](auto& rig) { rig.cursorOnTrack(10); }},
        Event{"another pattern", [](auto& rig) { rig.app.workspace.goToPlace(1); }},
        Event{"another song", openAnotherSong, ""},
    };
    for (const auto& event : events)
        for (const bool hasTwoRows : {true, false}) {
            CAPTURE(event.name);
            CAPTURE(hasTwoRows);
            ChordRig rig(hasTwoRows);
            rig.openTwoColumns();
            rig.touch(1, 48);
            rig.touch(2, 52);
            rig.press('D');
            rig.mouseOn(55);
            REQUIRE(rig.tracksHeard() == "1 2 3 4");
            event.happen(rig);
            CHECK(rig.tracksHeard() == event.stillHeard);

            rig.lift(1);
            rig.lift(2);
            rig.letGoOf('D');
            rig.mouseUp();
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.keysDown() == "");
            CHECK(rig.notesWritten() == 0);

            rig.app.workspace.setWriting(false);
            rig.cursorOnTrack(1);
            rig.holdFingers(4);
            CHECK(rig.tracksHeard() == "1 2 3 4");
        }
}

TEST_CASE("after Stop, a swap of the keys, another song or window, a finger or the mouse is silent until it goes up")
{
    for (const auto& event : eventsThatLetGo())
        for (const bool isWriting : {false, true}) {
            CAPTURE(event.name);
            CAPTURE(isWriting);
            ChordRig rig;
            rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
            rig.app.workspace.setWriting(isWriting);
            rig.touch(1, 48);
            rig.mouseOn(52);
            CHECK(rig.notesWritten() == (isWriting ? 2 : 0));

            event.happen(rig);
            const int notesBefore = rig.notesWritten(); // None in another song.
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.keysDown() == "");
            rig.touch(1, 50); // They slide on.
            rig.mouseOn(53);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.keysDown() == "");
            CHECK(rig.notesWritten() == notesBefore);

            rig.lift(1);
            rig.mouseUp();
            rig.touch(1, 50);
            rig.mouseOn(53);
            CHECK(rig.tracksHeard() == (isWriting ? "1" : "1 2"));
            CHECK(rig.keysDown() == "D-1 F-1");
            CHECK(rig.notesWritten() == notesBefore + (isWriting ? 2 : 0));
        }
}

TEST_CASE("after the same events, the tracks are free for new keys, although the old ones are still down")
{
    for (const auto& event : eventsThatLetGo()) {
        CAPTURE(event.name);
        ChordRig rig;
        rig.holdFingers(4);
        event.happen(rig);
        for (int finger = 5; finger <= 8; ++finger)
            rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 5)));
        CHECK(rig.tracksHeard() == "1 2 3 4");
        CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1");
        for (int finger = 1; finger <= 4; ++finger)
            rig.lift(finger);
        CHECK(rig.tracksHeard() == "1 2 3 4");
    }
}

TEST_CASE("with Write on, any number of keys share the cursor's track as before, and each of them is written")
{
    for (const bool hasTwoRows : {true, false})
        for (const bool lastFirst : {true, false}) {
            CAPTURE(hasTwoRows);
            CAPTURE(lastFirst);
            ChordRig rig(hasTwoRows);
            rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
            rig.app.workspace.setWriting(true);
            for (int key = 0; key < 5; ++key) {
                const int pitch = chord.at(static_cast<std::size_t>(key));
                rig.touch(key + 1, pitch);
                CHECK(rig.tracksHeard() == "1");
                REQUIRE(rig.noteAt(0, key) != nullptr);
                CHECK(rig.noteAt(0, key)->pitch == Pitch(pitch));
            }
            CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1 D-2");

            // Only the last one sounds. The others do not come back when it goes up.
            if (lastFirst) {
                rig.lift(5);
                CHECK(rig.tracksHeard() == "");
            }
            for (const int finger : {1, 2, 3, 4})
                rig.lift(finger);
            CHECK(rig.tracksHeard() == (lastFirst ? "" : "1"));
            rig.lift(5);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.notesWritten() == 5);
        }
}

TEST_CASE("switching Write on while keys are held: only new keys are written, and an older one does not end them")
{
    ChordRig rig;
    rig.holdFingers(2);
    rig.app.workspace.setWriting(true);
    CHECK(rig.tracksHeard() == "1 2");
    rig.touch(3, 55); // Takes the cursor's track from the first finger.
    CHECK(rig.tracksHeard() == "1 2");
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(55));

    rig.lift(1);
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(2);
    CHECK(rig.tracksHeard() == "1");
    rig.lift(3);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.notesWritten() == 1);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(55));
    rig.app.workspace.undo(); // That note was the only step.
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("switching Write on while a finger is down: when it slides, its new key goes to the cursor's track")
{
    ChordRig rig;
    rig.holdFingers(2);
    rig.app.workspace.setWriting(true);
    rig.touch(2, 53);
    CHECK(rig.tracksHeard() == "1");
    rig.lift(1);
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.notesWritten() == 1);
    rig.lift(2);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("switching Write off while keys are held: the next key goes to a track of its own and is not written")
{
    ChordRig rig;
    rig.app.workspace.setWriting(true);
    rig.touch(1, 48);
    rig.app.workspace.setWriting(false);
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(1);
    CHECK(rig.tracksHeard() == "2");
    rig.touch(3, 55);
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(2);
    rig.lift(3);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.notesWritten() == 1);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
}
