#include "NameEntry.h"
#include "ToText.h"

#include <utility>

namespace iconsequence {

namespace {
constexpr int nameWidth = 260;
constexpr int acceptWidth = 104; // Room for Replace with its warning sign
constexpr int cancelWidth = 88;
constexpr double replaceWarningMilliseconds = 500.0; // How long Replace must show before a press can replace.
} // namespace

NameEntry::NameEntry(const PresetList& allPresets) : presets(allPresets)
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
    acceptButton.addMouseListener(this, false);
    acceptButton.onStateChange = [this] { // JUCE puts it down for a key too, and once more when the mouse lets go.
        if (acceptButton.isDown() && !isHeldByMouse)
            beginPress();
    };
    acceptButton.onClick = [this] {
        const auto mayReplace = std::exchange(pressMayReplace, std::nullopt);
        const auto mayReplaceNow = warningHasWaitedLongEnough() ? toReplace : std::vector<OwnPresetNumber>{};
        const auto allowed = mayReplace.value_or(mayReplaceNow);
        showWhatNameMeans();
        if (toReplace.empty() || toReplace == allowed)
            accept();
    };
    cancelButton.onClick = [this] { onClose(); };
    cancelButton.setTooltip("Goes back and changes nothing");
    message.setFont(look::font::label());
    message.setColour(juce::Label::textColourId, look::colour::warning);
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
}

void NameEntry::openForRenaming(const juce::String& oldName, Accept whatToDo)
{
    renamedFrom = oldName;
    open(oldName, std::move(whatToDo));
}

void NameEntry::open(const juce::String& suggestion, Accept whatToDo)
{
    acceptName = std::move(whatToDo);
    toReplace.clear(); // Nobody has been warned yet since the line is open.
    pressMayReplace.reset();
    name.setText(suggestion, false);
    showWhatNameMeans();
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
        warningShownSince = juce::Time::getMillisecondCounterHiRes();
    }
    look::setWarning(acceptButton, !toReplace.empty());
    acceptButton.setEnabled(!problem && !(isTaken && renamedFrom));
    acceptButton.setButtonText(renamedFrom ? "Rename" : (isTaken ? "Replace" : "Save"));
    acceptButton.setTooltip(renamedFrom ? "Gives your sound this name" : "Keeps this sound under this name");

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (isTaken)
        say(renamedFrom ? "You already have a sound with this name."
                        : "You already have a sound with this name. This replaces it.");
    else if (!presets.own().areKeptForNextTime())
        say("For now, your own sounds are gone when the app closes. The song keeps the ones it uses.");
    else
        say({});
}

void NameEntry::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent != &acceptButton)
        return;
    isHeldByMouse = true;
    beginPress();
}

void NameEntry::mouseUp(const juce::MouseEvent& event)
{
    if (event.eventComponent == &acceptButton)
        isHeldByMouse = false;
}

bool NameEntry::warningHasWaitedLongEnough() const
{
    return !toReplace.empty() &&
           juce::Time::getMillisecondCounterHiRes() - warningShownSince >= replaceWarningMilliseconds;
}

void NameEntry::beginPress()
{
    pressMayReplace = warningHasWaitedLongEnough() ? toReplace : std::vector<OwnPresetNumber>{};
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
    name.setBounds(area.removeFromLeft(nameWidth));
    area.removeFromLeft(look::size::gap);
    acceptButton.setBounds(area.removeFromLeft(acceptWidth));
    area.removeFromLeft(look::size::gap);
    cancelButton.setBounds(area.removeFromLeft(cancelWidth));
    area.removeFromLeft(look::size::gap);
    message.setBounds(area);
}

} // namespace iconsequence
