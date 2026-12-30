#include "synth/mix/AmpModels.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace iconsequence {

namespace {

using Type = EqBand::Type;

/// Clean notes stay soft, and loud ones bite. The loudspeaker is a large one in a wooden box.
constexpr AmpDesign britishCrunch{
    .thinnedBelow = 180,
    .thinning = 0.6f,
    .firstRoundedAbove = 5500,
    .leastGain = 0.4f,
    .gainRange = 75.0f,
    .leastBias = 0.12f,
    .coldness = 0.08f,
    .coupledAbove = 40,
    .secondRoundedAbove = 5500,
    .secondGain = 1.0f,
    .secondMore = 3.0f,
    .secondBias = 0.2f,
    .bassBelow = 130,
    .midAbove = 250,
    .midBelow = 1100,
    .trebleAbove = 1500,
    .bassPull = 1.6f,
    .midPull = 1.0f,
    .treblePull = 1.2f,
    .thirdGain = 2.2f,
    .thirdMore = 2.0f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 78, 0, 1.1}, {Type::bell, 115, 2.5, 1.2}, {Type::bell, 420, -4, 0.9},
        {Type::bell, 2300, 4.5, 1}, {Type::bell, 3700, 2.5, 2.5},
        {Type::lowPass, 4700, 0, 1}, {Type::lowPass, 5200, 0, 0.7},
    }},
    .makeup = {20.8f, 14.2f, 8.9f, 4.0f, 0.4f, -2.2f, -4.1f, -5.3f, -6.2f, -6.9f, -7.3f},
};

/// For a clear sound: no dirt, wide, and with a little of the body of a wooden instrument.
constexpr AmpDesign acoustic{
    .thinnedBelow = 60,
    .thinning = 0.0f,
    .firstRoundedAbove = 16000,
    .leastGain = 0.3f,
    .gainRange = 1.0f,
    .leastBias = 0.0f,
    .coldness = 0.0f,
    .coupledAbove = 15,
    .secondRoundedAbove = 16000,
    .secondGain = 0.5f,
    .secondMore = 0.0f,
    .secondBias = 0.0f,
    .bassBelow = 130,
    .midAbove = 250,
    .midBelow = 1100,
    .trebleAbove = 1500,
    .bassPull = 1.3f,
    .midPull = 1.2f,
    .treblePull = 1.1f,
    .thirdGain = 1.5f,
    .thirdMore = 0.0f,
    .evening = 1.0f,
    .speaker = {{
        {Type::highPass, 45, 0, 0.8}, {Type::bell, 112, 4, 2.5}, {Type::bell, 215, 3, 2.5},
        {Type::bell, 850, -4, 0.8}, {Type::bell, 5200, 5, 0.8},
        {Type::lowPass, 13000, 0, 0.8}, {Type::lowPass, 15000, 0, 0.7},
    }},
    .makeup = {29.8f, 30.3f, 32.0f, 33.9f, 36.2f, 38.5f, 40.7f, 42.7f, 44.5f, 46.1f, 47.6f},
};

/// Next to no low tones go into its tubes, so that a lot of gain stays tight. The loudspeaker brings them back.
constexpr AmpDesign metal{
    .thinnedBelow = 500,
    .thinning = 0.92f,
    .firstRoundedAbove = 6000,
    .leastGain = 5.0f,
    .gainRange = 40.0f,
    .leastBias = 0.1f,
    .coldness = 0.004f,
    .coupledAbove = 150,
    .secondRoundedAbove = 5000,
    .secondGain = 8.0f,
    .secondMore = 0.0f,
    .secondBias = 0.0f,
    .bassBelow = 130,
    .midAbove = 300,
    .midBelow = 1100,
    .trebleAbove = 1800,
    .bassPull = 2.2f,
    .midPull = 0.45f,
    .treblePull = 1.8f,
    .thirdGain = 1.4f,
    .thirdMore = 0.4f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 60, 0, 1}, {Type::bell, 95, 6, 1.3}, {Type::bell, 450, -7, 0.8},
        {Type::bell, 2900, 5, 1}, {Type::bell, 4500, 3, 2},
        {Type::lowPass, 5600, 0, 0.9}, {Type::lowPass, 6200, 0, 0.7},
    }},
    .makeup = {3.8f, 3.0f, 1.8f, 0.7f, -0.2f, -1.0f, -1.5f, -1.9f, -2.3f, -2.7f, -3.0f},
};

