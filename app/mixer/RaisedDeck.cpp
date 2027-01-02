#include "RaisedDeck.h"

#include <PedalData.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>

namespace iconsequence::mixer::RaisedDeck {

namespace {

struct Rgb {
    float r = 0.0f, g = 0.0f, b = 0.0f;
};

struct Rgba {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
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

// Saturated lime-emerald -> gold -> tangerine -> fiery red-orange backlit glass meter stops.
struct ColourStop {
    float t;
    Rgb rgb;
};

constexpr std::array<ColourStop, 5> stopsLo{{{0.0f, {56.0f, 148.0f, 8.0f}},
                                             {0.50f, {78.0f, 166.0f, 10.0f}},
                                             {0.70f, {176.0f, 134.0f, 12.0f}},
                                             {0.86f, {186.0f, 62.0f, 16.0f}},
                                             {1.0f, {176.0f, 20.0f, 14.0f}}}};

constexpr std::array<ColourStop, 5> stopsMi{{{0.0f, {108.0f, 240.0f, 16.0f}},
                                             {0.50f, {146.0f, 250.0f, 22.0f}},
                                             {0.70f, {248.0f, 214.0f, 42.0f}},
                                             {0.86f, {255.0f, 112.0f, 34.0f}},
                                             {1.0f, {246.0f, 44.0f, 30.0f}}}};

constexpr std::array<ColourStop, 5> stopsHi{{{0.0f, {168.0f, 255.0f, 76.0f}},
                                             {0.50f, {198.0f, 255.0f, 86.0f}},
                                             {0.70f, {255.0f, 246.0f, 126.0f}},
                                             {0.86f, {255.0f, 174.0f, 96.0f}},
                                             {1.0f, {255.0f, 112.0f, 86.0f}}}};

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
constexpr float handleOverhang = 0.03f;
constexpr float plateTopFadeU = 1.8f;

// Separable 1D Gaussian blur on an RGB float buffer (used only when building cached images once per size/scale).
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

void gaussianBlurScalar(const std::vector<float>& src, std::vector<float>& dst, int width, int height, float sigmaPx)
{
    dst.assign(src.size(), 0.0f);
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

    std::vector<float> temp(src.size(), 0.0f);
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            float acc = 0.0f;
            for (int k = -radius; k <= radius; ++k) {
                const int sx = juce::jlimit(0, width - 1, x + k);
                acc += src[row + static_cast<size_t>(sx)] * kernel[static_cast<size_t>(k + radius)];
            }
            temp[row + static_cast<size_t>(x)] = acc;
        }
    }
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            float acc = 0.0f;
            for (int k = -radius; k <= radius; ++k) {
                const int sy = juce::jlimit(0, height - 1, y + k);
                acc += temp[static_cast<size_t>(sy) * static_cast<size_t>(width) + static_cast<size_t>(x)] *
                       kernel[static_cast<size_t>(k + radius)];
            }
            dst[row + static_cast<size_t>(x)] = acc;
        }
    }
}

// Signed distance to an axis-aligned rounded rectangle centered at (cx, cy). Negative inside.
float sdRoundedRect(float x, float y, float cx, float cy, float halfW, float halfH, float r)
{
    const float qx = std::abs(x - cx) - (halfW - r);
    const float qy = std::abs(y - cy) - (halfH - r);
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
}

Rgba sampleBilinear(const std::vector<Rgba>& img, int w, int h, float u, float v)
{
    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f || w <= 0 || h <= 0)
        return {};
    const float fx = u * static_cast<float>(w - 1);
    const float fy = v * static_cast<float>(h - 1);
    const int x0 = juce::jlimit(0, w - 1, static_cast<int>(std::floor(fx)));
    const int y0 = juce::jlimit(0, h - 1, static_cast<int>(std::floor(fy)));
    const int x1 = std::min(w - 1, x0 + 1);
    const int y1 = std::min(h - 1, y0 + 1);
    const float dx = fx - static_cast<float>(x0);
    const float dy = fy - static_cast<float>(y0);

    const auto at = [&](int x, int y) -> const Rgba& {
        return img[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
    };
    const Rgba& c00 = at(x0, y0);
    const Rgba& c10 = at(x1, y0);
    const Rgba& c01 = at(x0, y1);
    const Rgba& c11 = at(x1, y1);
    const float w00 = (1.0f - dx) * (1.0f - dy);
    const float w10 = dx * (1.0f - dy);
    const float w01 = (1.0f - dx) * dy;
    const float w11 = dx * dy;
    return {c00.r * w00 + c10.r * w10 + c01.r * w01 + c11.r * w11,
            c00.g * w00 + c10.g * w10 + c01.g * w01 + c11.g * w11,
            c00.b * w00 + c10.b * w10 + c01.b * w01 + c11.b * w11,
            c00.a * w00 + c10.a * w10 + c01.a * w01 + c11.a * w11};
}

// Loads a chassis plate PNG and bakes the soft 1.8u top fade (and subtle bottom corner rounding) into alpha.
juce::Image loadChassisPlate(const char* data, int size, float bottomCornerU, float appW)
{
    const auto decoded = juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
    jassert(decoded.isValid());
    auto image = juce::SoftwareImageType{}.convert(decoded.convertedToFormat(juce::Image::ARGB));
    const int w = image.getWidth();
    const int h = image.getHeight();
    const float fadeRows = plateTopFadeU * (static_cast<float>(h) / plateAppH);
    const float cornerPxX = bottomCornerU * (static_cast<float>(w) / appW);
    const float cornerPxY = bottomCornerU * (static_cast<float>(h) / plateAppH);
    const float cornerR = std::min(cornerPxX, cornerPxY);

    const juce::Image::BitmapData bd{image, juce::Image::BitmapData::readWrite};
    for (int y = 0; y < h; ++y) {
        float rowAlpha = 1.0f;
        if (static_cast<float>(y) < fadeRows)
            rowAlpha = (static_cast<float>(y) + 0.5f) / std::max(1.0f, fadeRows);
        const bool nearBottom = cornerR > 0.5f && static_cast<float>(y) >= static_cast<float>(h) - cornerR - 1.0f;
        if (rowAlpha >= 0.999f && !nearBottom)
            continue;
        for (int x = 0; x < w; ++x) {
            float alpha = rowAlpha;
            if (nearBottom) {
                const float fy = static_cast<float>(y) + 0.5f;
                const float fx = static_cast<float>(x) + 0.5f;
                if (fx < cornerR) {
                    const float d = std::hypot(fx - cornerR, fy - (static_cast<float>(h) - cornerR)) - cornerR;
                    alpha = std::min(alpha, juce::jlimit(0.0f, 1.0f, 0.5f - d));
                } else if (fx > static_cast<float>(w) - cornerR) {
                    const float d =
                        std::hypot(fx - (static_cast<float>(w) - cornerR), fy - (static_cast<float>(h) - cornerR)) -
                        cornerR;
                    alpha = std::min(alpha, juce::jlimit(0.0f, 1.0f, 0.5f - d));
                }
            }
            if (alpha < 0.999f) {
                const auto c = bd.getPixelColour(x, y);
                bd.setPixelColour(x, y, c.withMultipliedAlpha(alpha));
            }
        }
    }
    return image;
}

