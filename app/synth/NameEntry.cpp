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

juce::String shortened(const juce::String& longName)
{
    return longName.length() <= longestInMessage
               ? longName
               : longName.substring(0, longestInMessage - 1).trimEnd() + juce::String::fromUTF8("…");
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
    name.setText(toText(start.name), false);
    showWhatNameMeans();
    if (!isReady)
        return;
    takeKeyboard();
    name.selectAll();
}

void NameEntry::showWhatNameMeans()
{
    const auto isRename = purpose == Purpose::oldSound;
    const auto isFolder = purpose == Purpose::newFolder;
    const auto isWave = purpose == Purpose::newWave;
    const auto typed = name.getText().trim();
    const OwnPresetId id{typed.toStdString(), start.folder};
    const auto problem = isFolder ? presets.problemWithFolderName(typed) : presets.problemWith(id);
    const auto isItsOwn = isRename && isSameName(id.name, start.name);
    const auto other = problem || isItsOwn || isFolder ? 0 : presets.ownNumber(id);
    if (const auto lost = isRename ? 0 : other; lost != toReplace) { // A warning about another sound is a new one.
        toReplace = lost;
        replacing.warningAppears();
        if (toReplace > 0)
            replacing.moveOldFocusTo(name);
    }
    look::setWarning(acceptButton, toReplace > 0);
    acceptButton.setEnabled(isReady && !problem && !(isRename && other > 0));
    acceptButton.setButtonText(isFolder ? "Create" : (isRename ? "Rename" : (toReplace > 0 ? "Replace" : "Save")));
    const auto noun = presets.noun();
    acceptButton.setTooltip(isFolder ? juce::String{"Makes an empty folder with this name"}
                                     : (isRename ? "Gives your " + noun : "Keeps this " + noun + " under") +
                                           " this name");

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (other > 0 && isRename) // The list can show another folder.
        say(shortened(shownFolderName(start.folder)) + " already has a sound with this name.");
    else if (other > 0)
        say((isWave ? "You already have a wave" : "This folder already has a sound") +
            juce::String{" with this name. This replaces it."});
    else if (!presets.own().areKeptForNextTime())
        say("For now, your own " + noun + "s are gone when the app closes. The song keeps the ones it uses.");
    else if (isRename)
        say("Renames " + nameWithFolder({shortened(toText(start.name)).toStdString(),
                                         shortened(shownFolderName(start.folder)).toStdString()}) + ".",
            &look::Skin::textQuiet);
    else
        say(isFolder || isWave ? juce::String{} : "Goes into " + shownFolderName(start.folder) + ".",
            &look::Skin::textQuiet);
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
