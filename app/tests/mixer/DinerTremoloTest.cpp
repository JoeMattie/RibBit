// The pedal of the tremolo: a diner whose neon tube is lit while the effect is on, and glows with a song that plays.

#include "InMadeUpTime.h"
#include "MixerRig.h"
#include "WantsDrawing.h"
#include "mixer/pedals/DinerTremolo.h"
#include "mixer/pedals/NeonLight.h"
#include "tests/support/Songs.h"

using namespace iconsequence;

namespace {
constexpr float loudest = 23.5f, silent = 44.5f; // The heights of a line in the screen.
constexpr float left = 44, right = 116;          // Its ends.

struct DinerRig : test::MixerRig {
    explicit DinerRig(const Tremolo& tremolo = {}) { set(tremolo); }

    mixer::EffectCard& card() { return test::find<mixer::EffectCard>(*panel, "FX 1"); }
    void set(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(0, effect)));
        deliverChanges();
    }
    juce::Image picture(juce::Rectangle<int> part) // With 4 pixels for each unit.
    {
        return card().createComponentSnapshot(part, true, mixer::PedalPicture::pixelsPerUnit);
    }
    juce::Colour colourAt(int x, int y) { return picture({x, y, 1, 1}).getPixelAt(2, 2); }
};

bool isPink(juce::Colour colour)
{
    return colour.getRed() > 230 && colour.getBlue() > 180 && colour.getGreen() + 60 < colour.getBlue();
}

bool areSame(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

float heightAt(const std::vector<juce::Point<float>>& line, float x)
{
    const auto point = std::ranges::find_if(line, [x](const auto& each) { return each.x >= x - 0.01f; });
    REQUIRE(point != line.end());
    return point->y;
}

// The middle between the highest and the lowest row with this colour, in units.
float middleOf(const juce::Image& picture, juce::Colour colour)
{
    int first = picture.getHeight(), last = -1;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x) {
            const auto pixel = picture.getPixelAt(x, y);
            const int difference = std::max({std::abs(pixel.getRed() - colour.getRed()),
                                             std::abs(pixel.getGreen() - colour.getGreen()),
                                             std::abs(pixel.getBlue() - colour.getBlue())});
            if (difference > 24)
                continue;
            first = std::min(first, y);
            last = y;
        }
    REQUIRE(last > first);
    return static_cast<float>(first + last) / 2 / mixer::PedalPicture::pixelsPerUnit;
}
} // namespace

TEST_CASE("the screen of a tremolo has two waves that begin loud, go down as far as Depth, and come later on the right")
{
    const Tremolo soft{.depth = TremoloDepth{100}, .shape = TremoloShape{0}, .stereo = TremoloStereo{0}};
    const auto together = mixer::wavesOf(soft);
    CHECK(together.left == together.right);
    CHECK(together.left.front().x == doctest::Approx(left));
    CHECK(together.left.back().x == doctest::Approx(right));
    for (const float loud : {left, 80.0f, right})
        CHECK(heightAt(together.left, loud) == doctest::Approx(loudest));
    for (const float quiet : {62.0f, 98.0f})
        CHECK(heightAt(together.left, quiet) == doctest::Approx(silent));
    CHECK(heightAt(together.left, 53) == doctest::Approx((loudest + silent) / 2));

    auto changed = soft;
    changed.depth = TremoloDepth{50};
    CHECK(heightAt(mixer::wavesOf(changed).left, 62) == doctest::Approx((loudest + silent) / 2));
    changed = soft;
    changed.shape = TremoloShape{100};
    CHECK(heightAt(mixer::wavesOf(changed).left, 51) == doctest::Approx(loudest)); // It stays loud until it is cut off.
    CHECK(heightAt(mixer::wavesOf(changed).left, 64) == doctest::Approx(silent));
    changed = soft;
    changed.stereo = TremoloStereo{100};
    const auto apart = mixer::wavesOf(changed);
    CHECK(heightAt(apart.left, left) == doctest::Approx(loudest));
    CHECK(heightAt(apart.right, left) == doctest::Approx(silent));
}

