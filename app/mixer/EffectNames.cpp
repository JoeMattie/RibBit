#include "EffectNames.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

namespace {
struct Names {
    const char *kind, *pedal;
};
constexpr Names namesOfPedals[]{
    {"Delay", "Lily Echo"},
    {"Reverb", "Deep Ocean"},
    {"Filter", "Hot Toad"},
    {"EQ", "Voodoo FX 3000"},
    {"Compressor", "Shark Bite"},
    {"Tube drive", "Hot Rod"},
    {"Amp", "Grand Touring"},
    {"Crusher", "8-Bit Hero"},
    {"Distortion", "The Wizard"},
    {"Pumper", "Dolphin Jumper"},
    {"Gate", "The Black"},
    {"Tremolo", "Milkshake"},
    {"Flanger", "Astro-Matic"},
    {"Ring mod", "Final Bell II"},
    {"Vinyl", "The Bubbler"},
    {"Tiny speaker", "4xAA"},
    {"Stutter", "Fry Switch"},
    {"Chorus", "Couch Co-Op"},
    {"Maximizer", "Chick"},
    {"Fuzz", "16-Bit Master"},
};
} // namespace

juce::String bothNamesOf(const EffectKind& kind)
{
    for (const auto& names : namesOfPedals)
        if (std::string_view{names.kind} == kind.name)
            return juce::String{names.pedal} + " (" + names.kind + ")";
    return kind.name;
}

juce::String tooltipAt(int place, const EffectKind* kind, const juce::String& text)
{
    const auto what = kind == nullptr ? juce::String{"empty"} : bothNamesOf(*kind);
    return look::withHeader(shortNameOfPlace(place).toUpperCase() + " - " + what, text);
}

juce::String tooltipOfLink(int place, const Effect& effect)
{
    const auto* kind = kindOf(effect);
    if (kind == nullptr)
        return tooltipAt(place, kind, "Click to choose an effect");
    return tooltipAt(place, kind, isSwitchedOn(effect) ? "Click to show settings" : "Off. Click to show settings");
}

} // namespace iconsequence::mixer
