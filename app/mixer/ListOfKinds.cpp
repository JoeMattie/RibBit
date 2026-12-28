#include "ListOfKinds.h"

namespace iconsequence::mixer {

void openListOfKinds(juce::Component& button, std::function<void(const EffectKind&)> onChoose)
{
    juce::PopupMenu menu;
    int item = 0;
    for (const auto& kind : effectKinds())
        menu.addItem(++item, kind.name);
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(button).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [button = juce::Component::SafePointer<juce::Component>{&button},
                                 choose = std::move(onChoose)](int chosen) {
        if (button != nullptr && chosen != 0)
            choose(effectKinds()[static_cast<size_t>(chosen - 1)]);
    });
}

} // namespace iconsequence::mixer