TEST_CASE("the neon tube and the name are lit while the tremolo is on, and dark while it is off")
{
    DinerRig rig;
    const juce::Point tube{300, 6}; // Its upper part.
    CHECK(isPink(rig.colourAt(tube.x, tube.y)));
    const juce::Rectangle ofName{308, 118, 90, 30};
    const auto litName = rig.picture(ofName);

    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn}); // The card owns it, and wants all drawn at once.
    drawn = {};
    test::find(*rig.panel, "FX 1 on").onClick();
    rig.deliverChanges();
    REQUIRE_FALSE(isSwitchedOn(rig.app.editor.song().effects[0]));
    CHECK(drawn.contains(mixer::dinerTremolo()->neon.value().place));
    rig.card().setCachedComponentImage(nullptr);
    CHECK_FALSE(isPink(rig.colourAt(tube.x, tube.y)));
    CHECK_FALSE(areSame(rig.picture(ofName), litName));

    test::find(*rig.panel, "FX 1 on").onClick();
    rig.deliverChanges();
    CHECK(isPink(rig.colourAt(tube.x, tube.y)));
    CHECK(areSame(rig.picture(ofName), litName));
}

TEST_CASE("the waves in the screen of a tremolo follow its settings, and it is dark while the tremolo is off")
{
    DinerRig rig;
    const auto screen = mixer::dinerTremolo()->screen;
    const auto usual = rig.picture(screen);
    Tremolo other{.depth = TremoloDepth{100}, .shape = TremoloShape{80}, .stereo = TremoloStereo{100}};
    rig.set(other);
    CHECK_FALSE(areSame(rig.picture(screen), usual));
    other.isOn = false;
    rig.set(other);
    const auto dark = rig.picture(screen);
    rig.set(Tremolo{.isOn = false});
    CHECK(areSame(rig.picture(screen), dark));
    CHECK_FALSE(areSame(dark, usual));
}

TEST_CASE("the word on the Sync of a tremolo goes up with its key when that is lit")
{
    DinerRig rig;
    const juce::Rectangle word{202, 122, 26, 24};
    const float lit = middleOf(rig.picture(word), juce::Colour{0xff3a0a2c});
    test::find(*rig.panel, "FX 1 Tremolo Speed sync").onClick();
    rig.deliverChanges();
    REQUIRE_FALSE(std::get<Tremolo>(rig.app.editor.song().effects[0]).sync);
    const float dark = middleOf(rig.picture(word), juce::Colours::white);
    CHECK(dark - lit == doctest::Approx(2.3).epsilon(0.2));

    const juce::Rectangle stepsWord{250, 122, 32, 24};
    const float stepsDark = middleOf(rig.picture(stepsWord), juce::Colours::white);
    test::find(*rig.panel, "FX 1 Tremolo Steps").onClick();
    rig.deliverChanges();
    REQUIRE(std::get<Tremolo>(rig.app.editor.song().effects[0]).useSteps);
    const float stepsLit = middleOf(rig.picture(stepsWord), juce::Colour{0xff3a0a2c});
    CHECK(stepsDark - stepsLit == doctest::Approx(2.3).epsilon(0.2));
}

namespace {
constexpr float darkest = 0.15f; // Of the neon, at a Depth of 100%.

Tremolo waveOf(TremoloSteps steps)
{
    return {.steps = steps, .depth = TremoloDepth{100}, .shape = TremoloShape{0}};
}
Tremolo waveOf(int steps)
{
    return waveOf(TremoloSteps{steps});
}

// The song plays with 4 steps a second.
struct ShiningRig : test::InMadeUpTime<DinerRig> {
    explicit ShiningRig(const Tremolo& tremolo, int count = 1)
    {
        Song song = songWithFourPatterns();
        song.tempo = Tempo{60};
        for (int place = 0; place < count; ++place)
            song.effects[static_cast<std::size_t>(place)] = tremolo;
        play(song);
    }

    // 0 is as dark as while the effect is off.
    float light()
    {
        const auto brightnessOf = [](mixer::EffectCard& from) {
            const juce::Colour colour = from.createComponentSnapshot({300, 6, 1, 1}, true, 4.0f).getPixelAt(2, 2);
            return static_cast<float>(colour.getRed() + colour.getGreen() + colour.getBlue());
        };
        const auto alone = [&](bool isOn) {
            mixer::EffectCard other{1};
            other.setSize(mixer::dinerTremoloWidth, 150);
            other.show(Tremolo{.isOn = isOn});
            return brightnessOf(other);
        };
        const float dark = alone(false);
        return (brightnessOf(card()) - dark) / (alone(true) - dark);
    }
    bool shines(float wanted) { return std::abs(light() - wanted) < 0.05f; }
};
} // namespace

