#include "CutoutDeck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

namespace iconsequence::mixer::CutoutDeck {

namespace {

struct Rgb {
    float r = 0.0f, g = 0.0f, b = 0.0f;
};

constexpr Rgb operator+(Rgb a, Rgb b)
{
    return {a.r + b.r, a.g + b.g, a.b + b.b};
}
constexpr Rgb operator-(Rgb a, Rgb b)
{
    return {a.r - b.r, a.g - b.g, a.b - b.b};
}
constexpr Rgb operator*(Rgb a, float s)
{
    return {a.r * s, a.g * s, a.b * s};
}
constexpr Rgb lerp(Rgb a, Rgb b, float t)
{
    return a + (b - a) * t;
}

Rgb toRgb(juce::Colour c)
{
    return {static_cast<float>(c.getRed()), static_cast<float>(c.getGreen()), static_cast<float>(c.getBlue())};
}

juce::uint8 toByte(float v)
{
    return static_cast<juce::uint8>(juce::jlimit(0, 255, juce::roundToInt(v)));
}

constexpr float sq(float x)
{
    return x * x;
}

float smoothStep(float edge0, float edge1, float x)
{
    const float t = juce::jlimit(0.0f, 1.0f, (x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

// Centralized backlit glass meter colour stops (deep saturated rim, vivid body, luminous hot inner core).
struct ColourStop {
    float t;
    Rgb rgb;
};

constexpr std::array<ColourStop, 5> stopsLo{{{0.0f, {0.0f, 118.0f, 34.0f}},
                                             {0.50f, {0.0f, 128.0f, 38.0f}},
                                             {0.72f, {164.0f, 108.0f, 0.0f}},
                                             {0.88f, {176.0f, 38.0f, 0.0f}},
                                             {1.0f, {148.0f, 4.0f, 10.0f}}}};

constexpr std::array<ColourStop, 5> stopsMi{{{0.0f, {0.0f, 228.0f, 72.0f}},
                                             {0.50f, {18.0f, 238.0f, 68.0f}},
                                             {0.72f, {255.0f, 204.0f, 0.0f}},
                                             {0.88f, {255.0f, 88.0f, 0.0f}},
                                             {1.0f, {248.0f, 20.0f, 22.0f}}}};

constexpr std::array<ColourStop, 5> stopsHi{{{0.0f, {125.0f, 255.0f, 156.0f}},
                                             {0.50f, {152.0f, 255.0f, 138.0f}},
                                             {0.72f, {255.0f, 248.0f, 136.0f}},
                                             {0.88f, {255.0f, 188.0f, 96.0f}},
                                             {1.0f, {255.0f, 124.0f, 90.0f}}}};

Rgb sampleStops(const std::array<ColourStop, 5>& stops, float t)
{
    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        if (t <= stops[i + 1].t) {
            const float span = std::max(1e-6f, stops[i + 1].t - stops[i].t);
            return lerp(stops[i].rgb, stops[i + 1].rgb, juce::jlimit(0.0f, 1.0f, (t - stops[i].t) / span));
        }
    }
    return stops.back().rgb;
}

constexpr Rgb inkRgb{12.0f, 16.0f, 22.0f};
constexpr float m0 = 0.08f, m1 = 0.92f;
constexpr float s0 = m0 + 0.05f, s1 = m1 - 0.05f;
constexpr float hx0 = 0.04f, hx1 = 0.97f;

// Separable 1D Gaussian blur on an RGB float buffer (used only when building cached images once per size/scale/skin).
void gaussianBlurRgb(const std::vector<Rgb>& src, std::vector<Rgb>& dst, int width, int height, float sigmaPx)
{
    dst.assign(src.size(), Rgb{});
    if (sigmaPx <= 0.1f || width <= 0 || height <= 0) {
        dst = src;
        return;
    }
    const int radius = std::max(1, static_cast<int>(std::ceil(sigmaPx * 3.0f)));
    std::vector<float> kernel(static_cast<size_t>(2 * radius + 1));
    float sum = 0.0f;
    const float inv2Sigma2 = 1.0f / (2.0f * sigmaPx * sigmaPx);
    for (int k = -radius; k <= radius; ++k) {
        const float w = std::exp(-static_cast<float>(k * k) * inv2Sigma2);
        kernel[static_cast<size_t>(k + radius)] = w;
        sum += w;
    }
    for (float& w : kernel)
        w /= sum;

    std::vector<Rgb> temp(src.size());
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            Rgb acc{};
            for (int k = -radius; k <= radius; ++k) {
                const int sx = juce::jlimit(0, width - 1, x + k);
                const float kw = kernel[static_cast<size_t>(k + radius)];
                const Rgb& p = src[row + static_cast<size_t>(sx)];
                acc.r += p.r * kw;
                acc.g += p.g * kw;
                acc.b += p.b * kw;
            }
            temp[row + static_cast<size_t>(x)] = acc;
        }
    }
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            Rgb acc{};
            for (int k = -radius; k <= radius; ++k) {
                const int sy = juce::jlimit(0, height - 1, y + k);
                const float kw = kernel[static_cast<size_t>(k + radius)];
                const Rgb& p = temp[static_cast<size_t>(sy) * static_cast<size_t>(width) + static_cast<size_t>(x)];
                acc.r += p.r * kw;
                acc.g += p.g * kw;
                acc.b += p.b * kw;
            }
            dst[row + static_cast<size_t>(x)] = acc;
        }
    }
}