// Source coordinates on the painted Master plate. Fade the reflection into the
// surround before it reaches the foot of the meter, keeping the corner mask.
void blendMasterMount(juce::Image& plate)
{
    const juce::Image::BitmapData pixels{plate, juce::Image::BitmapData::readWrite};
    const auto backing = look::Skin{}.panel;
    const juce::Colour reflection{0xff35425a};
    for (int y = 143; y < pixels.height; ++y) {
        const float row = static_cast<float>(y);
        const float belowValue = smoothStep(143.0f, 166.0f, row);
        const float sheen = (0.75f * std::exp(-sq((row - 210.0f) / 82.0f)) +
                             0.50f * std::exp(-sq((row - 449.0f) / 105.0f))) *
                            (1.0f - smoothStep(472.0f, 510.0f, row));
        for (int x = 0; x < pixels.width; ++x) {
            const float column = static_cast<float>(x);
            const float flank = 1.0f - smoothStep(78.0f, 85.0f, column);
            const float blend = y > 510 ? 1.0f : belowValue * flank;
            const float light = smoothStep(7.0f, 56.0f, column) * sheen;
            const auto paint = pixels.getPixelColour(x, y);
            const auto finish = backing.interpolatedWith(reflection, light).withAlpha(paint.getAlpha());
            pixels.setPixelColour(x, y, paint.interpolatedWith(finish, blend));
        }
    }
}

// High-quality area/box downsampler into a native image for crisp 1:1 blits at live 20 Hz repaint speeds.
juce::Image prescalePlate(const juce::Image& src, int dstW, int dstH)
{
    juce::Image scaled{juce::Image::ARGB, std::max(1, dstW), std::max(1, dstH), true, juce::SoftwareImageType{}};
    {
        juce::Graphics g{scaled};
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(src, juce::Rectangle<float>{0.0f, 0.0f, static_cast<float>(scaled.getWidth()),
                                                static_cast<float>(scaled.getHeight())});
    }
    return juce::NativeImageType{}.convert(scaled);
}

struct CachedFader {
    juce::Image offFader; // Frame + dark glass + 47 unlit bars + subtle shine + dB marks.
    juce::Image litFader; // Frame + 47 lit saturated bars + internal bloom + subtle shine + dB marks.
    juce::Image rimGlow;  // Outer colored glow spill outside the glass lens (glowPad margin).
};

struct CachedFlank {
    juce::Image pctBox; // Angled dark frosted-glass readout box (bandBounds for pct, padded).
    juce::Image muteOff;
    juce::Image muteOn;
    juce::Image muteGlow; // Outer indigo glow spill for lit M (padded by switchGlowPad).
    juce::Image soloOff;
    juce::Image soloOn;
    juce::Image soloGlow; // Outer indigo glow spill for lit S (padded by switchGlowPad).
};

struct SizeScaleKey {
    int w10 = 0;
    int h10 = 0;
    int scale100 = 0;

    auto operator<=>(const SizeScaleKey&) const = default;
};

struct PlateKey {
    bool isMaster = false;
    int wPx = 0;
    int hPx = 0;

    auto operator<=>(const PlateKey&) const = default;
};

// Holds all cached juce::Image instances until JUCE shuts down, before the native graphics backend tears down.
class DeckCache final : private juce::DeletedAtShutdown {
public:
    ~DeckCache() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(DeckCache, false)

    const juce::Image& sourcePlate(bool isMaster)
    {
        auto& img = isMaster ? masterSource : groupSource;
        if (!img.isValid()) {
            img = isMaster ? loadChassisPlate(PedalData::mixermasterplate_png, PedalData::mixermasterplate_pngSize,
                                              4.0f, masterPlateAppW)
                           : loadChassisPlate(PedalData::mixergroupplate_png, PedalData::mixergroupplate_pngSize, 5.5f,
                                              groupPlateAppW);
            if (isMaster)
                blendMasterMount(img);
        }
        return img;
    }

    const juce::Image& scaledPlate(bool isMaster, int wPx, int hPx)
    {
        const PlateKey key{isMaster, wPx, hPx};
        if (const auto it = plates.find(key); it != plates.end())
            return it->second;
        if (plates.size() >= 12)
            plates.clear();
        return plates.emplace(key, prescalePlate(sourcePlate(isMaster), wPx, hPx)).first->second;
    }

    juce::Image groupSource;
    juce::Image masterSource;
    std::map<PlateKey, juce::Image> plates;
    std::map<SizeScaleKey, CachedFader> faders;
    std::map<SizeScaleKey, CachedFlank> flanks;
};

