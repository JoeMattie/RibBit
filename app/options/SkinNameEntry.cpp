#include "SkinNameEntry.h"
#include "../look/OwnSkin.h"

namespace iconsequence {

SkinNameEntry::SkinNameEntry()
{
    name.setJustification(juce::Justification::centredLeft);
    name.setInputRestrictions(look::OwnSkin::longestName);
    name.onTextChange = [this] { showWhatNameMeans(); };
    name.onReturnKey = [this] { accept(); };
    name.onEscapeKey = [this] { onClose(); };
    rename.onClick = [this] { accept(); };
    cancel.onClick = [this] { onClose(); };
    message.setFont(look::font::label());
    message.setMinimumHorizontalScale(1.0f);
    look::setColour(message, juce::Label::textColourId, &look::Skin::warning);
    for (auto* part : std::initializer_list<juce::Component*>{&name, &rename, &cancel, &message})
        addAndMakeVisible(part);
}

void SkinNameEntry::open(const juce::String& nameSoFar)
{
    oldName = nameSoFar;
    name.setText(oldName, false);
    showWhatNameMeans();
    if (isShowing())
        name.grabKeyboardFocus();
    name.selectAll();
}

void SkinNameEntry::showWhatNameMeans()
{
    const auto isOfOther = !typed().equalsIgnoreCase(oldName) && isTaken(typed());
    rename.setEnabled(typed().isNotEmpty() && !isOfOther);
    message.setText(isOfOther ? "There is already a skin with this name." : "", juce::dontSendNotification);
}

void SkinNameEntry::accept()
{
    showWhatNameMeans(); // The last letter may be so new that nobody has looked at the name yet.
    if (!rename.isEnabled())
        return;
    const auto newName = typed();
    if (newName != oldName)
        onRename(newName);
    onClose();
}

void SkinNameEntry::resized()
{
    constexpr int nameWidth = 262, renameWidth = 90, cancelWidth = 88;
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& part, int width) {
        part.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(look::size::gap);
    };
    place(name, nameWidth);
    place(rename, renameWidth);
    place(cancel, cancelWidth);
    message.setBounds(area);
}

} // namespace iconsequence
