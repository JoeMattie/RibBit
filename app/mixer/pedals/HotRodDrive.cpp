#include "HotRodDrive.h"

#include <PedalData.h>

namespace iconsequence::mixer {

namespace {
PedalPicture flapPicture(int number)
{
    const auto name = "driveflap" + juce::String(number).paddedLeft('0', 2) + "_png";
    int size = 0;
    const auto* data = PedalData::getNamedResource(name.toRawUTF8(), size);
    jassert(data != nullptr);
    return PedalPicture{{data, size}};
}
} // namespace

int flapFor(const TubeDrive& drive, std::optional<float> hit)
{
    constexpr int percentForEach = TubeDriveAmount::highest / lastFlap;
    const int forDrive = drive.isOn ? (drive.drive.value() + percentForEach / 2) / percentForEach : 0;
    return juce::roundToInt(hit.value_or(1.0f) * static_cast<float>(forDrive));
}

std::shared_ptr<const PedalDesign> hotRodDrive()
{
    // The mixer keeps it while it is open, and the pictures go with it.
    static std::weak_ptr<const PedalDesign> inUse;
    if (auto design = inUse.lock())
        return design;

    using namespace PedalData;
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f};
    PedalDesign design{
        .body = PedalPicture{{drivebody_jpg, drivebody_jpgSize}, {drivebodymask_png, drivebodymask_pngSize}},
        .cap = PedalPicture{{drivecapupright_png, drivecapupright_pngSize}, juce::Point{18.0f, 17.98f}},
        .switchUp = PedalPicture{{driveswitchup_png, driveswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{driveswitchpressed_png, driveswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{drivelampon_png, drivelampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{drivelampoff_png, drivelampoff_pngSize}, middleOfLamp},
        .letters = {.colour = juce::Colour{0xfffff1d6}, .edge = juce::Colour{0xb3200304}},
        .place = {62, 111, 34, 12},
        .kind = {96, 111, 108, 12}, // Up to the picture of the name. It moves on when the name of the place is longer.
        .remove = {317, 28, 24, 24},
        .onField = {14, 74, 94, 37}, // The shadow of the switch ends there, and the title begins.
        .onWord = {80, 76, 24, 16},
        .footSwitch = {38, 92},
        .lamp = {72, 84},
        .saysWholeName = true,
    };
    for (const int slot : {170, 230, 290}) {
        const auto middle = static_cast<float>(slot);
        const auto field = juce::Rectangle{slot - 30, 0, 60, 105}; // The name begins below it.
        design.sliders.push_back({.field = field.withRight(std::min(field.getRight(), design.remove.getX())),
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = {slot - 27, 75, 54, 14},
                                  .value = {slot - 27, 87, 54, 17}}); // Just above the ring of the keyboard.
    }

    design.screen = {18, 20, 112, 36}; // The three openings of the engine.
    std::vector<PedalPicture> flaps;
    for (int number = 0; number <= lastFlap; ++number)
        flaps.push_back(flapPicture(number));
    design.paintScreen = [flaps](juce::Graphics& g, const Effect& effect, const SoundNow& sound) {
        const auto* drive = std::get_if<TubeDrive>(&effect);
        const auto& flap = flaps[static_cast<size_t>(drive == nullptr ? 0 : flapFor(*drive, sound.hit))];
        for (const float x : {18.0f, 56.0f, 94.0f})
            flap.draw(g, {x, 20});
    };
    design.paintName = [name = PedalPicture{{drivename_png, drivename_pngSize}}](juce::Graphics& g) {
        name.draw(g, {212, 105.5f});
    };

    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
