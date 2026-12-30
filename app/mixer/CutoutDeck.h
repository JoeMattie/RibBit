#pragma once

#include "../look/Look.h"

namespace iconsequence::mixer {

// Continuous flat chassis plates, milled cutout holes (rounded top-left inner corner only, crisp 90 deg bottom-left),
// and backlit translucent glass angled 3D faders + VU meters for the Mixer channels.
//
// All surface and meter colours live here so skins and colour passes stay in one place. Static layers (bevel rim,
// unlit smoked glass hole, fully lit backlit glass hole with internal bloom, and outer rim glow spill) are pre-rendered
// once per (size, scale, skin, plate kind) and shared across channels, so live 20 Hz meter updates only blit the
// cached layers and draw the diagonal handle.
namespace CutoutDeck {

inline constexpr float holeWidth = 16.0f;
inline constexpr float controlsWidth = 35.0f;
inline constexpr float topLeftRadius = 4.5f; // Top-left inner corner only; bottom-left stays crisp 90 deg.
inline constexpr float baseTaper = 8.2f;     // Linear perspective taper across the 16-unit hole at 145u height.
inline constexpr float baseHoleHeight = 145.0f;
inline constexpr float bevelPad = 1.5f;
inline constexpr float glowPad = 4.5f;
inline constexpr float deckBridge = 3.5f; // Solid flat top and bottom bridges keeping the plate dead flat.
inline constexpr int ledCount = 47;

struct DeckPalette {
    juce::Colour face;
    juce::Colour hi;
    juce::Colour lo;
    juce::Colour well;
    juce::Colour wallTop;
    juce::Colour wallBot;
    juce::Colour ridge;

    bool operator==(const DeckPalette&) const = default;
};

// Centralized deck palette for dark 4-track/Master plates (isStrip = false) and light group-strip plates (isStrip =
// true). Matches the approved RibBit palette exactly and adapts cleanly to Daylight and other skins.
DeckPalette deckPalette(bool isStrip);

// Linear perspective geometry inside a milled cutout hole rectangle.
struct Geometry {
    explicit Geometry(juce::Rectangle<float> holeBounds);

    // Logical vertical coordinate v in [yt, yb] mapped to screen Y at horizontal fraction w in [0, 1]
    // (w = 0 at deep left drop xa, w = 1 at flush right edge xb).
    float screenY(float w, float v) const;
    float rampTop(float w) const;
    float rampBottom(float w) const;

    // Logical vertical coordinate of a normalized fader position in [0, 1] (0 = bottom, 1 = top).
    float vAtPosition(float position) const;

    // Number of lit LED glass bars for linear meter level in [0, 1] (square-law, matching fader handle).
    static int litBars(float level);

    // Vertical bounding span on screen of bars [firstBar, endBar) across both left and right edges of the slanted ramp.
    juce::Range<float> screenYRangeForBars(int firstBar, int endBar) const;

    // Rounded top-left corner only (crisp 90 deg on the other three corners).
    juce::Path holeClipPath() const;

    juce::Rectangle<float> hole;
    float cy = 0.0f;
    float hh = 0.0f;
    float taper = 0.0f;
    float topLeftR = 0.0f;
    float t0 = 0.0f;
    float t1 = 0.0f;
};

// Draws one continuous flat-topped chassis plate (used for each 4-track group, each group strip, and Master).
void paintFlatPlate(juce::Graphics&, juce::Rectangle<float> plate, bool isStrip);

// Draws the 1.5u outer milled bevel lip around a cutout hole on the flat deck plate.
void paintOuterBevel(juce::Graphics&, juce::Rectangle<float> holeBounds, bool isStrip);

// Draws the faint backlit glass glow spilling onto the deck rim outside a cutout hole when level > 0.
void paintRimGlow(juce::Graphics&, juce::Rectangle<float> holeBounds, bool isStrip, float level);

// Draws the complete recessed backlit-glass 3D fader + VU meter + diagonal white handle inside `holeBounds`.
// `position` is in [0, 1] (square-law fader position), `level` is linear meter level in [0, 1].
void paintRecessedFader(juce::Graphics&, juce::Rectangle<float> holeBounds, bool isStrip, float position, float level,
                        bool isFocused, bool isInNote, bool isHovered, bool isPressed);

// Clears cached images (useful for tests or memory trimming; caches also auto-invalidate on skin/size/scale changes).
void clearCache();

} // namespace CutoutDeck

} // namespace iconsequence::mixer
