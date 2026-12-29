#include "Tooltips.h"

namespace iconsequence {

juce::String Tooltips::getTipFor(juce::Component& underPointer)
{
    return steadyTipFor(underPointer, TooltipWindow::getTipFor(underPointer));
}

juce::String Tooltips::steadyTipFor(juce::Component& underPointer, const juce::String& textNow)
{
    if (control != &underPointer || isVisible() || text.isEmpty() || textNow.isEmpty())
        text = textNow;
    control = &underPointer;
    return text;
}

// JUCE has put it beside the pointer.
void Tooltips::goAside()
{
    const auto* beside = dynamic_cast<const ShowsBeside*>(control.getComponent());
    const auto* page = getParentComponent();
    if (beside == nullptr || page == nullptr)
        return;
    const auto place = page->getLocalArea(control, beside->placeBeside());
    if (!getBounds().intersects(place))
        return;
    const bool hasRoomBelow = place.getBottom() + getHeight() <= page->getHeight();
    setTopLeftPosition(getX(), hasRoomBelow ? place.getBottom() : place.getY() - getHeight());
}

} // namespace iconsequence