/// Deep and round. All low tones go through, and it growls only when it is pushed.
constexpr AmpDesign bass{
    .thinnedBelow = 30,
    .thinning = 0.0f,
    .firstRoundedAbove = 3000,
    .leastGain = 0.3f,
    .gainRange = 60.0f,
    .leastBias = 0.2f,
    .coldness = 0.08f,
    .coupledAbove = 18,
    .secondRoundedAbove = 2600,
    .secondGain = 1.0f,
    .secondMore = 1.8f,
    .secondBias = 0.25f,
    .bassBelow = 110,
    .midAbove = 200,
    .midBelow = 900,
    .trebleAbove = 1200,
    .bassPull = 3.2f,
    .midPull = 0.9f,
    .treblePull = 0.8f,
    .thirdGain = 1.8f,
    .thirdMore = 1.4f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 32, 0, 0.9}, {Type::bell, 65, 5, 1}, {Type::bell, 420, -5, 0.9},
        {Type::bell, 1000, 3, 1.5}, {Type::bell, 2200, 4, 1.5},
        {Type::lowPass, 3400, 0, 0.8}, {Type::lowPass, 4000, 0, 0.7},
    }},
    .makeup = {26.6f, 21.1f, 15.9f, 11.0f, 7.1f, 3.8f, 1.0f, -0.9f, -2.5f, -3.3f, -3.8f},
};

/// As if out of a small radio with a torn loudspeaker. There are only tones around 1 kHz.
constexpr AmpDesign tinyRadio{
    .thinnedBelow = 700,
    .thinning = 0.95f,
    .firstRoundedAbove = 3500,
    .leastGain = 1.5f,
    .gainRange = 40.0f,
    .leastBias = 0.2f,
    .coldness = 0.02f,
    .coupledAbove = 300,
    .secondRoundedAbove = 3500,
    .secondGain = 3.0f,
    .secondMore = 4.0f,
    .secondBias = 0.4f,
    .bassBelow = 500,
    .midAbove = 600,
    .midBelow = 1800,
    .trebleAbove = 2000,
    .bassPull = 0.6f,
    .midPull = 2.0f,
    .treblePull = 0.8f,
    .thirdGain = 3.0f,
    .thirdMore = 2.0f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 420, 0, 1.1}, {Type::highPass, 480, 0, 0.7}, {Type::bell, 950, 5, 2},
        {Type::bell, 1700, 6, 3}, {Type::bell, 2400, 4, 3},
        {Type::lowPass, 2900, 0, 1.1}, {Type::lowPass, 3300, 0, 0.7},
    }},
    .makeup = {-1.7f, -4.4f, -6.2f, -7.7f, -8.8f, -9.5f, -10.0f, -10.6f, -11.1f, -11.4f, -11.6f},
};

/// Glassy and scooped, stays clean for long, with bright highs from its loudspeaker.
constexpr AmpDesign americanClean{
    .thinnedBelow = 100,
    .thinning = 0.4f,
    .firstRoundedAbove = 9000,
    .leastGain = 0.12f,
    .gainRange = 30.0f,
    .leastBias = 0.05f,
    .coldness = 0.03f,
    .coupledAbove = 40,
    .secondRoundedAbove = 9000,
    .secondGain = 0.8f,
    .secondMore = 0.8f,
    .secondBias = 0.1f,
    .bassBelow = 150,
    .midAbove = 300,
    .midBelow = 900,
    .trebleAbove = 1300,
    .bassPull = 1.8f,
    .midPull = 0.55f,
    .treblePull = 1.7f,
    .thirdGain = 1.4f,
    .thirdMore = 1.0f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 65, 0, 1}, {Type::bell, 100, 3, 1.2}, {Type::bell, 480, -5, 0.8},
        {Type::bell, 2700, 4, 1.2}, {Type::bell, 4600, 5, 1.8},
        {Type::lowPass, 6400, 0, 0.9}, {Type::lowPass, 7000, 0, 0.7},
    }},
    .makeup = {35.2f, 30.9f, 26.7f, 22.6f, 18.6f, 14.8f, 11.3f, 8.1f, 5.4f, 3.1f, 1.0f},
};

