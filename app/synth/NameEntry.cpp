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
constexpr int longestInMessage = 24; // Letters, so that the words around a name are still there.

juce::String shortFolderName(const std::string& folder)
{
    return shortened(shownFolderName(folder), longestInMessage);
}
} // namespace

NameEntry::NameEntry(const PresetList& allPresets, Names names)
    : presets(allPresets),
      purpose(names == Names::folders ? Purpose::newFolder : Purpose::newSound),
      name("Name of the " + (names == Names::folders ? "folder" : allPresets.noun()))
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
        const auto wasMeant = replacing.wasMeant();
        if (toReplace == 0 || wasMeant)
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
    showWhatNameMeans();
}

void NameEntry::openForSaving(const std::string& folder, const juce::String& suggestion, Accept whatToDo)
{
    open({suggestion.toStdString(), folder}, Purpose::newSound, std::move(whatToDo));
}

void NameEntry::saveInto(const std::string& folder, const juce::String& suggestion)
{
    if (name.getText() == toText(start.name)) {
        name.setText(suggestion, false);
        name.selectAll();
    }
    start = {suggestion.toStdString(), folder};
    showWhatNameMeans();
    takeKeyboard(); // The click has taken it, and Return should save.
}

void NameEntry::takeKeyboard()
{
    if (isShowing())
        name.grabKeyboardFocus();
}

std::optional<std::string> NameEntry::folderToSaveIn() const
{
    return purpose == Purpose::newSound ? std::optional{start.folder} : std::nullopt;
}

void NameEntry::openForRenaming(const OwnPresetId& old, Accept whatToDo)
{
    open(old, Purpose::oldSound, std::move(whatToDo));
}

void NameEntry::openForFolder(const juce::String& suggestion, Accept whatToDo)
{
    open({suggestion.toStdString()}, Purpose::newFolder, std::move(whatToDo));
}

void NameEntry::openForRenamingFolder(const std::string& old, Accept whatToDo)
{
    open({shownFolderName(old).toStdString(), old}, Purpose::oldFolder, std::move(whatToDo));
}

void NameEntry::openForMoving(const std::string& folder, const juce::String& suggestion, Accept whatToDo)
{
    open({suggestion.toStdString(), folder}, Purpose::movedSound, std::move(whatToDo));
}

void NameEntry::openBesideWork(const OwnPresetId& suggestion, Accept whatToDo)
{
    open(suggestion, Purpose::newWave, std::move(whatToDo));
}

void NameEntry::setReady(bool ready)
{
    if (std::exchange(isReady, ready) != ready)
        showWhatNameMeans();
}

void NameEntry::open(const OwnPresetId& newStart, Purpose newPurpose, Accept whatToDo)
{
    start = newStart;
    purpose = newPurpose;
    acceptName = std::move(whatToDo);
    isReady = purpose != Purpose::newWave;
    toReplace = 0; // Nobody has been warned yet since the line is open.
    name.setTitle("Name of the " + (isForFolder() ? "folder" : presets.noun()));
    name.setText(toText(start.name), false);
    showWhatNameMeans();
    if (!isReady)
        return;
    takeKeyboard();
    name.selectAll();
}

void NameEntry::showWhatNameMeans()
{
    const auto typed = name.getText().trim();
    const OwnPresetId id{typed.toStdString(), start.folder};
    const auto renamedFolder = purpose == Purpose::oldFolder ? std::optional{start.folder} : std::nullopt;
    const auto problem = isForFolder() ? presets.problemWithFolderName(typed, renamedFolder) : presets.problemWith(id);
    const auto isItsOwn = purpose == Purpose::oldSound && isSameName(id.name, start.name);
    const auto other = problem || isItsOwn || isForFolder() ? 0 : presets.ownNumber(id);
    if (const auto lost = mayReplace() ? other : 0; lost != toReplace) { // A warning about another sound is a new one.
        toReplace = lost;
        replacing.warningAppears();
        if (toReplace > 0)
            replacing.moveOldFocusTo(name);
    }
    look::setWarning(acceptButton, toReplace > 0);
    acceptButton.setEnabled(isReady && !problem && other == toReplace);
    acceptButton.setButtonText(wordOnButton());
    acceptButton.setTooltip(whatButtonDoes());

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (other > 0 && !mayReplace()) // The list can show another folder.
        say(shortFolderName(start.folder) + " already has a sound with this name.");
    else if (other > 0)
        say((purpose == Purpose::newWave ? "You already have a wave" : "This folder already has a sound") +
            juce::String{" with this name. This replaces it."});
    else if (purpose != Purpose::movedSound && !presets.own().areKeptForNextTime())
        say("For now, your own " + presets.noun() + "s are gone when the app closes. The song keeps the ones it uses.");
    else
        say(whatHappens(), &look::Skin::textQuiet);
}

juce::String NameEntry::wordOnButton() const
{
    switch (purpose) {
    case Purpose::newFolder:
        return "Create";
    case Purpose::oldSound:
    case Purpose::oldFolder:
        return "Rename";
    case Purpose::movedSound:
        return "Move";
    default:
        return toReplace > 0 ? "Replace" : "Save";
    }
}

juce::String NameEntry::whatButtonDoes() const
{
    switch (purpose) {
    case Purpose::newFolder:
        return "Makes an empty folder with this name";
    case Purpose::oldFolder:
        return "Gives your folder this name";
    case Purpose::oldSound:
        return "Gives your " + presets.noun() + " this name";
    case Purpose::movedSound:
        return "Moves your sound and gives it this name";
    default:
        return "Keeps this " + presets.noun() + " under this name";
    }
}

juce::String NameEntry::whatHappens() const
{
    const auto folder = shortFolderName(start.folder);
    switch (purpose) {
    case Purpose::newSound:
        return "Goes into " + shownFolderName(start.folder) + ".";
    case Purpose::oldSound:
        return "Renames " +
               nameWithFolder({shortened(toText(start.name), longestInMessage).toStdString(), folder.toStdString()}) +
               ".";
    case Purpose::movedSound:
        return "Goes into " + folder + ". There it needs another name.";
    case Purpose::oldFolder:
        return "Renames the folder " + folder + ".";
    default:
        return {};
    }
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

void NameEntry::say(const juce::String& text, look::ColourName colour)
{
    look::setColour(message, juce::Label::textColourId, colour);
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