namespace {
// In the first picture, so it is there at once.
float lightAfter(double seconds, const Tremolo& tremolo, double secondsOfStep, int patternSteps = stepCount)
{
    const double steps = seconds / secondsOfStep;
    const int number = static_cast<int>(steps);
    const LineMotion::Step step{.number = number, .over = steps - number, .seconds = secondsOfStep};
    return mixer::NeonLight{}.next(tremolo, {.patternSteps = patternSteps}, step, LiveEngine::Clock::time_point{});
}
Tremolo withoutSync(int tenthsOfHertz)
{
    auto tremolo = waveOf(4);
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{tenthsOfHertz};
    return tremolo;
}
} // namespace

TEST_CASE("the neon follows the wave up to three waves a second, every second wave up to six, and then only shines")
{
    for (const auto& [speed, waves] : {std::pair{10, 1}, {25, 1}, {30, 1}, {33, 2}, {45, 2}, {60, 2}}) {
        CAPTURE(speed);
        const double glow = waves * 10.0 / speed;
        CHECK(lightAfter(0, withoutSync(speed), 0.25) == doctest::Approx(1));
        CHECK(lightAfter(glow / 2, withoutSync(speed), 0.25) == doctest::Approx(darkest));
        CHECK(lightAfter(glow, withoutSync(speed), 0.25) == doctest::Approx(1));
    }
    for (const int speed : {65, 70, 200}) {
        CAPTURE(speed);
        for (const double waves : {0.0, 0.5, 1.0, 1.5})
            CHECK(lightAfter(waves * 10.0 / speed, withoutSync(speed), 0.25) == doctest::Approx(1));
    }
}

TEST_CASE("the neon does the same with waves of a part of a step")
{
    struct Case {
        TremoloSteps length;
        double secondsOfStep;
        int waves; // From one glow to the next. 0 when it only shines.
    };
    for (const auto& [length, secondsOfStep, waves] :
         {Case{{4, 3}, 0.25, 1}, Case{{3, 2}, 0.25, 1}, Case{{1, 2}, 0.75, 1}, Case{{2, 3}, 0.25, 2},
          Case{{8, 3}, 0.1, 2}, Case{{1, 3}, 0.75, 2}, Case{{1, 2}, 0.25, 0}, Case{{1, 4}, 0.5, 0}}) {
        CAPTURE(length.inSteps());
        CAPTURE(secondsOfStep);
        const double glow = std::max(waves, 1) * length.of(secondsOfStep);
        CHECK(lightAfter(0, waveOf(length), secondsOfStep) == doctest::Approx(1));
        CHECK(lightAfter(glow / 2, waveOf(length), secondsOfStep) ==
              doctest::Approx(waves == 0 ? 1 : darkest).epsilon(0.01));
        CHECK(lightAfter(glow, waveOf(length), secondsOfStep) == doctest::Approx(1));
    }
}

TEST_CASE("the neon follows the same waves when one step is a sample longer than another")
{
    // Tempo 120 at 44.1 kHz, and tempo 135 at 48 kHz.
    for (const int samples : {5512, 5513})
        CHECK(lightAfter(0.5 / 3, withoutSync(30), samples / 44100.0) == doctest::Approx(darkest).epsilon(0.01));
    for (const int samples : {5333, 5334})
        CHECK(lightAfter(0.5 / 3, waveOf(3), samples / 48000.0, 12) == doctest::Approx(darkest).epsilon(0.01));
}

TEST_CASE("the neon goes down less with less Depth")
{
    auto shallow = waveOf(4);
    shallow.depth = TremoloDepth{40};
    CHECK(mixer::neonAt(shallow, 0.5, 1) == doctest::Approx(0.66));
}

TEST_CASE("the neon takes 80 ms from bright to dark, also when the sound is cut off at once")
{
    auto hard = waveOf(4);
    hard.shape = TremoloShape{100};
    for (const double wavesPerSecond : {0.5, 1.0, 3.0}) {
        CAPTURE(wavesPerSecond);
        const auto mostWithin = [&](double seconds) {
            float most = 0;
            for (double share = 0; share < 1; share += 0.001)
                most = std::max(most, mixer::neonAt(hard, share, wavesPerSecond) -
                                          mixer::neonAt(hard, share + seconds * wavesPerSecond, wavesPerSecond));
            return most;
        };
        CHECK(mostWithin(0.08) == doctest::Approx(0.85).epsilon(0.01));
        CHECK(mostWithin(0.06) < 0.8f);
    }
}