struct CachedHole {
    juce::Image bevel;   // Outer milled bevel lip around the hole (bevelPad margin, transparent inside/outside)
    juce::Image offHole; // Cutout hole interior with lev = 0 (unlit smoked tinted glass + marks + pit walls)
    juce::Image litHole; // Cutout hole interior with lev = 1 (backlit glowing glass + internal bloom + marks + pit walls)
    juce::Image rimGlow; // Outer rim glow spill (glowPad margin, transparent inside hole)
};

struct CacheKey {
    int holeW10 = 0;
    int holeH10 = 0;
    int scale100 = 0;
    juce::uint32 faceArgb = 0;
    juce::uint32 wallTopArgb = 0;
    bool isStrip = false;

    auto operator<=>(const CacheKey&) const = default;
};

// Holds the images until JUCE shuts down, before its native image backend does.
class Holes final : private juce::DeletedAtShutdown {
public:
    ~Holes() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(Holes, false)

    std::map<CacheKey, CachedHole> byKey;
};

CachedHole renderHoleImages(const Geometry& geom, const DeckPalette& palette, float scale)
{
    const float wU = geom.hole.getWidth();
    const float hU = geom.hole.getHeight();
    const float fullWU = wU + 2.0f * glowPad;
    const float fullHU = hU + 2.0f * glowPad;
    const int fullW = std::max(1, juce::roundToInt(std::ceil(fullWU * scale)));
    const int fullH = std::max(1, juce::roundToInt(std::ceil(fullHU * scale)));
    const float perPxX = fullWU / static_cast<float>(fullW);
    const float perPxY = fullHU / static_cast<float>(fullH);

    const float xa = glowPad;
    const float xb = glowPad + wU;
    const float yt = glowPad;
    const float yb = glowPad + hU;
    const float cy = (yt + yb) * 0.5f;
    const float hh = (yb - yt) * 0.5f;
    const float t0 = yt + (geom.t0 - geom.hole.getY());
    const float t1 = yt + (geom.t1 - geom.hole.getY());
    const float wallW = xb - xa;

    std::array<float, 3> marks{};
    const std::array<double, 3> decibels{-6.0, -12.0, -24.0};
    for (size_t i = 0; i < marks.size(); ++i) {
        const float pos = static_cast<float>(std::sqrt(std::pow(10.0, decibels[i] / 20.0)));
        marks[i] = t1 - (t1 - t0) * pos;
    }

    const Rgb faceC = toRgb(palette.face);
    const Rgb hiC = toRgb(palette.hi);
    const Rgb loC = toRgb(palette.lo);
    const Rgb wallTC = toRgb(palette.wallTop);
    const Rgb wallBC = toRgb(palette.wallBot);
    const Rgb ridgeC = toRgb(palette.ridge);
    const Rgb rHi = {std::min(255.0f, faceC.r * 1.18f + 8.0f), std::min(255.0f, faceC.g * 1.18f + 8.0f),
                     std::min(255.0f, faceC.b * 1.18f + 8.0f)};
    const Rgb rLo = faceC * 0.28f;

    const size_t total = static_cast<size_t>(fullW) * static_cast<size_t>(fullH);
    std::vector<Rgb> pitWallBuf(total);
    std::vector<Rgb> offRampBuf(total);
    std::vector<Rgb> litRampBuf(total);
    std::vector<Rgb> emitBuf(total);
    std::vector<float> hMaskBuf(total);
    std::vector<float> onRampBuf(total);
    std::vector<float> innBuf(total);
    std::vector<float> seamMulBuf(total);
    std::vector<float> spillMaskBuf(total);

    const float barSpan = (t1 - t0) / static_cast<float>(ledCount);
    const float barGap = 0.38f * (hU / baseHoleHeight);

    for (int py = 0; py < fullH; ++py) {
        const float uy = (static_cast<float>(py) + 0.5f) * perPxY;
        const size_t row = static_cast<size_t>(py) * static_cast<size_t>(fullW);
        for (int px = 0; px < fullW; ++px) {
            const float ux = (static_cast<float>(px) + 0.5f) * perPxX;
            const size_t idx = row + static_cast<size_t>(px);

            // Cutout hole signed distance: rounded TOP-LEFT inner corner only, crisp 90 deg bottom-left.
            const bool inTlBox = (ux < xa + geom.topLeftR) && (uy < yt + geom.topLeftR);
            const float dTl = geom.topLeftR - std::hypot(ux - (xa + geom.topLeftR), uy - (yt + geom.topLeftR));
            const float dRect = std::min(std::min(ux - xa, xb - ux), std::min(uy - yt, yb - uy));
            const float sdHole = inTlBox ? dTl : dRect;
            const float hMask = juce::jlimit(0.0f, 1.0f, sdHole * scale + 0.5f);
            hMaskBuf[idx] = hMask;

            const float u = juce::jlimit(0.0f, 1.0f, (xb - ux) / wallW);
            const float w = 1.0f - u;
            const float k = (hh - geom.taper * u) / hh;
            const float rampTop = cy - (hh - geom.taper * u);
            const float rampBot = cy + (hh - geom.taper * u);

            const bool isTopWall = uy < rampTop;
            if (isTopWall) {
                const float twFrac = juce::jlimit(0.0f, 1.0f, (uy - yt) / std::max(0.5f, rampTop - yt));
                pitWallBuf[idx] = wallTC * (0.76f + 0.24f * w) * (1.0f - 0.16f * twFrac);
            } else {
                const float bwFrac = juce::jlimit(0.0f, 1.0f, (yb - uy) / std::max(0.5f, yb - rampBot));
                pitWallBuf[idx] = wallBC * (0.74f + 0.26f * w) * (0.96f - 0.24f * bwFrac);
            }

            const float seamTop = std::exp(-sq((uy - rampTop) / 0.55f));
            const float seamBot = std::exp(-sq((uy - rampBot) / 0.55f));
            const float leftCliff = std::exp(-sq((ux - xa) / 0.55f));
            seamMulBuf[idx] = (1.0f - 0.32f * seamTop - 0.22f * seamBot) * (1.0f - 0.50f * leftCliff);

            const float v = cy + (uy - cy) / std::max(0.05f, k);
            const float onRamp = juce::jlimit(0.0f, 1.0f, (hh - std::abs(v - cy)) * scale * 0.9f + 0.5f);
            onRampBuf[idx] = onRamp;

            // Angled metal ramp housing shading.
            const float cliffSh = 1.0f - 0.65f * std::exp(-sq((ux - xa) / 2.2f));
            const float topCast =
                1.0f - 0.40f * std::pow(u, 0.7f) * std::exp(-sq(std::max(0.0f, uy - rampTop) / 5.5f));
            Rgb baseRc = lerp(rLo, rHi, std::pow(w, 1.15f)) * (cliffSh * topCast);

            const float innX = juce::jlimit(0.0f, 1.0f, std::min(w - m0, m1 - w) * wallW * scale + 0.5f);
            const float innY =
                juce::jlimit(0.0f, 1.0f, std::min(v - (t0 - 1.4f), (t1 + 1.4f) - v) * scale + 0.5f);
            const float inn = innX * innY;
            innBuf[idx] = inn;

            const Rgb glassBg = Rgb{7.0f, 10.0f, 13.0f} * (0.7f + 0.4f * w);
            baseRc = lerp(baseRc, glassBg, inn);

            const float segX = juce::jlimit(0.0f, 1.0f, std::min(w - s0, s1 - w) * wallW * scale + 0.5f);
            const float gu = juce::jlimit(-1.0f, 1.0f, (w - (s0 + s1) * 0.5f) / ((s1 - s0) * 0.5f));
            const float coreK = 1.0f - smoothStep(0.05f, 1.12f, std::abs(gu) * 0.92f);
            const float dep = (0.68f + 0.36f * std::pow(w, 0.75f)) * (0.82f + 0.18f * topCast);

            Rgb offRc = baseRc;
            Rgb litRc = baseRc;

            // Evaluate only the nearest bar(s) at v for O(1) per pixel.
            if (segX > 0.0f && v >= t0 - 2.0f && v <= t1 + 2.0f) {
                const int approx = static_cast<int>(std::floor((t1 - v) / barSpan));
                for (int i = std::max(0, approx - 1); i <= std::min(ledCount - 1, approx + 1); ++i) {
                    const float b = t1 - static_cast<float>(i + 1) * barSpan + barGap;
                    const float e = t1 - static_cast<float>(i) * barSpan - barGap;
                    const float mY = juce::jlimit(0.0f, 1.0f, std::min(v - b, e - v) * scale + 0.5f);
                    const float m = segX * mY;
                    if (m <= 0.0f)
                        continue;

                    const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(ledCount);
                    const Rgb cLo = sampleStops(stopsLo, t);
                    const Rgb cMi = sampleStops(stopsMi, t);
                    const Rgb cHi = sampleStops(stopsHi, t);

                    // Unlit smoked tinted glass bar
                    const Rgb offBase = cLo * 0.22f + Rgb{7.0f, 9.0f, 11.0f};
                    const Rgb offBar = offBase * (0.72f + 0.35f * coreK) * (0.72f + 0.30f * w);
                    offRc = lerp(offRc, offBar, m);

                    // Lit backlit studio glass bar with radial hot core and soft vertical lens bevel
                    Rgb bar = coreK < 0.55f ? lerp(cLo, cMi, coreK / 0.55f)
                                            : lerp(cMi, cHi, (coreK - 0.55f) / 0.45f);
                    const float vc = (b + e) * 0.5f;
                    const float vh = std::max(0.5f, (e - b) * 0.5f);
                    const float vyN = juce::jlimit(0.0f, 1.0f, std::abs(v - vc) / vh);
                    bar = bar * (0.86f + 0.18f * (1.0f - vyN * vyN)) * dep;
                    litRc = lerp(litRc, bar, m);

                    const float em = m * onRamp * hMask;
                    emitBuf[idx].r += (cMi.r / 255.0f) * em;
                    emitBuf[idx].g += (cMi.g / 255.0f) * em;
                    emitBuf[idx].b += (cMi.b / 255.0f) * em;
                }
            }

            offRampBuf[idx] = offRc;
            litRampBuf[idx] = litRc;
            const float outDist = std::max(0.0f, -sdHole);
            const float rimFalloff = 1.0f - smoothStep(0.4f, 2.2f, outDist);
            spillMaskBuf[idx] =
                (1.0f - hMask * onRamp * inn) * juce::jlimit(0.0f, 1.0f, (ux - (xa - 2.2f)) / 2.2f) * rimFalloff;
        }
    }

    // Internal backlit glass bloom (sigma = 2.4u) and outer rim glow spill (sigma = 3.4u).
    std::vector<Rgb> glIn, glOut;
    gaussianBlurRgb(emitBuf, glIn, fullW, fullH, 2.4f * scale);
    gaussianBlurRgb(emitBuf, glOut, fullW, fullH, 3.4f * scale);

    // Build the 4 output images.
    const int holeW = std::max(1, juce::roundToInt(std::ceil(wU * scale)));
    const int holeH = std::max(1, juce::roundToInt(std::ceil(hU * scale)));
    const float holePerX = wU / static_cast<float>(holeW);
    const float holePerY = hU / static_cast<float>(holeH);

    const float bevWU = wU + 2.0f * bevelPad;
    const float bevHU = hU + 2.0f * bevelPad;
    const int bevW = std::max(1, juce::roundToInt(std::ceil(bevWU * scale)));
    const int bevH = std::max(1, juce::roundToInt(std::ceil(bevHU * scale)));
    const float bevPerX = bevWU / static_cast<float>(bevW);
    const float bevPerY = bevHU / static_cast<float>(bevH);

    CachedHole out;
    out.bevel = juce::Image{juce::Image::ARGB, bevW, bevH, true};
    out.offHole = juce::Image{juce::Image::ARGB, holeW, holeH, true};
    out.litHole = juce::Image{juce::Image::ARGB, holeW, holeH, true};
    out.rimGlow = juce::Image{juce::Image::ARGB, fullW, fullH, true};

    // 1) Outer milled bevel image (only outside the hole, transparent elsewhere).
    {
        const juce::Image::BitmapData bd{out.bevel, juce::Image::BitmapData::writeOnly};
        const float bxa = bevelPad, bxb = bevelPad + wU;
        const float byt = bevelPad, byb = bevelPad + hU;
        for (int py = 0; py < bevH; ++py) {
            const float uy = (static_cast<float>(py) + 0.5f) * bevPerY;
            for (int px = 0; px < bevW; ++px) {
                const float ux = (static_cast<float>(px) + 0.5f) * bevPerX;
                const bool inTlBox = (ux < bxa + geom.topLeftR) && (uy < byt + geom.topLeftR);
                const float dTl = geom.topLeftR - std::hypot(ux - (bxa + geom.topLeftR), uy - (byt + geom.topLeftR));
                const float dRect = std::min(std::min(ux - bxa, bxb - ux), std::min(uy - byt, byb - uy));
                const float sdHole = inTlBox ? dTl : dRect;
                if (sdHole >= 0.0f)
                    continue;

                Rgb col = faceC;
                float totalA = 0.0f;

                const float dBot = uy - byb;
                if (dBot >= 0.0f && dBot <= 1.2f && ux >= bxa - 0.8f && ux <= bxb + 0.8f) {
                    const float a = juce::jlimit(0.0f, 1.0f, 1.0f - dBot / 1.2f) * 0.62f;
                    col = lerp(col, hiC, a);
                    totalA = std::max(totalA, a);
                }
                const float dOut = -sdHole;
                if (dOut <= 1.15f && ((uy <= byt + 0.2f) || (ux <= bxa + 0.2f) || inTlBox) && uy <= byb + 0.4f &&
                    ux <= bxb + 0.4f) {
                    const float a = juce::jlimit(0.0f, 1.0f, 1.0f - dOut / 1.15f) * 0.52f;
                    col = lerp(col, loC, a);
                    totalA = std::max(totalA, a);
                }
                const float dRight = ux - bxb;
                if (dRight >= 0.0f && dRight <= 1.2f && uy >= byt && uy <= byb) {
                    const float a = juce::jlimit(0.0f, 1.0f, 1.0f - dRight / 1.2f) * 0.48f;
                    col = lerp(col, ridgeC, a);
                    totalA = std::max(totalA, a);
                }
                if (totalA > 0.001f) {
                    // Recover the effective over-blend colour so compositing over faceC reproduces col exactly.
                    const Rgb eff{(col.r - faceC.r * (1.0f - totalA)) / totalA,
                                  (col.g - faceC.g * (1.0f - totalA)) / totalA,
                                  (col.b - faceC.b * (1.0f - totalA)) / totalA};
                    bd.setPixelColour(px, py, juce::Colour::fromRGBA(toByte(eff.r), toByte(eff.g), toByte(eff.b),
                                                                     toByte(totalA * 255.0f)));
                }
            }
        }
    }

    // 2) Finalize offHole, litHole (with internal glass bloom, cover glaze, rim bevel, dB marks, pit-wall spill),
    //    and rimGlow (outer deck colored glow spill).
    auto sampleFull = [&](float ux, float uy) -> size_t {
        const int sx = juce::jlimit(0, fullW - 1, static_cast<int>(std::floor(ux / perPxX)));
        const int sy = juce::jlimit(0, fullH - 1, static_cast<int>(std::floor(uy / perPxY)));
        return static_cast<size_t>(sy) * static_cast<size_t>(fullW) + static_cast<size_t>(sx);
    };

    const auto applyGlassOverlayAndMarks = [&](Rgb rc, float w, float v, float inn, float segX, float gu) {
        // Continuous glossy glass cover pane with a restrained subtle shine.
        const float glassStreak =
            std::exp(-sq((gu - 0.34f) / 0.26f)) * 0.06f + std::exp(-sq((gu + 0.55f) / 0.14f)) * 0.02f;
        const float vNorm = (v - t0) / std::max(1.0f, t1 - t0);
        const float topGlass = (1.0f - smoothStep(0.0f, 0.14f, vNorm)) * 0.065f;
        const float glaze = juce::jlimit(0.0f, 0.12f, (glassStreak + topGlass) * inn);
        rc = lerp(rc, Rgb{255.0f, 255.0f, 255.0f}, glaze);

        // Subtle glass rim bevel around the meter lens.
        const float rimLine = inn * (1.0f - segX);
        if (rimLine > 0.0f)
            rc = lerp(rc, Rgb{155.0f, 175.0f, 195.0f} * (0.45f + 0.55f * w), rimLine * 0.45f);

        // Small triangular dB reference marks (-6, -12, -24 dB).
        for (const float q : marks) {
            if (std::abs(v - q) > 3.0f)
                continue;
            for (const auto& [edge, sg] : {std::pair{hx0 + 0.02f, 1.0f}, {hx1 - 0.02f, -1.0f}}) {
                const float z = (w - edge) * sg * wallW;
                if (z <= -0.2f)
                    continue;
                const float m = juce::jlimit(0.0f, 1.0f, (2.5f - z - std::abs(v - q) * 1.35f) * scale * 0.7f + 0.5f);
                if (m > 0.0f)
                    rc = lerp(rc, Rgb{238.0f, 243.0f, 248.0f} * (0.58f + 0.42f * juce::jlimit(0.0f, 1.0f, w)), m);
            }
        }
        return rc;
    };

    {
        const juce::Image::BitmapData bdOff{out.offHole, juce::Image::BitmapData::writeOnly};
        const juce::Image::BitmapData bdLit{out.litHole, juce::Image::BitmapData::writeOnly};

        for (int py = 0; py < holeH; ++py) {
            const float uy = yt + (static_cast<float>(py) + 0.5f) * holePerY;
            for (int px = 0; px < holeW; ++px) {
                const float ux = xa + (static_cast<float>(px) + 0.5f) * holePerX;
                const size_t idx = sampleFull(ux, uy);
                const float hMask = hMaskBuf[idx];
                if (hMask <= 0.001f)
                    continue;

                const float u = juce::jlimit(0.0f, 1.0f, (xb - ux) / wallW);
                const float w = 1.0f - u;
                const float k = (hh - geom.taper * u) / hh;
                const float v = cy + (uy - cy) / std::max(0.05f, k);
                const float onRamp = onRampBuf[idx];
                const float inn = innBuf[idx];
                const float segX = juce::jlimit(0.0f, 1.0f, std::min(w - s0, s1 - w) * wallW * scale + 0.5f);
                const float gu = juce::jlimit(-1.0f, 1.0f, (w - (s0 + s1) * 0.5f) / ((s1 - s0) * 0.5f));
                const float seamMul = seamMulBuf[idx];

                // Unlit hole pixel
                const Rgb offRc = applyGlassOverlayAndMarks(offRampBuf[idx], w, v, inn, segX, gu);
                const Rgb offC = lerp(pitWallBuf[idx], offRc, onRamp) * seamMul;
                bdOff.setPixelColour(px, py, juce::Colour::fromRGBA(toByte(offC.r), toByte(offC.g), toByte(offC.b),
                                                                    toByte(hMask * 255.0f)));

                // Lit hole pixel (with internal backlit glass bloom screen-blended into the glass well!)
                Rgb litRc = litRampBuf[idx];
                if (inn > 0.0f) {
                    const Rgb& gi = glIn[idx];
                    const float sr = juce::jlimit(0.0f, 1.0f, litRc.r / 255.0f);
                    const float sg = juce::jlimit(0.0f, 1.0f, litRc.g / 255.0f);
                    const float sb = juce::jlimit(0.0f, 1.0f, litRc.b / 255.0f);
                    litRc.r = (1.0f - (1.0f - sr) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.r * 0.42f * inn))) * 255.0f;
                    litRc.g = (1.0f - (1.0f - sg) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.g * 0.42f * inn))) * 255.0f;
                    litRc.b = (1.0f - (1.0f - sb) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.b * 0.42f * inn))) * 255.0f;
                }
                litRc = applyGlassOverlayAndMarks(litRc, w, v, inn, segX, gu);
                Rgb litC = lerp(pitWallBuf[idx], litRc, onRamp) * seamMul;

                // Pit-wall colored glow spill inside the hole (outside the glass lens)
                const float sm = spillMaskBuf[idx];
                if (sm > 0.0f) {
                    const Rgb& go = glOut[idx];
                    const float sr = juce::jlimit(0.0f, 1.0f, litC.r / 255.0f);
                    const float sg = juce::jlimit(0.0f, 1.0f, litC.g / 255.0f);
                    const float sb = juce::jlimit(0.0f, 1.0f, litC.b / 255.0f);
                    litC.r = (1.0f - (1.0f - sr) * (1.0f - juce::jlimit(0.0f, 1.0f, go.r * 0.38f * sm))) * 255.0f;
                    litC.g = (1.0f - (1.0f - sg) * (1.0f - juce::jlimit(0.0f, 1.0f, go.g * 0.38f * sm))) * 255.0f;
                    litC.b = (1.0f - (1.0f - sb) * (1.0f - juce::jlimit(0.0f, 1.0f, go.b * 0.38f * sm))) * 255.0f;
                }
                bdLit.setPixelColour(px, py, juce::Colour::fromRGBA(toByte(litC.r), toByte(litC.g), toByte(litC.b),
                                                                    toByte(hMask * 255.0f)));
            }
        }
    }

    // 3) Outer rim glow spill image (outside hole only, soft colored glow onto the flat deck rim).
    {
        const juce::Image::BitmapData bdGlow{out.rimGlow, juce::Image::BitmapData::writeOnly};
        for (int py = 0; py < fullH; ++py) {
            const size_t row = static_cast<size_t>(py) * static_cast<size_t>(fullW);
            for (int px = 0; px < fullW; ++px) {
                const size_t idx = row + static_cast<size_t>(px);
                const float outMask = (1.0f - hMaskBuf[idx]) * spillMaskBuf[idx];
                if (outMask <= 0.001f)
                    continue;
                const Rgb& go = glOut[idx];
                const float gr = juce::jlimit(0.0f, 1.0f, go.r * 0.38f * outMask);
                const float gg = juce::jlimit(0.0f, 1.0f, go.g * 0.38f * outMask);
                const float gb = juce::jlimit(0.0f, 1.0f, go.b * 0.38f * outMask);
                const float a = std::max({gr, gg, gb});
                if (a > 0.002f) {
                    bdGlow.setPixelColour(
                        px, py,
                        juce::Colour::fromRGBA(toByte(gr / a * 255.0f), toByte(gg / a * 255.0f),
                                               toByte(gb / a * 255.0f), toByte(a * 255.0f)));
                }
            }
        }
    }

    return out;
}

