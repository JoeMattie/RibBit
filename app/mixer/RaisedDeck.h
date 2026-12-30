#pragma once

#include "../look/Look.h"

namespace iconsequence::mixer {

// Raised hand-painted Mixer fader chassis plates, wide upright backlit glowing glass faders, and angled frosted-glass
// side controls (number readout, MUTE, SOLO).
//
// Pre-scaled chassis plates, static fader layers (unlit smoked glass, fully lit backlit glass with internal bloom, and
// outer rim glow spill), and warped frosted-glass side controls are cached once per (size, scale) inside a
// DeletedAtShutdown singleton so live 20 Hz meter updates only blit pre-rendered native images and draw the upright
// handle.
namespace RaisedDeck {

inline constexpr float plateSrcW = 883.0f;
inline constexpr float plateSrcH = 524.0f;
inline constexpr float masterSrcW = 175.0f;

inline constexpr float groupPlateAppW = 278.0f; // 4 tracks + 2u outline + 56u group strip.
inline constexpr float masterPlateAppW = 52.5f; // Flush inside Master's active outline.
inline constexpr float plateAppH = 165.0f;      // Lower deck height in the 1280x800 page.

inline constexpr float kSrcX = plateSrcW / groupPlateAppW;
inline constexpr float kSrcY = plateSrcH / plateAppH;

inline constexpr float faderWidth = 24.6f; // Wide upright glowing glass fader outer frame width.
inline constexpr int ledCount = 47;
inline constexpr float glowPad = 4.5f;       // Outer backlit glow spill radius around the fader.
inline constexpr float switchGlowPad = 8.0f; // Outer indigo glow spill radius around lit M/S buttons.

// Vertical fractions inside the 165u chassis plate height (0 = plate top, 1 = plate bottom).
inline constexpr float faderFrameTopFrac = 47.0f / plateSrcH;
inline constexpr float faderFrameBotFrac = 510.0f / plateSrcH;
inline constexpr float t0Frac = 49.3f / plateSrcH;
inline constexpr float t1Frac = 507.7f / plateSrcH;

// Side pocket horizontal offsets from the fader's left edge, leaving the sculpted vertical ridge uncovered.
inline constexpr float sideOffL = -76.5f / kSrcX; // -24.08u
inline constexpr float sideOffR = -21.0f / kSrcX; //  -6.61u
inline constexpr float sidePocketW = sideOffR - sideOffL;

// Virtual vertical coordinates along the angled left flank (relative to plate top).
inline constexpr float flankTopRel = 15.8f;
inline constexpr float flankBotRel = 159.0f;
inline constexpr float flankTopDrop = 2.36f; // Straight linear top bevel drop on the left edge.
inline constexpr float flankBotLift = 1.35f; // Gentle upward curvature on the lower-left of S.

inline constexpr float pctV0Rel = 16.9f;
inline constexpr float pctV1Rel = 44.6f;
inline constexpr float muteV0Rel = 48.2f;
inline constexpr float muteV1Rel = 101.4f;
inline constexpr float soloV0Rel = 104.4f;
inline constexpr float soloV1Rel = 158.2f;

// Position of a channel inside its chassis plate so every live fader and side pocket aligns to the sub-pixel.
enum class ChannelSlot { track0 = 0, track1 = 1, track2 = 2, track3 = 3, groupStrip = 4, master = 5 };

enum class SideButtonKind { mute, solo };

// Exact horizontal coordinates (in strip-local units) for the channel's wide fader and angled side pocket.
float faderLeftInStrip(ChannelSlot slot);
float sideLeftInStrip(ChannelSlot slot);
float sideRightInStrip(ChannelSlot slot);

// Vertical geometry of a wide upright backlit-glass fader in local or parent coordinates.
struct FaderGeometry {
    explicit FaderGeometry(juce::Rectangle<float> frameBounds);

    float yAtPosition(float position) const;
    static int litBars(float level);
    juce::Range<float> yRangeForBars(int firstBar, int endBar) const;

    juce::Rectangle<float> frame; // Outer fader frame bounds (24.6u wide at 1280x800).
    float t0 = 0.0f;              // Top of the LED bar stack.
    float t1 = 0.0f;              // Bottom of the LED bar stack.
};

// Angled side-flank geometry for one channel (in whatever coordinate space `origin` is expressed in).
struct FlankGeometry {
    float xa = 0.0f;       // Left edge of side control pocket.
    float xb = 0.0f;       // Right edge of side control pocket.
    float plateTop = 0.0f; // Top of the 165u chassis plate.
    float plateH = plateAppH;

    float hScale() const { return plateH / plateAppH; }
    float flankTop() const { return plateTop + flankTopRel * hScale(); }
    float flankBot() const { return plateTop + flankBotRel * hScale(); }
    float screenY(float wu, float vRel) const;

    // Bounding rectangle of a virtual flank band [v0Rel, v1Rel] on screen.
    juce::Rectangle<float> bandBounds(float v0Rel, float v1Rel) const;
    // Warped contour path (linear top bevel + curved bottom on S) for outlines, focus rings, and hover overlays.
    juce::Path bandContour(float v0Rel, float v1Rel, float inset = 0.0f) const;
};

// Draws the hand-painted 4-track + group strip chassis plate flush into `plateBounds`.
void paintGroupPlate(juce::Graphics&, juce::Rectangle<float> plateBounds);

// Draws the hand-painted Master chassis plate flush inside Master's active outline.
void paintMasterPlate(juce::Graphics&, juce::Rectangle<float> plateBounds);

// Draws the outer backlit glass glow spilling onto the raised plateau around a fader when level > 0.
void paintRimGlow(juce::Graphics&, juce::Rectangle<float> frameBounds, float level);

// Draws the wide upright backlit glowing glass fader + VU meter + upright white handle.
void paintWideFader(juce::Graphics&, juce::Rectangle<float> frameBounds, float position, float level, bool isFocused,
                    bool isInNote, bool isHovered, bool isPressed);

// Draws the angled dark frosted-glass volume readout pocket and number-only digits (no % sign).
void paintNumberReadout(juce::Graphics&, const FlankGeometry&, const juce::String& digits, bool isEditing);

// Draws an angled frosted-glass M or S button (nearly black + glowing cyan letter off; dull indigo + black on).
void paintSideButton(juce::Graphics&, const FlankGeometry&, SideButtonKind, bool isOn, bool isHovered, bool isPressed,
                     bool isFocused, bool isEnabled);

// Draws the soft indigo outer glow spill thrown by a lit M or S button onto the surrounding chassis.
void paintSideButtonGlow(juce::Graphics&, const FlankGeometry&, SideButtonKind, float opacity = 1.0f);

// Draws a rounded/warped automation-note outline hugging a side control pocket.
void paintSideInNoteOutline(juce::Graphics&, const FlankGeometry&, float v0Rel, float v1Rel);

// Clears cached images (useful for tests or memory trimming).
void clearCache();

} // namespace RaisedDeck

} // namespace iconsequence::mixer