TEST_CASE("a tremolo of 2 steps at tempo 120 in a pattern of 16 steps is bright on every second wave")
{
    using namespace std::chrono_literals;
    Tremolo tremolo{.steps = TremoloSteps{2}}; // Depth 60.
    const float dark = static_cast<float>(1.0 - 0.85 * tremolo.depth.value() / 100.0);
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point now{};
    const mixer::NeonLight::Way way{.patternSteps = 16};
    constexpr double stepSeconds = 60.0 / (120.0 * stepsPerBeat);
    for (int step = 0; step < 16; ++step) {
        const float light = neon.next(tremolo, way,
            LineMotion::Step{.number = step, .over = 0, .seconds = stepSeconds}, now += 125ms);
        CAPTURE(step);
        CAPTURE(light);
        if (step % 4 == 0) // Steps 1, 5, 9 and 13 of the pattern.
            CHECK(light == doctest::Approx(1));
        else if (step % 4 == 2) // Dark in between, down to what Depth says.
            CHECK(light == doctest::Approx(dark).epsilon(0.01));
    }
}

TEST_CASE("seven waves a second keep the neon steady and full")
{
    using namespace std::chrono_literals;
    auto tremolo = waveOf(4);
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{70}; // Seven waves a second.
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point now{};
    const mixer::NeonLight::Way way{.patternSteps = 16};
    const auto lightAt = [&](int step) {
        return neon.next(tremolo, way, LineMotion::Step{.number = step, .over = 0, .seconds = 0.25}, now += 20ms);
    };
    CHECK(lightAt(0) == doctest::Approx(1));
    for (const int step : {1, 2, 3})
        for (int look = 0; look < 4; ++look) {
            CAPTURE(step);
            CAPTURE(look);
            CHECK(lightAt(step) == doctest::Approx(1));
        }
}

TEST_CASE("a pattern of 3 steps at tempo 174 with a wave of 6 steps keeps the neon steady and full")
{
    using namespace std::chrono_literals;
    constexpr double stepSeconds = 60.0 / (174.0 * stepsPerBeat);
    auto tremolo = waveOf(6);
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point now{};
    const mixer::NeonLight::Way way{.patternSteps = 3};
    const auto lightAt = [&](int step) {
        return neon.next(tremolo, way, LineMotion::Step{.number = step, .over = 0, .seconds = stepSeconds},
                         now += 20ms);
    };
    for (int round = 0; round < 3; ++round)
        for (int step = 0; step < 3; ++step) {
            CAPTURE(round);
            CAPTURE(step);
            CHECK(lightAt(step) == doctest::Approx(1));
        }
}

TEST_CASE("a wave of one a second in a pattern of 16 steps still swings fully")
{
    using namespace std::chrono_literals;
    auto tremolo = waveOf(4); // 4 steps at 4 steps a second is one wave a second.
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point now{};
    const mixer::NeonLight::Way way{.patternSteps = 16};
    const auto lightAt = [&](int step) {
        return neon.next(tremolo, way, LineMotion::Step{.number = step, .over = 0, .seconds = 0.25}, now += 20ms);
    };
    CHECK(lightAt(0) == doctest::Approx(1));
    float light = 1;
    for (int look = 0; look < 5; ++look)
        light = lightAt(2); // Half a wave after its bright start.
    CHECK(light == doctest::Approx(darkest));
}

TEST_CASE("after a jump in the song and after Stop, the neon takes its time too")
{
    using namespace std::chrono_literals;
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point now{};
    const auto lightAt = [&](std::optional<LineMotion::Step> step) {
        return neon.next(waveOf(4), {}, step, now += 20ms);
    };
    CHECK(lightAt(LineMotion::Step{.number = 0, .over = 0, .seconds = 0.25}) == doctest::Approx(1));
    for (const float expected : {0.75f, 0.5f, 0.25f, darkest, darkest})
        CHECK(lightAt(LineMotion::Step{.number = 2, .over = 0, .seconds = 0.25}) == doctest::Approx(expected));
    for (const float expected : {0.4f, 0.65f, 0.9f, 1.0f, 1.0f})
        CHECK(lightAt({}) == doctest::Approx(expected));
}

