#pragma once

#include <array>

// The chip of a pattern with automation notes is a bead of clear glass. Its pictures are in the folder glass. All other
// numbers of its look are here, because they were chosen together with these pictures.
//
// A chip is 37 x 21 units. The amount goes from 0 with one automation note to 1 with many. Colours count from 0 to 255.
namespace iconsequence::patterns::glass {

struct Growing {
    float first, more;

    float with(float amount) const { return first + more * amount; }
};

// Automation notes. More look the same.
inline constexpr int fullWith = 16;
inline constexpr float exponentOfAmount = 0.6f; // Below 1, so it grows fast at first: 0.2 with 2, 0.63 with 8.

// How much of the glass lies over the chip of a pattern that has notes too. The shape of that chip runs out sooner.
inline constexpr Growing share{0.16f, 0.84f};
inline constexpr float exponentOfShape = 1.5f;

// The glass bends the light, so near its edge one sees the colours of another place.
inline constexpr float farthestBend = 10, straightAhead = 127.0f / 255; // In units, and as in the picture

// How strong each part of the pictures is.
struct Parts {
    Growing ink;  // Darker where the glass bends the light away
    Growing hill; // Light that gathers in the lower side of the raised front
    Growing lower, reflection, lines, edge, pane;
};
inline constexpr Growing reflection{0.10f, 0.45f}, edge{0.16f, 0.30f}, pane{0.05f, 0.13f};
inline constexpr Parts overNotes{.ink = {0.50f * 0.6f, 0.50f * 0.4f},
                                 .hill = {0.03f, 0.17f},
                                 .lower = {0.05f, 0.22f},
                                 .reflection = reflection,
                                 .lines = {0.05f, 0.22f},
                                 .edge = edge,
                                 .pane = pane};
inline constexpr Parts alone{.ink = {0.42f, 0.14f},
                             .hill = {0.09f, 0.38f},
                             .lower = {0.08f, 0.26f},
                             .reflection = reflection,
                             .lines = {0.04f, 0.22f},
                             .edge = edge,
                             .pane = pane};
inline constexpr std::array light{246.0f, 250.0f, 255.0f};
inline constexpr float mostLight = 0.97f;

// The colours of the notes get a little darker, and glow where light gathers.
inline constexpr Growing brightness{1, -0.10f}, glowInHill{0.30f, 0.50f}, glowInLower{0.25f, 0.30f};
inline constexpr float darkestGlowing = 90, mostGlow = 1.9f;

// Without notes, the empty place behind the glass gets a little lighter.
inline constexpr Growing timesBehind{1.02f, 0.10f}, moreBehind{1, 1.1f};
inline constexpr std::array lightBehind{14.0f, 15.0f, 17.0f};

// The number on the glass is white. In a light skin the empty place is too bright for it.
inline constexpr float brightestBehind = 0.45f, darkerThanPattern = 0.4f;

// The light along the upper edge
inline constexpr Growing shine{0.55f, 0.38f};
inline constexpr std::array lightOfShine{250.0f, 252.0f, 255.0f};

// The glass is darker under the number.
inline constexpr float shadeOfNumber = 0.34f, softnessOfShade = 7.0f / 12; // In units

// A chip as small as in the Pattern Grid, also on a sharp screen, has a little more light.
inline constexpr float widestSmall = 90;        // Pixels
inline constexpr float narrowestWithLines = 24; // The fine lines would only be spots on chips that are smaller still.
inline constexpr Growing shineOnSmall{0.62f, 0.38f};
inline constexpr float timesLinesOnSmall = 1.25f, timesLowerAloneOnSmall = 1.25f;

} // namespace iconsequence::patterns::glass