/// Small, woody and warm. Breaks up early and softly, with rolled-off highs.
constexpr AmpDesign americanTweed{
    .thinnedBelow = 160,
    .thinning = 0.5f,
    .firstRoundedAbove = 3800,
    .leastGain = 0.9f,
    .gainRange = 28.0f,
    .leastBias = 0.3f,
    .coldness = 0.03f,
    .coupledAbove = 30,
    .secondRoundedAbove = 3800,
    .secondGain = 1.0f,
    .secondMore = 1.2f,
    .secondBias = 0.35f,
    .bassBelow = 180,
    .midAbove = 300,
    .midBelow = 1300,
    .trebleAbove = 1400,
    .bassPull = 0.9f,
    .midPull = 2.2f,
    .treblePull = 0.7f,
    .thirdGain = 2.0f,
    .thirdMore = 1.4f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 130, 0, 0.9}, {Type::bell, 240, 2, 1.2}, {Type::bell, 800, 6, 0.9},
        {Type::bell, 1500, 2, 1.2}, {Type::bell, 2600, -3, 2},
        {Type::lowPass, 3500, 0, 0.9}, {Type::lowPass, 4200, 0, 0.7},
    }},
    .makeup = {8.8f, 4.7f, 0.9f, -2.2f, -4.9f, -6.5f, -7.9f, -9.1f, -10.0f, -10.8f, -11.7f},
};

/// Bright and jangling, tight on the lows, and rough when pushed.
constexpr AmpDesign britishChime{
    .thinnedBelow = 320,
    .thinning = 0.8f,
    .firstRoundedAbove = 9000,
    .leastGain = 0.7f,
    .gainRange = 45.0f,
    .leastBias = 0.1f,
    .coldness = 0.06f,
    .coupledAbove = 80,
    .secondRoundedAbove = 9000,
    .secondGain = 1.0f,
    .secondMore = 1.6f,
    .secondBias = 0.2f,
    .bassBelow = 120,
    .midAbove = 350,
    .midBelow = 1500,
    .trebleAbove = 2000,
    .bassPull = 0.8f,
    .midPull = 1.6f,
    .treblePull = 2.2f,
    .thirdGain = 2.2f,
    .thirdMore = 1.6f,
    .evening = 0.0f,
    .speaker = {{
        {Type::highPass, 120, 0, 0.9}, {Type::bell, 200, 1, 1.2}, {Type::bell, 700, 3, 1},
        {Type::bell, 2300, 7, 1.3}, {Type::bell, 4000, 5, 2},
        {Type::lowPass, 5600, 0, 0.9}, {Type::lowPass, 6200, 0, 0.7},
    }},
    .makeup = {11.5f, 6.7f, 2.7f, -0.7f, -3.2f, -5.0f, -6.4f, -7.2f, -8.2f, -8.9f, -9.3f},
};

/// Compact combo box: tighter low end, boxy woody midrange, crisp top.
constexpr BoxDesign smallBox{
    .speaker = {{
        {Type::highPass, 145, 0, 1.0}, {Type::bell, 230, 1.5, 1.3}, {Type::bell, 780, 5.5, 1.15},
        {Type::bell, 1650, -2.5, 1.3}, {Type::bell, 3600, 4.5, 1.3},
        {Type::lowPass, 5800, 0, 0.95}, {Type::lowPass, 6800, 0, 0.7},
    }},
    .makeupDb = -1.9f,
};

/// Open-back cabinet: airy mids, slightly lighter sub-bass, natural presence.
constexpr BoxDesign openBox{
    .speaker = {{
        {Type::highPass, 95, 0, 0.75}, {Type::bell, 165, -2.0, 0.95}, {Type::bell, 1050, 2.5, 0.8},
        {Type::bell, 3200, 3.5, 0.9}, {Type::bell, 5400, 2.5, 1.4},
        {Type::lowPass, 7400, 0, 0.8}, {Type::lowPass, 9000, 0, 0.7},
    }},
    .makeupDb = 0.8f,
};

