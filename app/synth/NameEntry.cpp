#include "NameEntry.h"
#include "ToText.h"

#include <utility>

namespace iconsequence {

namespace {
constexpr int nameWidth = 212; // A longer name scrolls. The message beside it has to be read in full.
constexpr int leastNameWidth = 130;
constexpr int messageWidth = 190;
constexpr int acceptWidth = 104; // Room for Replace with its warning sign
constexpr int cancelWidth = 88;
} // namespace

NameEntry::NameEntry(const PresetList& allPresets) : presets(allPresets), name("Name of the " + allPresets.noun())
{
    name.setJustification(juce::Justification::centredLeft);
    name.setInputRestrictions(PresetList::longestName);
    name.onTextChange = [this] { showWhatNameMeans(); };
    name.onReturnKey = [this] {
        showWhatNameMeans(); // The last letter may be so new that nobody has looked at the name yet.
        if (toReplace.empty())
            accept();
    };
    name.onEscapeKey = [this] { onClose(); };
    acceptButton.onClick = [this] {
        showWhatNameMeans();
        const auto mayReplace = replacing.wasMeant();
        if (toReplace.empty() || mayReplace)
            accept();
    };
    cancelButton.onClick = [this] { onClose(); };
    cancelButton.setTooltip("Goes back and changes nothing");
    message.setFont(look::font::label());
    look::setColour(message, juce::Label::textColourId, &look::Skin::warning);
    message.setMinimumHorizontalScale(1.0f);

    addAndMakeVisible(name);
    addAndMakeVisible(acceptButton);
    addAndMakeVisible(cancelButton);
    addAndMakeVisible(message);
}

void NameEntry::openForSaving(const juce::String& suggestion, Accept whatToDo)
{
    renamedFrom.reset();
    open(suggestion, std::move(whatToDo));
    takeKeyboard();
}

void NameEntry::openForRenaming(const juce::String& oldName, Accept whatToDo)
{
    renamedFrom = oldName;
    open(oldName, std::move(whatToDo));
    takeKeyboard();
}

void NameEntry::openBesideWork(const juce::String& suggestion, Accept whatToDo)
{
    renamedFrom.reset();
    open(suggestion, std::move(whatToDo));
    setReady(false);
}

void NameEntry::setReady(bool ready)
{
    if (std::exchange(isReady, ready) != ready)
        showWhatNameMeans();
}

void NameEntry::open(const juce::String& suggestion, Accept whatToDo)
{
    acceptName = std::move(whatToDo);
    isReady = true;
    toReplace.clear(); // Nobody has been warned yet since the line is open.
    name.setText(suggestion, false);
    showWhatNameMeans();
}

void NameEntry::takeKeyboard()
{
    if (isShowing())
        name.grabKeyboardFocus();
    name.selectAll();
}

void NameEntry::showWhatNameMeans()
{
    const auto typed = name.getText().trim();
    const auto problem = presets.problemWithName(typed);
    const auto isItsOwn = renamedFrom && typed.equalsIgnoreCase(*renamedFrom);
    const auto isTaken = !problem && !isItsOwn && !presets.allNamed(typed.toStdString()).empty();
    const auto others =
        isTaken && !renamedFrom ? presets.ownNamed(typed.toStdString()) : std::vector<OwnPresetNumber>{};
    if (others != toReplace) { // A warning about another sound is a new one.
        toReplace = others;
        replacing.warningAppears();
        if (!toReplace.empty())
            replacing.moveOldFocusTo(name);
    }
    look::setWarning(acceptButton, !toReplace.empty());
    acceptButton.setEnabled(isReady && !problem && !(isTaken && renamedFrom));
    acceptButton.setButtonText(renamedFrom ? "Rename" : (isTaken ? "Replace" : "Save"));
    const auto noun = presets.noun();
    acceptButton.setTooltip((renamedFrom ? "Gives your " + noun : "Keeps this " + noun + " under") + " this name");

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (isTaken)
        say("You already have a " + noun + " with this name." + (renamedFrom ? "" : " This replaces it."));
    else if (!presets.own().areKeptForNextTime())
        say("For now, your own " + noun + "s are gone when the app closes. The song keeps the ones it uses.");
    else
        say({});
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

void NameEntry::say(const juce::String& text)
{
    message.setText(text, juce::dontSendNotification);
}

void NameEntry::resized()
{
    auto area = getLocalBounds();
    const auto besideMessage = area.getWidth() - acceptWidth - cancelWidth - 3 * look::size::gap - messageWidth;
    name.setBounds(area.removeFromLeft(juce::jlimit(leastNameWidth, nameWidth, besideMessage)));
    area.removeFromLeft(look::size::gap);
    acceptButton.setBounds(area.removeFromLeft(acceptWidth));
    area.removeFromLeft(look::size::gap);
    cancelButton.setBounds(area.removeFromLeft(cancelWidth));
    area.removeFromLeft(look::size::gap);
    message.setBounds(area);
}

} // namespace iconsequence