TEST_CASE("without Sync, a turn of Speed takes the neon on from where it is, and each pattern begins bright")
{
    using namespace std::chrono_literals;
    auto tremolo = waveOf(4);
    tremolo.sync = false;
    tremolo.speed = TremoloSpeed{10}; // One wave a second.
    mixer::NeonLight neon;
    LiveEngine::Clock::time_point heardAt{};
    const auto lightAt = [&](int step, double over) {
        const LineMotion::Step now{.number = step, .over = over, .seconds = 0.25};
        return neon.next(tremolo, {}, now, heardAt += 40ms);
    };
    lightAt(16, 0.84);
    CHECK(lightAt(17, 0) == doctest::Approx(0.575).epsilon(0.01));
    tremolo.speed = TremoloSpeed{13};
    CHECK(lightAt(17, 0.16) == doctest::Approx(0.44).epsilon(0.05)); // Not where a wave of this Speed would be by now.
    for (int look = 0; look < 3; ++look)
        lightAt(0, 0);
    CHECK(lightAt(0, 0) == doctest::Approx(1));
}

TEST_CASE("while the song goes backwards, the neon is bright where a note begins, at the right edge of its step")
{
    using namespace std::chrono_literals;
    LiveEngine::Clock::time_point now{};
    const auto lightAtRightEdgeOf = [&](int number) {
        mixer::NeonLight neon;
        const LineMotion::Step step{.number = number, .over = 1, .seconds = 0.25};
        neon.next(waveOf(4), {.direction = PlayDirection::backwards}, step, now += 100ms);
        return neon.next(waveOf(4), {.direction = PlayDirection::backwards}, step, now += 100ms);
    };
    for (const int beat : {0, 4, 28})
        CHECK(lightAtRightEdgeOf(beat) == doctest::Approx(1));
    for (const int between : {2, 6, 30})
        CHECK(lightAtRightEdgeOf(between) == doctest::Approx(darkest));
}

TEST_CASE("the neon of a tremolo glows with the song that is heard, and is fully lit when that stands still")
{
    ShiningRig rig{waveOf(4)};
    rig.hear(5);
    CHECK(rig.shines(1));
    rig.hear(500);
    CHECK(rig.shines(darkest));
    rig.hear(500);
    CHECK(rig.shines(1));
    rig.hear(500);
    CHECK(rig.shines(darkest));

    SUBCASE("after Stop") { rig.app.workspace.togglePlay(); }
    SUBCASE("with less movement") { rig.panel->showsLessMovement = [] { return true; }; }
    SUBCASE("without a sound device") { rig.hasDevice = false; }
    rig.hear(500);
    CHECK(rig.shines(1));
    rig.hear(500); // The next dark place of the song.
    CHECK(rig.shines(1));
}

TEST_CASE("only the neon is drawn again while it glows, and nothing while it rests or while nobody sees it")
{
    juce::Rectangle<int> inView, outOfView;
    ShiningRig rig{waveOf(4), 4};
    rig.card().setCachedComponentImage(new test::WantsDrawing{inView}); // The cards own them.
    test::find<mixer::EffectCard>(*rig.panel, "FX 4").setCachedComponentImage(new test::WantsDrawing{outOfView});
    inView = outOfView = {}; // The new images want all drawn at once.
    rig.hear(500);
    CHECK(inView == mixer::dinerTremolo()->neon.value().glow);
    CHECK(outOfView.isEmpty());

    rig.app.workspace.togglePlay();
    rig.hear(500);
    inView = {};
    rig.hear(500);
    CHECK(inView.isEmpty());
}