const CachedHole& cachedHoleFor(const Geometry& geom, bool isStrip, float scale)
{
    const auto palette = deckPalette(isStrip);
    const CacheKey key{juce::roundToInt(geom.hole.getWidth() * 10.0f),
                       juce::roundToInt(geom.hole.getHeight() * 10.0f),
                       juce::roundToInt(scale * 100.0f),
                       palette.face.getARGB(),
                       palette.wallTop.getARGB(),
                       isStrip};
    auto& cache = Holes::getInstance()->byKey;
    if (const auto it = cache.find(key); it != cache.end())
        return it->second;
    if (cache.size() >= 16)
        cache.clear(); // Skin/scale switch keeps memory bounded.
    return cache.emplace(key, renderHoleImages(geom, palette, scale)).first->second;
}

juce::Path slantedBand(const Geometry& geom, float w0, float w1, float vTop, float vBot)
{
    const float x0 = geom.hole.getX() + geom.hole.getWidth() * w0;
    const float x1 = geom.hole.getX() + geom.hole.getWidth() * w1;
    juce::Path p;
    p.startNewSubPath(x0, geom.screenY(w0, vTop));
    p.lineTo(x1, geom.screenY(w1, vTop));
    p.lineTo(x1, geom.screenY(w1, vBot));
    p.lineTo(x0, geom.screenY(w0, vBot));
    p.closeSubPath();
    return p;
}

} // namespace

