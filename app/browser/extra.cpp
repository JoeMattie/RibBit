#include "app.h"
#include "synth/AutomationText.cpp"
#include "shell/DoubleClickTime.cpp"
#include "shell/Network.cpp"
#include "synth/ValueText.cpp"
#include "synth/ControlLayout.cpp"
// The grid-only host has no mixer panels or slider registry.
namespace iconsequence::mixer {
const std::vector<EffectKind>& effectKinds()
{
    static const std::vector<EffectKind> empty;
    return empty;
}
const EffectSetting* sliderFor(const EffectControl&)
{
    return nullptr;
}
} // namespace iconsequence::mixer
