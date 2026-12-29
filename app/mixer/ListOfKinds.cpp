#include "ListOfKinds.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

void ListOfKinds::open(juce::Component& button, int place, std::function<bool()> isStillEmpty,
                       std::function<void(const EffectKind&)> onChoose)
{
    juce::PopupMenu menu;
    int item = 0;
    for (const auto& kind : effectKinds()) {
        ++item; // Also for one that is left out, because it counts them all.
        if (isOnMaster(place) || !isOnlyForMaster(kind.usual))
            menu.addItem(item, kind.name);
    }
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(button).withStandardItemHeight(look::size::touchTarget);
    opened = std::make_shared<Opened>();
    menu.showMenuAsync(options, [list = std::weak_ptr{opened}, isEmpty = std::move(isStillEmpty),
                                 choose = std::move(onChoose)](int chosen) {
        if (const auto stillThere = list.lock())
            stillThere->isOnScreen = false;
        // The news of another song may come only with the question, and closes the list then.
        if (chosen != 0 && !list.expired() && isEmpty() && !list.expired())
            choose(effectKinds()[static_cast<size_t>(chosen - 1)]);
    });
}

void ListOfKinds::close()
{
    const auto closing = std::exchange(opened, nullptr);
    if (closing != nullptr && closing->isOnScreen)
        juce::PopupMenu::dismissAllActiveMenus(); // Only one can be open at a time.
}

} // namespace iconsequence::mixer