DeckPalette deckPalette(bool isStrip)
{
    // RibBit default skin values for the shaded-slate cutout deck.
    if (look::colour::panel == look::Skin{}.panel && look::colour::groupOutline == look::Skin{}.groupOutline) {
        if (!isStrip) {
            return {.face = juce::Colour::fromRGB(34, 43, 56),
                    .hi = juce::Colour::fromRGB(76, 89, 108),
                    .lo = juce::Colour::fromRGB(14, 19, 27),
                    .well = juce::Colour::fromRGB(8, 11, 16),
                    .wallTop = juce::Colour::fromRGB(25, 33, 44),
                    .wallBot = juce::Colour::fromRGB(62, 74, 92),
                    .ridge = juce::Colour::fromRGB(106, 120, 140)};
        }
        return {.face = juce::Colour::fromRGB(100, 111, 127),
                .hi = juce::Colour::fromRGB(162, 173, 188),
                .lo = juce::Colour::fromRGB(54, 62, 74),
                .well = juce::Colour::fromRGB(22, 27, 34),
                .wallTop = juce::Colour::fromRGB(72, 82, 96),
                .wallBot = juce::Colour::fromRGB(132, 144, 159),
                .ridge = juce::Colour::fromRGB(192, 202, 216)};
    }

    const bool isLight = look::colour::panel.getPerceivedBrightness() > 0.55f;
    if (isLight) {
        if (!isStrip) {
            const auto face = look::colour::panel.interpolatedWith(look::colour::control, 0.58f);
            return {.face = face,
                    .hi = face.interpolatedWith(juce::Colours::white, 0.72f),
                    .lo = face.interpolatedWith(look::colour::outline, 0.62f),
                    .well = juce::Colour::fromRGB(12, 16, 22),
                    .wallTop = face.interpolatedWith(look::colour::outline, 0.45f),
                    .wallBot = face.interpolatedWith(juce::Colours::white, 0.55f),
                    .ridge = juce::Colours::white};
        }
        const auto face = look::colour::groupOutline.interpolatedWith(juce::Colours::white, 0.08f);
        return {.face = face,
                .hi = face.interpolatedWith(juce::Colours::white, 0.52f),
                .lo = face.interpolatedWith(juce::Colours::black, 0.42f),
                .well = juce::Colour::fromRGB(22, 26, 32),
                .wallTop = face.interpolatedWith(juce::Colours::black, 0.28f),
                .wallBot = face.interpolatedWith(juce::Colours::white, 0.34f),
                .ridge = juce::Colours::white.interpolatedWith(face, 0.28f)};
    }

    // Other dark skins (Lavender, Candy, Gunmetal, dark OwnSkin).
    if (!isStrip) {
        const auto face = look::colour::panel.interpolatedWith(look::colour::control, 0.53f);
        return {.face = face,
                .hi = face.interpolatedWith(look::colour::outline, 0.48f),
                .lo = face.interpolatedWith(juce::Colours::black, 0.58f),
                .well = look::colour::page.darker(0.15f),
                .wallTop = face.interpolatedWith(juce::Colours::black, 0.26f),
                .wallBot = face.interpolatedWith(look::colour::outline, 0.34f),
                .ridge = face.interpolatedWith(look::colour::outline, 0.82f)};
    }
    const auto face = look::colour::groupOutline.interpolatedWith(juce::Colours::white, 0.04f);
    return {.face = face,
            .hi = face.interpolatedWith(juce::Colours::white, 0.40f),
            .lo = face.interpolatedWith(juce::Colours::black, 0.44f),
            .well = face.interpolatedWith(juce::Colours::black, 0.74f),
            .wallTop = face.interpolatedWith(juce::Colours::black, 0.27f),
            .wallBot = face.interpolatedWith(juce::Colours::white, 0.24f),
            .ridge = face.interpolatedWith(juce::Colours::white, 0.60f)};
}

