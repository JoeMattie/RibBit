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
    const juce::Point middleOfSwitch{26.0f, 26.0f}, middleOfLamp{7.0f, 8.0f}, cornerOfKey{6.5f, 6.0f};
    PedalDesign design{
        .body = PedalPicture{{drivebody_jpg, drivebody_jpgSize}, {drivebodymask_png, drivebodymask_pngSize}},
        .cap = PedalPicture{{drivecapupright_png, drivecapupright_pngSize}, juce::Point{18.0f, 17.88f}},
        .switchUp = PedalPicture{{driveswitchup_png, driveswitchup_pngSize}, middleOfSwitch},
        .switchPressed = PedalPicture{{driveswitchpressed_png, driveswitchpressed_pngSize}, middleOfSwitch},
        .lampOn = PedalPicture{{drivelampon_png, drivelampon_pngSize}, middleOfLamp},
        .lampOff = PedalPicture{{drivelampoff_png, drivelampoff_pngSize}, middleOfLamp},
        .letters = {.colour = juce::Colour{0xfffff1d6}, .edge = juce::Colour{0xb3200304}},
        .litLetters = PedalLetters{.colour = juce::Colour{0xff1f0e02}, .edge = juce::Colours::transparentBlack},
        .hasBoldLitButtons = true,
        .place = {24, 110, 30, 14},
        .kind = {54, 110, 49, 14}, // Up to the picture of the name. It moves on when the name of the place is longer.
        .remove = {325, 22, 24, 24},
        .onField = {16, 70, 74, 40}, // Ends just above the title.
        .onWord = {60, 88, 24, 16},
        .onWordAt = juce::Justification::centred,
        .footSwitch = {38, 92},
        .lamp = {72, 84},
        .buttons =
            {
                {.field = {164, 102, 46, 21},
                 .face = {166.5f, 104.0f, 41.0f, 16.5f},
                 .on = PedalPicture{{drivemodetubeon_png, drivemodetubeon_pngSize}, cornerOfKey},
                 .off = PedalPicture{{drivemodetubeoff_png, drivemodetubeoff_pngSize}, cornerOfKey}},
                {.field = {214, 102, 46, 21},
                 .face = {216.5f, 104.0f, 41.0f, 16.5f},
                 .on = PedalPicture{{drivemodetapeon_png, drivemodetapeon_pngSize}, cornerOfKey},
                 .off = PedalPicture{{drivemodetapeoff_png, drivemodetapeoff_pngSize}, cornerOfKey}},
                {.field = {264, 102, 70, 21},
                 .face = {266.5f, 104.0f, 65.0f, 16.5f},
                 .on = PedalPicture{{drivemodetranson_png, drivemodetranson_pngSize}, cornerOfKey},
                 .off = PedalPicture{{drivemodetransoff_png, drivemodetransoff_pngSize}, cornerOfKey}},
            },
    };
    constexpr int sliderCount = 3, fieldWidth = 57;
    for (int slider = 0; slider < sliderCount; ++slider) {
        const juce::Rectangle field{146 + slider * fieldWidth, 0, fieldWidth, 102};
        const float middle = 174.0f + static_cast<float>(slider * fieldWidth);
        design.sliders.push_back({.field = field,
                                  .lowest = {middle, 65.43f},
                                  .highest = {middle, 17.94f},
                                  .name = field.withY(72).withHeight(14),
                                  .value = field.withY(84).withHeight(15)});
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
        const juce::Graphics::ScopedSaveState state{g};
        g.addTransform(juce::AffineTransform::scale(0.65f, 0.65f, 122, 114));
        name.draw(g, {98.5f, 107.75f});
    };

    design.body.omitColumn(317, 57, 101, 153);
    const auto kept = std::make_shared<const PedalDesign>(std::move(design));
    inUse = kept;
    return kept;
}

} // namespace iconsequence::mixer
