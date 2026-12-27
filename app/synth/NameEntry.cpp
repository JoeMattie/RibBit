#include "NameEntry.h"
#include "ToText.h"

#include <utility>

namespace iconsequence {

namespace {
constexpr int nameWidth = 212;   // A longer name scrolls. The message beside it has to be read in full.
constexpr int acceptWidth = 104; // Room for Replace with its warning sign
constexpr int cancelWidth = 88;
} // namespace

NameEntry::NameEntry(const PresetList& allPresets) : presets(allPresets)
{
    name.setJustification(juce::Justification::centredLeft);
    name.setInputRestrictions(PresetList::longestName);
    name.onTextChange = [this] { showWhatNameMeans(); };
    name.onReturnKey = [this] {
        showWhatNameMeans(); // The last letter may be so new that nobody has looked at the name yet.
        if (toReplace == 0)
            accept();
    };
    name.onEscapeKey = [this] { onClose(); };
    acceptButton.onClick = [this] {
        showWhatNameMeans();
        const auto mayReplace = replacing.wasMeant();
        if (toReplace == 0 || mayReplace)
            accept();
    };
    cancelButton.onClick = [this] { onClose(); };
    cancelButton.setTooltip("Goes back and changes nothing");
    message.setFont(look::font::label());
    message.setMinimumHorizontalScale(1.0f);

    addAndMakeVisible(name);
    addAndMakeVisible(acceptButton);
    addAndMakeVisible(cancelButton);
    addAndMakeVisible(message);
}

void NameEntry::openForSaving(const std::string& folder, const juce::String& suggestion, Accept whatToDo)
{
    open({suggestion.toStdString(), folder}, false, std::move(whatToDo));
}

void NameEntry::saveInto(const std::string& folder, const juce::String& suggestion)
{
    if (name.getText() == toText(start.name)) {
        name.setText(suggestion, false);
        name.selectAll();
    }
    start = {suggestion.toStdString(), folder};
    showWhatNameMeans();
    if (isShowing())
        name.grabKeyboardFocus(); // The click has taken it, and Return should save.
}

std::optional<std::string> NameEntry::folderToSaveIn() const
{
    return isVisible() && !isRename ? std::optional{start.folder} : std::nullopt;
}

void NameEntry::openForRenaming(const OwnPresetId& old, Accept whatToDo)
{
    open(old, true, std::move(whatToDo));
}

void NameEntry::open(const OwnPresetId& newStart, bool isForRename, Accept whatToDo)
{
    start = newStart;
    isRename = isForRename;
    acceptName = std::move(whatToDo);
    toReplace = 0; // Nobody has been warned yet since the line is open.
    name.setText(toText(start.name), false);
    showWhatNameMeans();
    if (isShowing())
        name.grabKeyboardFocus();
    name.selectAll();
}

void NameEntry::showWhatNameMeans()
{
    const auto typed = name.getText().trim();
    const auto problem = PresetList::problemWithName(typed);
    const auto isItsOwn = isRename && typed.equalsIgnoreCase(toText(start.name));
    const auto other = problem || isItsOwn ? 0 : presets.ownNumber({typed.toStdString(), start.folder});
    if (const auto lost = isRename ? 0 : other; lost != toReplace) { // A warning about another sound is a new one.
        toReplace = lost;
        replacing.warningAppears();
        if (toReplace > 0)
            replacing.moveOldFocusTo(name);
    }
    look::setWarning(acceptButton, toReplace > 0);
    acceptButton.setEnabled(!problem && !(isRename && other > 0));
    acceptButton.setButtonText(isRename ? "Rename" : (toReplace > 0 ? "Replace" : "Save"));
    acceptButton.setTooltip(isRename ? "Gives your sound this name" : "Keeps this sound under this name");

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (other > 0)
        say(isRename ? "This folder already has a sound with this name."
                     : "This folder already has a sound with this name. This replaces it.");
    else if (!presets.own().areKeptForNextTime())
        say("For now, your own sounds are gone when the app closes. The song keeps the ones it uses.");
    else
        say(isRename ? juce::String{} : "Goes into " + shownFolderName(start.folder) + ".", look::colour::textQuiet);
}

void NameEntry::accept()
{
    if (!acceptButton.isEnabled())
        return;
    if (const auto accepted = acceptName(name.getText().trim(), toReplace); !accepted)
        say(toText(accepted.error().message));
    else
        onClose();
}

void NameEntry::say(const juce::String& text, juce::Colour colour)
{
    message.setColour(juce::Label::textColourId, colour);
    message.setText(text, juce::dontSendNotification);
}

void NameEntry::resized()
{
    auto area = getLocalBounds();
    name.setBounds(area.removeFromLeft(nameWidth));
    area.removeFromLeft(look::size::gap);
    acceptButton.setBounds(area.removeFromLeft(acceptWidth));
    area.removeFromLeft(look::size::gap);
    cancelButton.setBounds(area.removeFromLeft(cancelWidth));
    area.removeFromLeft(look::size::gap);
    message.setBounds(area);
}

} // namespace iconsequence