/// Large closed-back stack: deep resonant low-mid punch, smooth upper-mid scoop, big weight.
constexpr BoxDesign wallBox{
    .speaker = {{
        {Type::highPass, 55, 0, 1.15}, {Type::bell, 92, 6.5, 1.35}, {Type::bell, 210, 2.5, 1.2},
        {Type::bell, 850, -5.5, 0.85}, {Type::bell, 2500, 2.5, 1.1},
        {Type::lowPass, 4300, 0, 0.95}, {Type::lowPass, 5000, 0, 0.7},
    }},
    .makeupDb = -2.4f,
};

constexpr float directMakeupDb = 0.5f;

/// Off-axis at the speaker edge: smoother, darker highs and warmer upper mids.
constexpr MicDesign nearRimMic{
    .filters = {{
        {Type::bell, 320, 1.5, 0.8}, {Type::bell, 2600, -3.5, 0.9}, {Type::highShelf, 2600, -6.5, 0.65},
    }},
    .makeupDb = -0.3f,
};

/// Stepped back on-axis: gentler proximity bass, slightly more open upper-mid balance (zero delay).
constexpr MicDesign farCenterMic{
    .filters = {{
        {Type::lowShelf, 165, -5.5, 0.7}, {Type::bell, 1500, 2.5, 0.8}, {Type::highShelf, 5500, -2.0, 0.7},
    }},
    .makeupDb = 1.3f,
};

/// Stepped back off-axis: softest, roundest tone that sits back in a mix (zero delay).
constexpr MicDesign farRimMic{
    .filters = {{
        {Type::lowShelf, 165, -4.5, 0.7}, {Type::bell, 2200, -4.0, 0.75}, {Type::highShelf, 2200, -10.5, 0.65},
    }},
    .makeupDb = 1.8f,
};

} // namespace

const AmpDesign& designOf(Amp::Model model)
{
    switch (model) {
    case Amp::Model::britishCrunch: break;
    case Amp::Model::acoustic: return acoustic;
    case Amp::Model::metal: return metal;
    case Amp::Model::bass: return bass;
    case Amp::Model::tinyRadio: return tinyRadio;
    case Amp::Model::americanClean: return americanClean;
    case Amp::Model::americanTweed: return americanTweed;
    case Amp::Model::britishChime: return britishChime;
    }
    return britishCrunch;
}

const BoxDesign& boxDesignOf(Amp::Box box)
{
    switch (box) {
    case Amp::Box::smallBox: return smallBox;
    case Amp::Box::open: return openBox;
    case Amp::Box::wall: return wallBox;
    case Amp::Box::standard:
    case Amp::Box::direct:
        break;
    }
    return smallBox;
}

const MicDesign& micDesignOf(Amp::Mic mic)
{
    switch (mic) {
    case Amp::Mic::nearRim: return nearRimMic;
    case Amp::Mic::farCenter: return farCenterMic;
    case Amp::Mic::farRim: return farRimMic;
    case Amp::Mic::nearCenter:
        break;
    }
    return nearRimMic;
}

Loudspeaker::Part directDcBlocker()
{
    return {Type::highPass, 20, 0, 0.7071067811865475};
}

float voicingMakeupDb(Amp::Box box, Amp::Mic mic)
{
    if (box == Amp::Box::standard && mic == Amp::Mic::nearCenter)
        return 0.0f;
    float boxDb = 0.0f;
    switch (box) {
    case Amp::Box::standard: break;
    case Amp::Box::smallBox: boxDb = smallBox.makeupDb; break;
    case Amp::Box::open: boxDb = openBox.makeupDb; break;
    case Amp::Box::wall: boxDb = wallBox.makeupDb; break;
    case Amp::Box::direct: boxDb = directMakeupDb; break;
    }
    float micDb = 0.0f;
    switch (mic) {
    case Amp::Mic::nearCenter: break;
    case Amp::Mic::nearRim: micDb = nearRimMic.makeupDb; break;
    case Amp::Mic::farCenter: micDb = farCenterMic.makeupDb; break;
    case Amp::Mic::farRim: micDb = farRimMic.makeupDb; break;
    }
    return boxDb + micDb;
}

float makeupFor(Amp::Model model, float gain)
{
    const auto& makeup = designOf(model).makeup;
    const float place = gain / 100 * static_cast<float>(makeup.size() - 1);
    const auto before = std::min(static_cast<std::size_t>(place), makeup.size() - 2);
    return std::lerp(makeup[before], makeup[before + 1], place - static_cast<float>(before));
}

} // namespace iconsequence