Geometry::Geometry(juce::Rectangle<float> holeBounds)
    : hole(holeBounds),
      cy(holeBounds.getCentreY()),
      hh(std::max(1.0f, holeBounds.getHeight() * 0.5f)),
      taper(baseTaper * (holeBounds.getHeight() / baseHoleHeight)),
      topLeftR(std::min(topLeftRadius, std::min(holeBounds.getWidth() * 0.45f, holeBounds.getHeight() * 0.15f))),
      t0(holeBounds.getY() + 2.5f * (holeBounds.getHeight() / baseHoleHeight)),
      t1(holeBounds.getBottom() - 2.5f * (holeBounds.getHeight() / baseHoleHeight))
{
}

float Geometry::screenY(float w, float v) const
{
    const float u = 1.0f - w;
    const float k = (hh - taper * u) / hh;
    return cy + (v - cy) * k;
}

float Geometry::rampTop(float w) const
{
    return cy - (hh - taper * (1.0f - w));
}

float Geometry::rampBottom(float w) const
{
    return cy + (hh - taper * (1.0f - w));
}

float Geometry::vAtPosition(float position) const
{
    return t1 - (t1 - t0) * juce::jlimit(0.0f, 1.0f, position);
}

int Geometry::litBars(float level)
{
    if (level <= 0.0f)
        return 0;
    return juce::jlimit(1, ledCount, static_cast<int>(std::floor(std::sqrt(level) * static_cast<float>(ledCount) + 0.5f)));
}