TEST_CASE("tremolo step rhythm settings and Steps automation notes survive A/B song copy, swap, and pattern copy")
{
    DinerRig rig;
    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.patternLength = TremoloPatternLength::of12;
    stepped.stepLevels[0] = TremoloStepLevel{20};
    stepped.stepLevels[11] = TremoloStepLevel{85};
    rig.set(stepped);

    REQUIRE(rig.app.workspace.change(
        setAutomationNote(0, {0, 4}, AutomationNote{.changes = {{"effect.1.tremolo.steps", ControlValue{std::string("off")}}}})));
    rig.deliverChanges();

    SongAside songB;
    REQUIRE(rig.app.workspace.openAside(songB, rig.app.editor.song()).ok());
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(rig.app.editor.song().effects[0] == Effect{stepped});

    // Edit Song B independently.
    Tremolo editedB = stepped;
    editedB.patternLength = TremoloPatternLength::of8;
    editedB.stepLevels[0] = TremoloStepLevel{90};
    rig.set(editedB);
    CHECK(rig.app.editor.song().effects[0] == Effect{editedB});

    // Swap back to Song A: Song A keeps its own step rhythm and automation note.
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(rig.app.editor.song().effects[0] == Effect{stepped});
    CHECK(rig.app.editor.song().patterns[0].automation.at({0, 4}).changes.at("effect.1.tremolo.steps")
        == ControlValue{std::string("off")});

    // Copy pattern with tremolo.steps automation note from Song A to Song B.
    const auto copied = copyPlaces(rig.app.editor.song(), 0, 1);
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    REQUIRE(rig.app.workspace.change(pasteAsCopies(copied, 1)));
    rig.deliverChanges();
    const PatternId pastedId = rig.app.editor.song().order.at(1).at(0).value();
    const auto& pastedAuto = rig.app.editor.song().findPattern(pastedId)->automation;
    REQUIRE(pastedAuto.contains({0, 4}));
    CHECK(pastedAuto.at({0, 4}).changes.at("effect.1.tremolo.steps") == ControlValue{std::string("off")});
}

TEST_CASE("the Milkshake screen shows active neon step bars and playhead when Steps is on, and waves when Steps is off")
{
    DinerRig rig;
    const auto screen = mixer::dinerTremolo()->screen;
    const auto waveImage = rig.picture(screen);

    for (const auto length : {TremoloPatternLength::of4, TremoloPatternLength::of8, TremoloPatternLength::of12,
                              TremoloPatternLength::of16}) {
        Tremolo stepped{};
        stepped.useSteps = true;
        stepped.patternLength = length;
        const auto bars = mixer::stepBarsOf(stepped);
        CHECK(static_cast<int>(bars.size()) == stepCountOf(length));
        for (size_t i = 0; i < bars.size(); ++i) {
            CHECK(screen.toFloat().contains(bars[i].bar));
            CHECK(bars[i].level == stepped.stepLevels[i].value());
        }
    }

    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.patternLength = TremoloPatternLength::of8;
    rig.set(stepped);
    const auto stepsImage = rig.picture(screen);
    CHECK_FALSE(areSame(stepsImage, waveImage));

    // Active playhead highlights its step in mint and repaints only the screen.
    juce::Rectangle<int> drawn;
    rig.card().setCachedComponentImage(new test::WantsDrawing{drawn});
    drawn = {};
    rig.card().showTremoloStep(2);
    CHECK(drawn == screen);
    drawn = {};
    rig.card().showTremoloStep(2); // Same step triggers no redundant repaint.
    CHECK(drawn.isEmpty());
    rig.card().setCachedComponentImage(nullptr);

    const auto playheadImage = rig.picture(screen);
    CHECK_FALSE(areSame(playheadImage, stepsImage));

    // Silent (0%) step still shows a mint playhead floor indicator.
    rig.card().showTremoloStep(1); // Step index 1 defaults to 0%.
    CHECK_FALSE(areSame(rig.picture(screen), stepsImage));

    // Turning Tremolo off leaves the screen dark even when Steps is on.
    stepped.isOn = false;
    rig.set(stepped);
    const auto offWithSteps = rig.picture(screen);
    rig.set(Tremolo{.isOn = false});
    CHECK(areSame(offWithSteps, rig.picture(screen)));

    // Turning Steps off via the front-rail button restores classic wave display.
    rig.set(Tremolo{.useSteps = true});
    auto& stepsBtn = test::find(*rig.panel, "FX 1 Tremolo Steps");
    CHECK(stepsBtn.getToggleState());
    stepsBtn.onClick();
    rig.deliverChanges();
    CHECK_FALSE(std::get<Tremolo>(rig.app.editor.song().effects[0]).useSteps);
    CHECK(areSame(rig.picture(screen), waveImage));
}