CachedFader renderFaderImages(const FaderGeometry& geom, float scale)
{
    const float fw = geom.frame.getWidth();
    const float fh = geom.frame.getHeight();
    const float hScale = fh / ((faderFrameBotFrac - faderFrameTopFrac) * plateAppH);
    const float fullWU = fw + 2.0f * glowPad;
    const float fullHU = fh + 2.0f * glowPad;
    const int fullW = std::max(1, juce::roundToInt(std::ceil(fullWU * scale)));
    const int fullH = std::max(1, juce::roundToInt(std::ceil(fullHU * scale)));
    const float perPxX = fullWU / static_cast<float>(fullW);
    const float perPxY = fullHU / static_cast<float>(fullH);

    const float fx = glowPad;
    const float fy = glowPad;
    const float t0 = fy + (geom.t0 - geom.frame.getY());
    const float t1 = fy + (geom.t1 - geom.frame.getY());

    // Reference dB marks (-6, -12, -24 dB) matching the visual layout.
    const std::array<float, 3> marks{t0 + (t1 - t0) * 0.295f, t0 + (t1 - t0) * 0.49f, t0 + (t1 - t0) * 0.75f};

    const size_t total = static_cast<size_t>(fullW) * static_cast<size_t>(fullH);
    std::vector<Rgb> offBuf(total);
    std::vector<Rgb> litBuf(total);
    std::vector<Rgb> emitBuf(total);
    std::vector<float> innBuf(total, 0.0f);

    const float barSpan = (t1 - t0) / static_cast<float>(ledCount);
    const float barGap = 0.38f * hScale;
    const float frameInsetY = 2.3f * hScale;

    for (int py = 0; py < fullH; ++py) {
        const float uy = (static_cast<float>(py) + 0.5f) * perPxY;
        const size_t row = static_cast<size_t>(py) * static_cast<size_t>(fullW);
        for (int px = 0; px < fullW; ++px) {
            const float ux = (static_cast<float>(px) + 0.5f) * perPxX;
            const size_t idx = row + static_cast<size_t>(px);

            const float w = (ux - fx) / fw;
            const float dd = std::min(std::min(w, 1.0f - w) * fw,
                                      std::min(uy - (t0 - frameInsetY), (t1 + frameInsetY) - uy));

            const float inn = juce::jlimit(0.0f, 1.0f, (dd - 1.1f) * scale + 0.5f);
            const float seg = juce::jlimit(0.0f, 1.0f, (dd - 2.3f) * scale + 0.5f);
            innBuf[idx] = inn;

            Rgb base = lerp(Rgb{116.0f, 129.0f, 146.0f}, Rgb{7.0f, 10.0f, 14.0f}, inn);
            Rgb offC = base;
            Rgb litC = base;

            const float gu = juce::jlimit(-1.0f, 1.0f, (w - 0.5f) * 2.0f);
            const float coreK = 1.0f - smoothStep(0.05f, 1.12f, std::abs(gu) * 0.90f);

            if (seg > 0.0f && uy >= t0 - 2.0f && uy <= t1 + 2.0f) {
                const int approx = static_cast<int>(std::floor((t1 - uy) / barSpan));
                for (int i = std::max(0, approx - 1); i <= std::min(ledCount - 1, approx + 1); ++i) {
                    const float b = t1 - static_cast<float>(i + 1) * barSpan + barGap;
                    const float e = t1 - static_cast<float>(i) * barSpan - barGap;
                    const float m = seg * juce::jlimit(0.0f, 1.0f, std::min(uy - b, e - uy) * scale + 0.5f);
                    if (m <= 0.0f)
                        continue;

                    const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(ledCount);
                    const Rgb cLo = sampleStops(stopsLo, t);
                    const Rgb cMi = sampleStops(stopsMi, t);
                    const Rgb cHi = sampleStops(stopsHi, t);

                    const Rgb offBar = (cLo * 0.20f + Rgb{7.0f, 9.0f, 11.0f}) * (0.76f + 0.30f * coreK);
                    offC = lerp(offC, offBar, m);

                    Rgb bar = coreK < 0.55f ? lerp(cLo, cMi, coreK / 0.55f)
                                            : lerp(cMi, cHi, (coreK - 0.55f) / 0.45f);
                    const float vc = (b + e) * 0.5f;
                    const float vh = std::max(0.5f, (e - b) * 0.5f);
                    const float vyN = juce::jlimit(0.0f, 1.0f, std::abs(uy - vc) / vh);
                    bar = bar * (0.86f + 0.18f * (1.0f - vyN * vyN));
                    litC = lerp(litC, bar, m);

                    emitBuf[idx].r += (cMi.r / 255.0f) * m;
                    emitBuf[idx].g += (cMi.g / 255.0f) * m;
                    emitBuf[idx].b += (cMi.b / 255.0f) * m;
                }
            }

            offBuf[idx] = offC;
            litBuf[idx] = litC;
        }
    }

    // Internal backlit bloom (sigma = 2.4u) and outer rim glow spill (sigma = 3.2u).
    std::vector<Rgb> glIn, glOut;
    gaussianBlurRgb(emitBuf, glIn, fullW, fullH, 2.4f * scale);
    gaussianBlurRgb(emitBuf, glOut, fullW, fullH, 3.2f * scale);

    const float bodyWU = fw;
    const float bodyHU = (t1 + frameInsetY) - (t0 - frameInsetY);
    const int bodyW = std::max(1, juce::roundToInt(std::ceil(bodyWU * scale)));
    const int bodyH = std::max(1, juce::roundToInt(std::ceil(bodyHU * scale)));
    const float bodyPerX = bodyWU / static_cast<float>(bodyW);
    const float bodyPerY = bodyHU / static_cast<float>(bodyH);

    // Opaque RGB native images: the wide fader frame is a crisp rectangle with no rounded corners, so CoreGraphics/D2D
    // can blit without alpha blending during live 20 Hz meter updates.
    juce::Image offImg{juce::Image::RGB, bodyW, bodyH, false, juce::SoftwareImageType{}};
    juce::Image litImg{juce::Image::RGB, bodyW, bodyH, false, juce::SoftwareImageType{}};
    juce::Image glowImg{juce::Image::ARGB, fullW, fullH, true, juce::SoftwareImageType{}};

    auto sampleFullIdx = [&](float ux, float uy) -> size_t {
        const int sx = juce::jlimit(0, fullW - 1, static_cast<int>(std::floor(ux / perPxX)));
        const int sy = juce::jlimit(0, fullH - 1, static_cast<int>(std::floor(uy / perPxY)));
        return static_cast<size_t>(sy) * static_cast<size_t>(fullW) + static_cast<size_t>(sx);
    };

    const auto applyShineAndMarks = [&](Rgb c, float w, float uy, float inn) {
        const float gu = juce::jlimit(-1.0f, 1.0f, (w - 0.5f) * 2.0f);
        const float vNorm = (uy - t0) / std::max(1.0f, t1 - t0);
        const float glassStreak =
            std::exp(-sq((gu - 0.32f) / 0.28f)) * 0.06f + std::exp(-sq((gu + 0.52f) / 0.16f)) * 0.02f;
        const float topGlass = (1.0f - smoothStep(0.0f, 0.14f, vNorm)) * 0.065f;
        const float glaze = juce::jlimit(0.0f, 0.12f, (glassStreak + topGlass) * inn);
        c = lerp(c, Rgb{255.0f, 255.0f, 255.0f}, glaze);

        for (const float q : marks) {
            if (std::abs(uy - q) > 3.2f)
                continue;
            for (const auto& [edge, sg] : {std::pair{0.02f, 1.0f}, {0.98f, -1.0f}}) {
                const float z = (w - edge) * sg * fw;
                if (z <= -0.2f)
                    continue;
                const float m = juce::jlimit(0.0f, 1.0f, (2.7f - z - std::abs(uy - q) * 1.35f) * scale * 0.7f + 0.5f);
                if (m > 0.0f)
                    c = lerp(c, Rgb{238.0f, 243.0f, 248.0f}, m);
            }
        }
        return c;
    };

    {
        const juce::Image::BitmapData bdOff{offImg, juce::Image::BitmapData::writeOnly};
        const juce::Image::BitmapData bdLit{litImg, juce::Image::BitmapData::writeOnly};
        const float ox = fx;
        const float oy = t0 - frameInsetY;
        for (int py = 0; py < bodyH; ++py) {
            const float uy = oy + (static_cast<float>(py) + 0.5f) * bodyPerY;
            for (int px = 0; px < bodyW; ++px) {
                const float ux = ox + (static_cast<float>(px) + 0.5f) * bodyPerX;
                const size_t idx = sampleFullIdx(ux, uy);

                const float w = (ux - fx) / fw;
                const float inn = innBuf[idx];
                const Rgb offC = applyShineAndMarks(offBuf[idx], w, uy, inn);
                bdOff.setPixelColour(px, py, juce::Colour::fromRGB(toByte(offC.r), toByte(offC.g), toByte(offC.b)));

                Rgb litC = litBuf[idx];
                if (inn > 0.0f) {
                    const Rgb& gi = glIn[idx];
                    const float sr = juce::jlimit(0.0f, 1.0f, litC.r / 255.0f);
                    const float sg = juce::jlimit(0.0f, 1.0f, litC.g / 255.0f);
                    const float sb = juce::jlimit(0.0f, 1.0f, litC.b / 255.0f);
                    litC.r = (1.0f - (1.0f - sr) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.r * 0.40f * inn))) * 255.0f;
                    litC.g = (1.0f - (1.0f - sg) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.g * 0.40f * inn))) * 255.0f;
                    litC.b = (1.0f - (1.0f - sb) * (1.0f - juce::jlimit(0.0f, 1.0f, gi.b * 0.40f * inn))) * 255.0f;
                }
                litC = applyShineAndMarks(litC, w, uy, inn);
                bdLit.setPixelColour(px, py, juce::Colour::fromRGB(toByte(litC.r), toByte(litC.g), toByte(litC.b)));
            }
        }
    }

    {
        const juce::Image::BitmapData bdGlow{glowImg, juce::Image::BitmapData::writeOnly};
        for (int py = 0; py < fullH; ++py) {
            const size_t row = static_cast<size_t>(py) * static_cast<size_t>(fullW);
            for (int px = 0; px < fullW; ++px) {
                const size_t idx = row + static_cast<size_t>(px);
                const float spillMask = 1.0f - innBuf[idx];
                if (spillMask <= 0.001f)
                    continue;
                const Rgb& go = glOut[idx];
                const float gr = juce::jlimit(0.0f, 1.0f, go.r * 0.28f * spillMask);
                const float gg = juce::jlimit(0.0f, 1.0f, go.g * 0.28f * spillMask);
                const float gb = juce::jlimit(0.0f, 1.0f, go.b * 0.28f * spillMask);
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

    return {juce::NativeImageType{}.convert(offImg), juce::NativeImageType{}.convert(litImg),
            juce::NativeImageType{}.convert(glowImg)};
}

// Renders a flat frosted-glass M or S button at supersampled resolution ready for perspective flank warping.
std::vector<Rgba> renderFlatGlassButton(float wU, float hU, const juce::String& letter, bool isOn, float flatScale,
                                        int& outW, int& outH)
{
    outW = std::max(4, juce::roundToInt(wU * flatScale));
    outH = std::max(4, juce::roundToInt(hU * flatScale));
    const float rimPx = 1.25f * flatScale;
    const float rPx = 3.3f * flatScale;
    const float halfW = static_cast<float>(outW) * 0.5f;
    const float halfH = static_cast<float>(outH) * 0.5f;

    // Render crisp bold letter glyph mask onto a software image, then blur for inner contrast / cyan glow halo.
    juce::Image glyphImg{juce::Image::SingleChannel, outW, outH, true, juce::SoftwareImageType{}};
    {
        juce::Graphics g{glyphImg};
        g.setColour(juce::Colours::white);
        const float fontH = 15.8f * flatScale * std::min(wU / sidePocketW, hU / (muteV1Rel - muteV0Rel));
        g.setFont(look::font::heading().withHeight(fontH).boldened());
        g.drawText(letter,
                   juce::Rectangle<float>{0.0f, 0.3f * flatScale, static_cast<float>(outW), static_cast<float>(outH)},
                   juce::Justification::centred, false);
    }

    const size_t total = static_cast<size_t>(outW) * static_cast<size_t>(outH);
    std::vector<float> glyphAlpha(total, 0.0f);
    {
        const juce::Image::BitmapData bd{glyphImg, juce::Image::BitmapData::readOnly};
        for (int y = 0; y < outH; ++y) {
            const size_t row = static_cast<size_t>(y) * static_cast<size_t>(outW);
            for (int x = 0; x < outW; ++x)
                glyphAlpha[row + static_cast<size_t>(x)] = static_cast<float>(bd.getPixelColour(x, y).getAlpha()) / 255.0f;
        }
    }

    std::vector<float> blNarrow, blWide;
    gaussianBlurScalar(glyphAlpha, blNarrow, outW, outH, 0.85f * flatScale);
    if (!isOn)
        gaussianBlurScalar(glyphAlpha, blWide, outW, outH, 2.4f * flatScale);

    const Rgb lo = isOn ? Rgb{16.0f / 255.0f, 62.0f / 255.0f, 196.0f / 255.0f}
                        : Rgb{7.0f / 255.0f, 9.0f / 255.0f, 12.0f / 255.0f};
    const Rgb mi = isOn ? Rgb{38.0f / 255.0f, 96.0f / 255.0f, 246.0f / 255.0f}
                        : Rgb{14.0f / 255.0f, 17.0f / 255.0f, 22.0f / 255.0f};
    const Rgb hi = isOn ? Rgb{76.0f / 255.0f, 130.0f / 255.0f, 255.0f / 255.0f}
                        : Rgb{22.0f / 255.0f, 26.0f / 255.0f, 33.0f / 255.0f};
    const Rgb ink = isOn ? Rgb{10.0f / 255.0f, 12.0f / 255.0f, 18.0f / 255.0f}
                         : Rgb{42.0f / 255.0f, 194.0f / 255.0f, 238.0f / 255.0f};
    const Rgb frLo = isOn ? Rgb{22.0f / 255.0f, 48.0f / 255.0f, 128.0f / 255.0f}
                          : Rgb{28.0f / 255.0f, 33.0f / 255.0f, 40.0f / 255.0f};
    const Rgb frHi = isOn ? Rgb{94.0f / 255.0f, 140.0f / 255.0f, 242.0f / 255.0f}
                          : Rgb{72.0f / 255.0f, 80.0f / 255.0f, 92.0f / 255.0f};
    const Rgb cyanGlow{32.0f / 255.0f, 184.0f / 255.0f, 232.0f / 255.0f};

    std::vector<Rgba> out(total);
    for (int y = 0; y < outH; ++y) {
        const float fy = static_cast<float>(y) + 0.5f;
        const float v = (fy - halfH) / halfH;
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(outW);
        for (int x = 0; x < outW; ++x) {
            const float fx = static_cast<float>(x) + 0.5f;
            const float u = (fx - halfW) / halfW;
            const size_t idx = row + static_cast<size_t>(x);

            const float sdOut = sdRoundedRect(fx, fy, halfW, halfH, halfW, halfH, rPx);
            const float outA = juce::jlimit(0.0f, 1.0f, 0.5f - sdOut);
            if (outA <= 0.001f)
                continue;

            const float sdInn = sdRoundedRect(fx, fy, halfW, halfH, std::max(1.0f, halfW - rimPx),
                                              std::max(1.0f, halfH - rimPx), std::max(0.5f, rPx - rimPx));
            const float innA = juce::jlimit(0.0f, 1.0f, 0.5f - sdInn);

            const float d = std::hypot(u * 0.82f, v * 0.86f);
            const float k = 1.0f - smoothStep(0.02f, 1.32f, d);
            Rgb f = k < 0.55f ? lerp(lo, mi, k / 0.55f) : lerp(mi, hi, (k - 0.55f) / 0.45f);

            const float ev = juce::jlimit(0.0f, 1.0f, 1.0f - std::abs(v));
            const float eu = juce::jlimit(0.0f, 1.0f, 1.0f - std::abs(u));
            f = f * (0.78f + 0.22f * smoothStep(0.0f, 0.24f, std::min(ev, eu)));

            const float grain = std::sin(fx * 0.12f + fy * 0.05f) * std::cos(fy * 0.09f - fx * 0.04f);
            const float grainMul = 1.0f + (isOn ? 0.025f : 0.015f) * grain;
            f = {juce::jlimit(0.0f, 1.0f, f.r * grainMul), juce::jlimit(0.0f, 1.0f, f.g * grainMul),
                 juce::jlimit(0.0f, 1.0f, f.b * grainMul)};

            const float a = glyphAlpha[idx];
            if (isOn) {
                f = f * (1.0f - 0.24f * blNarrow[idx]);
                f = lerp(f, ink, a);
            } else {
                const float gStrength = blNarrow[idx] * 0.34f + blWide[idx] * 0.18f;
                f.r = 1.0f - (1.0f - f.r) * (1.0f - juce::jlimit(0.0f, 1.0f, gStrength * cyanGlow.r));
                f.g = 1.0f - (1.0f - f.g) * (1.0f - juce::jlimit(0.0f, 1.0f, gStrength * cyanGlow.g));
                f.b = 1.0f - (1.0f - f.b) * (1.0f - juce::jlimit(0.0f, 1.0f, gStrength * cyanGlow.b));
                f = lerp(f, ink, a);
            }

            const float sh = smoothStep(-1.0f, -0.84f, v) *
                             (1.0f - smoothStep(-0.42f, -0.16f, v + 0.08f * u * u)) * (isOn ? 0.11f : 0.07f) *
                             (1.0f - smoothStep(0.78f, 1.0f, std::abs(u)));
            f = lerp(f, Rgb{1.0f, 1.0f, 1.0f}, sh);

            const Rgb fr = lerp(frLo, frHi, (1.0f - smoothStep(-1.0f, -0.55f, v)) * 0.85f);
            Rgb c = lerp(fr, f, innA);
            const float rightCatch = smoothStep(0.74f, 1.0f, u) * (isOn ? 0.14f : 0.10f);
            c = lerp(c, Rgb{1.0f, 1.0f, 1.0f}, rightCatch);

            out[idx] = {juce::jlimit(0.0f, 1.0f, c.r), juce::jlimit(0.0f, 1.0f, c.g), juce::jlimit(0.0f, 1.0f, c.b),
                        outA};
        }
    }
    return out;
}

// Renders the flat dark frosted-glass volume readout shell (digits are drawn live as crisp sheared vector text).
std::vector<Rgba> renderFlatPctBox(float wU, float hU, float flatScale, int& outW, int& outH)
{
    outW = std::max(4, juce::roundToInt(wU * flatScale));
    outH = std::max(4, juce::roundToInt(hU * flatScale));
    const float rimPx = 1.0f * flatScale;
    const float rPx = 2.4f * flatScale;
    const float halfW = static_cast<float>(outW) * 0.5f;
    const float halfH = static_cast<float>(outH) * 0.5f;

    const Rgb bgBase{10.0f / 255.0f, 13.0f / 255.0f, 19.0f / 255.0f};
    const Rgb frCol{64.0f / 255.0f, 74.0f / 255.0f, 88.0f / 255.0f};

    std::vector<Rgba> out(static_cast<size_t>(outW) * static_cast<size_t>(outH));
    for (int y = 0; y < outH; ++y) {
        const float fy = static_cast<float>(y) + 0.5f;
        const float v = (fy - halfH) / halfH;
        const float sh = smoothStep(-1.0f, -0.82f, v) * (1.0f - smoothStep(-0.5f, -0.1f, v)) * 0.06f;
        const Rgb bg = lerp(bgBase, Rgb{1.0f, 1.0f, 1.0f}, sh);
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(outW);
        for (int x = 0; x < outW; ++x) {
            const float fx = static_cast<float>(x) + 0.5f;
            const float sdOut = sdRoundedRect(fx, fy, halfW, halfH, halfW, halfH, rPx);
            const float outA = juce::jlimit(0.0f, 1.0f, 0.5f - sdOut);
            if (outA <= 0.001f)
                continue;
            const float sdInn = sdRoundedRect(fx, fy, halfW, halfH, std::max(1.0f, halfW - rimPx),
                                              std::max(1.0f, halfH - rimPx), std::max(0.5f, rPx - rimPx));
            const float innA = juce::jlimit(0.0f, 1.0f, 0.5f - sdInn);
            const Rgb c = lerp(frCol, bg, innA);
            out[row + static_cast<size_t>(x)] = {c.r, c.g, c.b, outA};
        }
    }
    return out;
}

// Warps a flat control texture onto the angled flank for virtual band [v0Rel, v1Rel], with optional seating groove and
// outer indigo glow spill image.
void warpBandToImages(const FlankGeometry& flank, const std::vector<Rgba>& flatImg, int flatW, int flatH, float v0Rel,
                      float v1Rel, float scale, bool includeGroove, bool isOn, bool isPct, juce::Image& bodyOut,
                      juce::Image* glowOut)
{
    const auto band = flank.bandBounds(v0Rel, v1Rel);
    const float bodyPad = 2.0f;
    const auto bodyArea = band.expanded(bodyPad);
    const int bw = std::max(1, juce::roundToInt(std::ceil(bodyArea.getWidth() * scale)));
    const int bh = std::max(1, juce::roundToInt(std::ceil(bodyArea.getHeight() * scale)));
    const float perX = bodyArea.getWidth() / static_cast<float>(bw);
    const float perY = bodyArea.getHeight() / static_cast<float>(bh);

    const float hScale = flank.hScale();
    const float fTop = flank.flankTop();
    const float fBot = flank.flankBot();
    const float v0 = flank.plateTop + v0Rel * hScale;
    const float v1 = flank.plateTop + v1Rel * hScale;
    const float xa = flank.xa;
    const float xb = flank.xb;
    const float pocketW = std::max(1.0f, xb - xa);

    auto flankVAt = [&](float wu, float uy) {
        const float uSlope = juce::jlimit(0.0f, 1.0f, 1.0f - wu);
        const float topDrop = flankTopDrop * hScale * uSlope;
        const float botLift = flankBotLift * hScale * std::pow(uSlope, 1.65f);
        const float ft = fTop + topDrop;
        const float fb = fBot - botLift;
        return fTop + (uy - ft) / std::max(1.0f, fb - ft) * (fBot - fTop);
    };

    juce::Image body{juce::Image::ARGB, bw, bh, true, juce::SoftwareImageType{}};
    {
        const juce::Image::BitmapData bd{body, juce::Image::BitmapData::writeOnly};
        for (int py = 0; py < bh; ++py) {
            const float uy = bodyArea.getY() + (static_cast<float>(py) + 0.5f) * perY;
            for (int px = 0; px < bw; ++px) {
                const float ux = bodyArea.getX() + (static_cast<float>(px) + 0.5f) * perX;
                const float wu = (ux - xa) / pocketW;
                const float v = flankVAt(wu, uy);
                const float bv = (v - v0) / std::max(1.0f, v1 - v0);

                const Rgba s = sampleBilinear(flatImg, flatW, flatH, wu, bv);
                const float wCl = juce::jlimit(0.0f, 1.0f, wu);
                const float shade = isPct ? (0.86f + 0.14f * wCl)
                                          : (isOn ? (0.91f + 0.10f * std::pow(wCl, 0.7f))
                                                  : (0.80f + 0.22f * std::pow(wCl, 0.85f)));

                float grooveA = 0.0f;
                if (includeGroove && wu >= -0.07f && wu <= 1.07f && bv >= -0.04f && bv <= 1.04f) {
                    const float de = std::max(std::max(-wu, wu - 1.0f), std::max(-bv, bv - 1.0f));
                    grooveA = 0.30f * std::exp(-sq(std::max(0.0f, de) / 0.08f)) * (1.0f - s.a);
                }

                const float totalA = s.a + grooveA;
                if (totalA <= 0.001f)
                    continue;
                // Groove is pure dark shadow (RGB 0) composited underneath the button body.
                const float r = juce::jlimit(0.0f, 1.0f, s.r * shade) * s.a / totalA;
                const float g = juce::jlimit(0.0f, 1.0f, s.g * shade) * s.a / totalA;
                const float b = juce::jlimit(0.0f, 1.0f, s.b * shade) * s.a / totalA;
                bd.setPixelColour(
                    px, py,
                    juce::Colour::fromRGBA(toByte(r * 255.0f), toByte(g * 255.0f), toByte(b * 255.0f),
                                           toByte(juce::jlimit(0.0f, 1.0f, totalA) * 255.0f)));
            }
        }
    }
    bodyOut = juce::NativeImageType{}.convert(body);

    if (glowOut != nullptr) {
        const auto glowArea = band.expanded(switchGlowPad);
        const int gw = std::max(1, juce::roundToInt(std::ceil(glowArea.getWidth() * scale)));
        const int gh = std::max(1, juce::roundToInt(std::ceil(glowArea.getHeight() * scale)));
        const float gPerX = glowArea.getWidth() / static_cast<float>(gw);
        const float gPerY = glowArea.getHeight() / static_cast<float>(gh);
        const size_t total = static_cast<size_t>(gw) * static_cast<size_t>(gh);
        std::vector<float> mask(total, 0.0f);
        for (int py = 0; py < gh; ++py) {
            const float uy = glowArea.getY() + (static_cast<float>(py) + 0.5f) * gPerY;
            const size_t row = static_cast<size_t>(py) * static_cast<size_t>(gw);
            for (int px = 0; px < gw; ++px) {
                const float ux = glowArea.getX() + (static_cast<float>(px) + 0.5f) * gPerX;
                const float wu = (ux - xa) / pocketW;
                const float v = flankVAt(wu, uy);
                const float bv = (v - v0) / std::max(1.0f, v1 - v0);
                mask[row + static_cast<size_t>(px)] = sampleBilinear(flatImg, flatW, flatH, wu, bv).a;
            }
        }
        std::vector<float> blurred;
        gaussianBlurScalar(mask, blurred, gw, gh, 3.2f * scale);

        juce::Image glow{juce::Image::ARGB, gw, gh, true, juce::SoftwareImageType{}};
        const juce::Image::BitmapData bd{glow, juce::Image::BitmapData::writeOnly};
        for (int py = 0; py < gh; ++py) {
            const size_t row = static_cast<size_t>(py) * static_cast<size_t>(gw);
            for (int px = 0; px < gw; ++px) {
                const float ux = glowArea.getX() + (static_cast<float>(px) + 0.5f) * gPerX;
                if (ux < xa - 2.0f)
                    continue;
                const size_t idx = row + static_cast<size_t>(px);
                const float spill = blurred[idx] * (1.0f - mask[idx]) * 0.48f;
                if (spill > 0.002f) {
                    bd.setPixelColour(px, py,
                                      juce::Colour::fromRGBA(48, 108, 255, toByte(juce::jlimit(0.0f, 1.0f, spill) * 255.0f)));
                }
            }
        }
        *glowOut = juce::NativeImageType{}.convert(glow);
    }
}

CachedFlank renderFlankImages(float pocketW, float plateH, float scale)
{
    const FlankGeometry ref{.xa = 0.0f, .xb = pocketW, .plateTop = 0.0f, .plateH = plateH};
    const float hScale = ref.hScale();
    const float flatScale = std::max(2.0f, scale * 2.0f);

    CachedFlank out;
    int fw = 0, fh = 0;

    // 1) Number readout pocket shell
    const auto pctFlat = renderFlatPctBox(pocketW, (pctV1Rel - pctV0Rel) * hScale, flatScale, fw, fh);
    warpBandToImages(ref, pctFlat, fw, fh, pctV0Rel, pctV1Rel, scale, false, false, true, out.pctBox, nullptr);

    // 2) M button (OFF + ON + ON outer glow)
    const auto mOffFlat = renderFlatGlassButton(pocketW, (muteV1Rel - muteV0Rel) * hScale, "M", false, flatScale, fw, fh);
    warpBandToImages(ref, mOffFlat, fw, fh, muteV0Rel, muteV1Rel, scale, true, false, false, out.muteOff, nullptr);
    const auto mOnFlat = renderFlatGlassButton(pocketW, (muteV1Rel - muteV0Rel) * hScale, "M", true, flatScale, fw, fh);
    warpBandToImages(ref, mOnFlat, fw, fh, muteV0Rel, muteV1Rel, scale, true, true, false, out.muteOn, &out.muteGlow);

    // 3) S button (OFF + ON + ON outer glow, with smooth gentle lower-left curvature)
    const auto sOffFlat = renderFlatGlassButton(pocketW, (soloV1Rel - soloV0Rel) * hScale, "S", false, flatScale, fw, fh);
    warpBandToImages(ref, sOffFlat, fw, fh, soloV0Rel, soloV1Rel, scale, true, false, false, out.soloOff, nullptr);
    const auto sOnFlat = renderFlatGlassButton(pocketW, (soloV1Rel - soloV0Rel) * hScale, "S", true, flatScale, fw, fh);
    warpBandToImages(ref, sOnFlat, fw, fh, soloV0Rel, soloV1Rel, scale, true, true, false, out.soloOn, &out.soloGlow);

    return out;
}

const CachedFader& cachedFaderFor(const FaderGeometry& geom, float scale)
{
    const SizeScaleKey key{juce::roundToInt(geom.frame.getWidth() * 10.0f),
                           juce::roundToInt(geom.frame.getHeight() * 10.0f), juce::roundToInt(scale * 100.0f)};
    auto& cache = DeckCache::getInstance()->faders;
    if (const auto it = cache.find(key); it != cache.end())
        return it->second;
    if (cache.size() >= 12)
        cache.clear();
    return cache.emplace(key, renderFaderImages(geom, scale)).first->second;
}

const CachedFlank& cachedFlankFor(const FlankGeometry& flank, float scale)
{
    const float pocketW = flank.xb - flank.xa;
    const SizeScaleKey key{juce::roundToInt(pocketW * 10.0f), juce::roundToInt(flank.plateH * 10.0f),
                           juce::roundToInt(scale * 100.0f)};
    auto& cache = DeckCache::getInstance()->flanks;
    if (const auto it = cache.find(key); it != cache.end())
        return it->second;
    if (cache.size() >= 12)
        cache.clear();
    return cache.emplace(key, renderFlankImages(pocketW, flank.plateH, scale)).first->second;
}

} // namespace

float faderLeftInStrip(ChannelSlot slot)
{
    // Exact center of each painted fader well in mixer-group-plate.png (relative to group plate left) minus each
    // strip's offset from group plate left (2, 57, 112, 167, 222); Master is centered inside mixer-master-plate.png.
    switch (slot) {
        case ChannelSlot::track0: return ((90.0f + 168.0f) * 0.5f) / kSrcX - faderWidth * 0.5f - 2.0f;
        case ChannelSlot::track1: return ((263.0f + 341.0f) * 0.5f) / kSrcX - faderWidth * 0.5f - 57.0f;
        case ChannelSlot::track2: return ((437.0f + 516.0f) * 0.5f) / kSrcX - faderWidth * 0.5f - 112.0f;
        case ChannelSlot::track3: return ((612.0f + 690.0f) * 0.5f) / kSrcX - faderWidth * 0.5f - 167.0f;
        case ChannelSlot::groupStrip: return ((787.0f + 865.0f) * 0.5f) / kSrcX - faderWidth * 0.5f - 222.0f;
        case ChannelSlot::master: return 1.5f + (126.0f / masterSrcW) * masterPlateAppW - faderWidth * 0.5f;
    }
    return 25.8f;
}

float sideLeftInStrip(ChannelSlot slot)
{
    return faderLeftInStrip(slot) + sideOffL;
}

float sideRightInStrip(ChannelSlot slot)
{
    return faderLeftInStrip(slot) + sideOffR;
}

FaderGeometry::FaderGeometry(juce::Rectangle<float> frameBounds) : frame(frameBounds)
{
    const float frameSpanFrac = faderFrameBotFrac - faderFrameTopFrac;
    const float t0InsetFrac = (t0Frac - faderFrameTopFrac) / frameSpanFrac;
    const float t1InsetFrac = (faderFrameBotFrac - t1Frac) / frameSpanFrac;
    t0 = frameBounds.getY() + frameBounds.getHeight() * t0InsetFrac;
    t1 = frameBounds.getBottom() - frameBounds.getHeight() * t1InsetFrac;
}

float FaderGeometry::yAtPosition(float position) const
{
    return t1 - (t1 - t0) * juce::jlimit(0.0f, 1.0f, position);
}

int FaderGeometry::litBars(float level)
{
    if (level <= 0.0f)
        return 0;
    return juce::jlimit(1, ledCount,
                        static_cast<int>(std::floor(std::sqrt(level) * static_cast<float>(ledCount) + 0.5f)));
}

juce::Range<float> FaderGeometry::yRangeForBars(int firstBar, int endBar) const
{
    const float span = (t1 - t0) / static_cast<float>(ledCount);
    const float yTop = t1 - static_cast<float>(endBar) * span;
    const float yBot = t1 - static_cast<float>(firstBar) * span;
    return {yTop, yBot};
}

float FlankGeometry::screenY(float wu, float vRel) const
{
    const float hs = hScale();
    const float uSlope = juce::jlimit(0.0f, 1.0f, 1.0f - wu);
    const float fTop = flankTop();
    const float fBot = flankBot();
    const float ft = fTop + flankTopDrop * hs * uSlope;
    const float fb = fBot - flankBotLift * hs * std::pow(uSlope, 1.65f);
    const float v = plateTop + vRel * hs;
    const float frac = (v - fTop) / std::max(1.0f, fBot - fTop);
    return ft + frac * (fb - ft);
}

juce::Rectangle<float> FlankGeometry::bandBounds(float v0Rel, float v1Rel) const
{
    const float yTop = std::min(screenY(0.0f, v0Rel), screenY(1.0f, v0Rel));
    const float yBot = std::max(screenY(0.0f, v1Rel), screenY(1.0f, v1Rel));
    return {xa, yTop, xb - xa, yBot - yTop};
}

juce::Path FlankGeometry::bandContour(float v0Rel, float v1Rel, float inset) const
{
    const float w = std::max(1.0f, xb - xa);
    const float uIn = juce::jlimit(0.0f, 0.4f, inset / w);
    const float vIn = inset / std::max(0.1f, hScale());
    const float va = v0Rel + vIn;
    const float vb = std::max(va + 1.0f, v1Rel - vIn);
    constexpr int steps = 8;

    juce::Path p;
    for (int i = 0; i <= steps; ++i) {
        const float wu = uIn + (1.0f - 2.0f * uIn) * (static_cast<float>(i) / static_cast<float>(steps));
        const float x = xa + wu * w;
        const float y = screenY(wu, va);
        if (i == 0)
            p.startNewSubPath(x, y);
        else
            p.lineTo(x, y);
    }
    for (int i = steps; i >= 0; --i) {
        const float wu = uIn + (1.0f - 2.0f * uIn) * (static_cast<float>(i) / static_cast<float>(steps));
        p.lineTo(xa + wu * w, screenY(wu, vb));
    }
    p.closeSubPath();
    return p.createPathWithRoundedCorners(2.6f);
}

void paintGroupPlate(juce::Graphics& g, juce::Rectangle<float> plateBounds)
{
    if (plateBounds.isEmpty() || !g.clipRegionIntersects(plateBounds.getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int wPx = std::max(1, juce::roundToInt(plateBounds.getWidth() * scale));
    const int hPx = std::max(1, juce::roundToInt(plateBounds.getHeight() * scale));
    const auto& plate = DeckCache::getInstance()->scaledPlate(false, wPx, hPx);
    const juce::Graphics::ScopedSaveState saved{g};
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImage(plate, plateBounds);
}

void paintMasterPlate(juce::Graphics& g, juce::Rectangle<float> plateBounds)
{
    if (plateBounds.isEmpty() || !g.clipRegionIntersects(plateBounds.getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int wPx = std::max(1, juce::roundToInt(plateBounds.getWidth() * scale));
    const int hPx = std::max(1, juce::roundToInt(plateBounds.getHeight() * scale));
    const auto& plate = DeckCache::getInstance()->scaledPlate(true, wPx, hPx);
    const juce::Graphics::ScopedSaveState saved{g};
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImage(plate, plateBounds);
}

void paintRimGlow(juce::Graphics& g, juce::Rectangle<float> frameBounds, float level)
{
    const int lit = FaderGeometry::litBars(level);
    if (lit <= 0 || frameBounds.isEmpty())
        return;
    const auto expanded = frameBounds.expanded(glowPad);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;

    const FaderGeometry geom{frameBounds};
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedFaderFor(geom, scale);

    const float yCut = geom.t1 - static_cast<float>(lit) * (geom.t1 - geom.t0) / static_cast<float>(ledCount);
    const juce::Graphics::ScopedSaveState qualitySaved{g};
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    {
        const juce::Graphics::ScopedSaveState saved{g};
        g.reduceClipRegion(expanded.withTop(yCut).getSmallestIntegerContainer());
        g.setOpacity(1.0f);
        g.drawImage(cached.rimGlow, expanded);
    }
    if (lit < ledCount) {
        const float yTop = std::max(expanded.getY(), yCut - 2.6f);
        const juce::Graphics::ScopedSaveState saved{g};
        g.reduceClipRegion(
            juce::Rectangle<float>{expanded.getX(), yTop, expanded.getWidth(), yCut - yTop}.getSmallestIntegerContainer());
        g.setOpacity(0.40f);
        g.drawImage(cached.rimGlow, expanded);
    }
}

void paintWideFader(juce::Graphics& g, juce::Rectangle<float> frameBounds, float position, float level, bool isFocused,
                    bool isInNote, bool isHovered, bool isPressed)
{
    if (frameBounds.isEmpty())
        return;
    const FaderGeometry geom{frameBounds};
    const float hScale = frameBounds.getHeight() / ((faderFrameBotFrac - faderFrameTopFrac) * plateAppH);
    const float frameInsetY = 2.3f * hScale;
    const juce::Rectangle<float> bodyRect{frameBounds.getX(), geom.t0 - frameInsetY, frameBounds.getWidth(),
                                          (geom.t1 + frameInsetY) - (geom.t0 - frameInsetY)};
    if (!g.clipRegionIntersects(bodyRect.expanded(2.0f).getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedFaderFor(geom, scale);

    // 1 & 2) Non-overlapping opaque RGB blits of unlit (above yCut) and lit (below yCut) pre-rendered glass fader.
    const int lit = FaderGeometry::litBars(level);
    {
        const juce::Graphics::ScopedSaveState qualitySaved{g};
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.setOpacity(1.0f);
        if (lit <= 0) {
            g.drawImage(cached.offFader, bodyRect);
        } else if (lit >= ledCount) {
            g.drawImage(cached.litFader, bodyRect);
        } else {
            const float barSpan = (geom.t1 - geom.t0) / static_cast<float>(ledCount);
            const float yCut = geom.t1 - static_cast<float>(lit) * barSpan;
            const int ySplit = juce::roundToInt(yCut);
            {
                const juce::Graphics::ScopedSaveState saved{g};
                g.reduceClipRegion(bodyRect.withBottom(static_cast<float>(ySplit)).getSmallestIntegerContainer());
                g.drawImage(cached.offFader, bodyRect);
            }
            {
                const juce::Graphics::ScopedSaveState saved{g};
                g.reduceClipRegion(bodyRect.withTop(static_cast<float>(ySplit)).getSmallestIntegerContainer());
                g.drawImage(cached.litFader, bodyRect);
            }
            // Soft internal glass bloom feather bleeding ~3u into the unlit bar right above yCut (no gradient alloc).
            const float tTop = (static_cast<float>(lit) - 0.5f) / static_cast<float>(ledCount);
            const Rgb topMi = sampleStops(stopsMi, tTop);
            const auto bloomCol = juce::Colour::fromRGB(toByte(topMi.r), toByte(topMi.g), toByte(topMi.b));
            const auto inner = frameBounds.reduced(1.2f, 0.0f);
            const float yMid = std::max(geom.t0, yCut - 1.5f);
            const float yTop = std::max(geom.t0, yCut - 3.0f);
            g.setColour(bloomCol.withAlpha(0.24f));
            g.fillRect(juce::Rectangle<float>{inner.getX(), yMid, inner.getWidth(), yCut - yMid});
            if (yMid > yTop) {
                g.setColour(bloomCol.withAlpha(0.10f));
                g.fillRect(juce::Rectangle<float>{inner.getX(), yTop, inner.getWidth(), yMid - yTop});
            }
        }
    }

    // 3) Crisp upright white fader handle with subtle overhang and focus/automation ring when active.
    const float hy = geom.yAtPosition(position);
    const float overhang = frameBounds.getWidth() * handleOverhang;
    const float hxL = frameBounds.getX() - overhang;
    const float hxW = frameBounds.getWidth() + 2.0f * overhang;
    const bool hasRing = isFocused || isInNote;
    const float outHalf = hasRing ? 3.5f : 3.0f;

    const auto ringColour =
        isFocused ? look::colour::focus
                  : (isInNote ? look::colour::automation
                              : juce::Colour::fromRGB(toByte(inkRgb.r), toByte(inkRgb.g), toByte(inkRgb.b)));
    g.setColour(ringColour);
    g.fillRect(juce::Rectangle<float>{hxL, hy - outHalf, hxW, 2.0f * outHalf});

    const float sideInset = hasRing ? 1.5f : 0.0f;
    // Lower grey bevel under the handle face.
    g.setColour(juce::Colour::fromRGB(122, 134, 148));
    g.fillRect(juce::Rectangle<float>{hxL + sideInset, hy + 1.4f, hxW - 2.0f * sideInset, 1.3f});

    // Bright white handle top face (subtle highlight lift on hover/press; no per-frame gradient allocation).
    const juce::uint8 topVal = isPressed ? 255 : (isHovered ? 252 : 247);
    g.setColour(juce::Colour::fromRGB(topVal, topVal, topVal));
    g.fillRect(juce::Rectangle<float>{hxL + sideInset, hy - 1.75f, hxW - 2.0f * sideInset, 3.3f});
    g.setColour(juce::Colours::white);
    g.fillRect(juce::Rectangle<float>{hxL + sideInset, hy - 0.85f, hxW - 2.0f * sideInset, 1.7f});
}

void paintNumberReadout(juce::Graphics& g, const FlankGeometry& flank, const juce::String& digits, bool isEditing)
{
    const auto band = flank.bandBounds(pctV0Rel, pctV1Rel);
    const auto expanded = band.expanded(2.0f);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedFlankFor(flank, scale);
    {
        const juce::Graphics::ScopedSaveState qualitySaved{g};
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.setOpacity(1.0f);
        g.drawImage(cached.pctBox, expanded);
    }

    if (isEditing || digits.isEmpty())
        return;

    const float hs = flank.hScale();
    const float pocketW = std::max(1.0f, flank.xb - flank.xa);
    const float centreX = (flank.xa + flank.xb) * 0.5f;
    const float centreY = (flank.screenY(0.5f, pctV0Rel) + flank.screenY(0.5f, pctV1Rel)) * 0.5f;
    const float shearY = -(flankTopDrop * hs) / pocketW;

    const juce::Graphics::ScopedSaveState saved{g};
    g.addTransform(juce::AffineTransform::translation(-centreX, -centreY)
                       .sheared(0.0f, shearY)
                       .translated(centreX, centreY));

    const float baseFontH = (digits.length() <= 2 ? 12.0f : 10.4f) * std::min(hs, pocketW / sidePocketW);
    auto font = look::font::heading().withHeight(baseFontH).boldened();
    const float maxTextW = std::max(4.0f, pocketW - 2.2f);
    while (juce::GlyphArrangement::getStringWidth(font, digits) > maxTextW && font.getHeight() > 6.5f)
        font = font.withHeight(font.getHeight() - 0.3f);

    g.setColour(juce::Colour::fromRGB(244, 247, 250));
    g.setFont(font);
    const float boxH = (pctV1Rel - pctV0Rel) * hs;
    g.drawText(digits, juce::Rectangle<float>{flank.xa, centreY - boxH * 0.5f, pocketW, boxH},
               juce::Justification::centred, false);
}

void paintSideButton(juce::Graphics& g, const FlankGeometry& flank, SideButtonKind kind, bool isOn, bool isHovered,
                     bool isPressed, bool isFocused, bool isEnabled)
{
    const bool isMute = kind == SideButtonKind::mute;
    const float v0 = isMute ? muteV0Rel : soloV0Rel;
    const float v1 = isMute ? muteV1Rel : soloV1Rel;
    const auto band = flank.bandBounds(v0, v1);
    const auto expanded = band.expanded(2.0f);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedFlankFor(flank, scale);

    const auto& img = isMute ? (isOn ? cached.muteOn : cached.muteOff) : (isOn ? cached.soloOn : cached.soloOff);
    {
        const juce::Graphics::ScopedSaveState qualitySaved{g};
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.setOpacity(isEnabled ? 1.0f : 0.6f);
        g.drawImage(img, expanded);
    }

    if (isHovered || isPressed) {
        g.setColour(juce::Colours::white.withAlpha(isPressed ? 0.22f : 0.10f));
        g.fillPath(flank.bandContour(v0, v1, 0.5f));
    }
    if (isFocused) {
        g.setColour(isOn ? juce::Colour::fromRGB(10, 12, 18) : juce::Colours::white);
        g.strokePath(flank.bandContour(v0, v1, look::size::focusRing * 0.5f),
                     juce::PathStrokeType{look::size::focusRing});
    }
}

void paintSideButtonGlow(juce::Graphics& g, const FlankGeometry& flank, SideButtonKind kind, float opacity)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& cached = cachedFlankFor(flank, scale);
    const bool isMute = kind == SideButtonKind::mute;
    const auto band = flank.bandBounds(isMute ? muteV0Rel : soloV0Rel, isMute ? muteV1Rel : soloV1Rel);
    const auto expanded = band.expanded(switchGlowPad);
    if (!g.clipRegionIntersects(expanded.getSmallestIntegerContainer()))
        return;
    g.setOpacity(opacity);
    g.drawImage(isMute ? cached.muteGlow : cached.soloGlow, expanded);
}

void paintSideInNoteOutline(juce::Graphics& g, const FlankGeometry& flank, float v0Rel, float v1Rel)
{
    g.setColour(look::colour::automation);
    const auto outline = flank.bandContour(v0Rel, v1Rel, -0.5f);
    g.strokePath(outline, juce::PathStrokeType{2.0f});
    const juce::Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(outline);
    const juce::Point<float> corner{flank.xa, flank.screenY(0, v0Rel)};
    juce::Path filled;
    filled.addTriangle(corner, corner.translated(9, 0), corner.translated(0, 9));
    g.fillPath(filled);
}

void clearCache()
{
    auto* cache = DeckCache::getInstance();
    cache->plates.clear();
    cache->faders.clear();
    cache->flanks.clear();
}

} // namespace iconsequence::mixer::RaisedDeck