juce::Range<float> Geometry::screenYRangeForBars(int firstBar, int endBar) const
{
    const float span = (t1 - t0) / static_cast<float>(ledCount);
    const float vTop = t1 - static_cast<float>(endBar) * span;
    const float vBot = t1 - static_cast<float>(firstBar) * span;
    const float yMin = std::min(screenY(0.0f, vTop), screenY(1.0f, vTop));
    const float yMax = std::max(screenY(0.0f, vBot), screenY(1.0f, vBot));
    return {yMin, yMax};
}

juce::Path Geometry::holeClipPath() const
{
    juce::Path p;
    p.addRoundedRectangle(hole.getX(), hole.getY(), hole.getWidth(), hole.getHeight(), topLeftR, topLeftR, true, false,
                          false, false);
    return p;
}

void paintFlatPlate(juce::Graphics& g, juce::Rectangle<float> plate, bool isStrip)
{
    if (plate.isEmpty())
        return;
    const auto d = deckPalette(isStrip);
    g.setColour(d.lo);
    g.fillRoundedRectangle(plate, 5.0f);
    g.setColour(d.hi);
    g.fillRoundedRectangle(plate.withTrimmedRight(0.8f).withTrimmedBottom(0.8f), 4.6f);
    g.setColour(d.face);
    g.fillRoundedRectangle(plate.withTrimmedLeft(0.7f).withTrimmedTop(0.8f).withTrimmedRight(0.8f).withTrimmedBottom(0.8f),
                           4.2f);
}

