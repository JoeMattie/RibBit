// The pedal of the tremolo: a diner whose neon tube is lit while the effect is on.

#include "MixerRig.h"
#include "WantsDrawing.h"
#include "mixer/pedals/DinerTremolo.h"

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
}