void paintOuterBevel(juce::Graphics& g, juce::Rectangle<float> holeBounds, bool isStrip)
{
    if (holeBounds.isEmpty())
        return;
    const auto expanded = holeBounds.expanded(bevelPad);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedHoleFor(Geometry{holeBounds}, isStrip, scale);
    g.setOpacity(1.0f);
    g.drawImage(cached.bevel, expanded);
}

void paintRimGlow(juce::Graphics& g, juce::Rectangle<float> holeBounds, bool isStrip, float level)
{
    const int lit = Geometry::litBars(level);
    if (lit <= 0 || holeBounds.isEmpty())
        return;
    const auto expanded = holeBounds.expanded(glowPad);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;

    const Geometry geom{holeBounds};
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedHoleFor(geom, isStrip, scale);

    const float vCut = geom.t1 - static_cast<float>(lit) * (geom.t1 - geom.t0) / static_cast<float>(ledCount);
    const auto paintBand = [&](float vTop, float vBot, float opacity) {
        juce::Path band;
        band.startNewSubPath(expanded.getX(), geom.screenY(0.0f, vTop));
        band.lineTo(expanded.getRight(), geom.screenY(1.0f, vTop));
        band.lineTo(expanded.getRight(), vBot);
        band.lineTo(expanded.getX(), vBot);
        band.closeSubPath();
        const juce::Graphics::ScopedSaveState saved{g};
        g.reduceClipRegion(band);
        g.setOpacity(opacity);
        g.drawImage(cached.rimGlow, expanded);
    };
    paintBand(vCut, expanded.getBottom(), 1.0f);
    if (lit < ledCount) {
        const auto paintFeather = [&](float vUpper, float vLower, float opacity) {
            juce::Path band;
            band.startNewSubPath(expanded.getX(), geom.screenY(0.0f, vUpper));
            band.lineTo(expanded.getRight(), geom.screenY(1.0f, vUpper));
            band.lineTo(expanded.getRight(), geom.screenY(1.0f, vLower));
            band.lineTo(expanded.getX(), geom.screenY(0.0f, vLower));
            band.closeSubPath();
            const juce::Graphics::ScopedSaveState saved{g};
            g.reduceClipRegion(band);
            g.setOpacity(opacity);
            g.drawImage(cached.rimGlow, expanded);
        };
        paintFeather(std::max(geom.t0, vCut - 1.8f), vCut, 0.55f);
        paintFeather(std::max(geom.t0, vCut - 3.6f), std::max(geom.t0, vCut - 1.8f), 0.22f);
    }
}

void paintRecessedFader(juce::Graphics& g, juce::Rectangle<float> holeBounds, bool isStrip, float position, float level,
                        bool isFocused, bool isInNote, bool isHovered, bool isPressed)
{
    if (holeBounds.isEmpty())
        return;
    const Geometry geom{holeBounds};
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedHoleFor(geom, isStrip, scale);

    // 1) Static unlit smoked-glass hole interior (pit walls, ramp housing, off bars, glaze, marks).
    g.setOpacity(1.0f);
    g.drawImage(cached.offHole, holeBounds);

    // 2) Lit backlit translucent glass bars (clipped cleanly along the slanted cutoff line above bar `lit - 1`).
    const int lit = Geometry::litBars(level);
    if (lit > 0) {
        const float barSpan = (geom.t1 - geom.t0) / static_cast<float>(ledCount);
        const float vCut = geom.t1 - static_cast<float>(lit) * barSpan;
        if (lit >= ledCount) {
            g.drawImage(cached.litHole, holeBounds);
        } else {
            juce::Path litClip;
            litClip.startNewSubPath(holeBounds.getX(), geom.screenY(0.0f, vCut));
            litClip.lineTo(holeBounds.getRight(), geom.screenY(1.0f, vCut));
            litClip.lineTo(holeBounds.getRight(), holeBounds.getBottom());
            litClip.lineTo(holeBounds.getX(), holeBounds.getBottom());
            litClip.closeSubPath();
            {
                const juce::Graphics::ScopedSaveState saved{g};
                g.reduceClipRegion(litClip);
                g.drawImage(cached.litHole, holeBounds);
            }

            // Soft internal glass bloom feather bleeding ~3u into the first unlit bar right above vCut.
            const float tTop = (static_cast<float>(lit) - 0.5f) / static_cast<float>(ledCount);
            const Rgb topMi = sampleStops(stopsMi, tTop);
            const auto bloomCol = juce::Colour::fromRGB(toByte(topMi.r), toByte(topMi.g), toByte(topMi.b));
            const float vFeather = std::max(geom.t0, vCut - 3.2f);
            const auto midX = holeBounds.getCentreX();
            const juce::ColourGradient bloomGrad{bloomCol.withAlpha(0.28f), midX, geom.screenY(0.5f, vCut),
                                                 bloomCol.withAlpha(0.0f), midX, geom.screenY(0.5f, vFeather), false};
            const juce::Graphics::ScopedSaveState savedBloom{g};
            g.reduceClipRegion(geom.holeClipPath());
            g.setGradientFill(bloomGrad);
            g.fillPath(slantedBand(geom, m0, m1, vFeather, vCut));
        }
    }

    // 3) Straight crisp diagonal frosted-glass/white fader handle sliding inside the cutout hole.
    const juce::Graphics::ScopedSaveState clipToHole{g};
    g.reduceClipRegion(geom.holeClipPath());

    const float hy = geom.vAtPosition(position);
    const bool hasRing = isFocused || isInNote;
    const float outHalf = hasRing ? 3.5f : 2.7f;
    const float xL = holeBounds.getX() + holeBounds.getWidth() * hx0;
    const float xR = holeBounds.getX() + holeBounds.getWidth() * hx1;
    const float yMidL = geom.screenY(hx0, hy);
    const float yMidR = geom.screenY(hx1, hy);

    const auto ringColour =
        isFocused ? look::colour::focus : (isInNote ? look::colour::automation : juce::Colour::fromRGB(12, 16, 22));
    g.setColour(ringColour);
    g.fillPath(slantedBand(geom, hx0 - 0.02f, hx1 + 0.02f, hy - outHalf, hy + outHalf));

    // Bottom grey bevel under handle
    const float botInset = hasRing ? 0.06f : 0.0f;
    const juce::ColourGradient botGrad{juce::Colour::fromRGB(73, 80, 89), xL, yMidL,
                                       juce::Colour::fromRGB(122, 134, 148), xR, yMidR, false};
    g.setGradientFill(botGrad);
    g.fillPath(slantedBand(geom, hx0 + botInset, hx1 - botInset, hy + 1.15f, hy + 2.45f));

    // Bright white top handle face (subtle lift on hover/press)
    const float lift = isPressed ? 1.0f : (isHovered ? 0.92f : 0.80f);
    const auto leftWhite = juce::Colour::fromFloatRGBA(lift, lift, lift, 1.0f);
    const juce::ColourGradient topGrad{leftWhite, xL, yMidL, juce::Colours::white, xR, yMidR, false};
    g.setGradientFill(topGrad);
    g.fillPath(slantedBand(geom, hx0 + botInset, hx1 - botInset, hy - 1.55f, hy + 1.45f));
}

void clearCache()
{
    Holes::getInstance()->byKey.clear();
}

} // namespace iconsequence::mixer::CutoutDeck
