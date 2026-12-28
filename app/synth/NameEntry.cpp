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
        if (!losesOther())
            accept();
    };
    name.onEscapeKey = [this] { onClose(); };
    acceptButton.onClick = [this] {
        showWhatNameMeans();
        const auto mayReplace = replacing.wasMeant();
        if (!losesOther() || mayReplace)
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

void NameEntry::openForSaving(const SoundFolder& target, const juce::String& suggestion, Accept whatToDo,
                              bool isFileGone)
{
    open(suggestion, target, Purpose::newSound, std::move(whatToDo));
    if (!isFileGone)
        return;
    withoutFile = presets.soundNamed(suggestion, target);
    showWhatNameMeans();
}

void NameEntry::saveInto(const SoundFolder& target, const juce::String& suggestion)
{
    if (name.getText() == startName) {
        name.setText(suggestion, false);
        name.selectAll();
    }
    startName = suggestion;
    folder = target;
    showWhatNameMeans();
    takeKeyboard(); // The click has taken it, and Return should save.
}

void NameEntry::takeKeyboard()
{
    if (isShowing())
        name.grabKeyboardFocus();
}

std::optional<SoundFolder> NameEntry::folderToSaveIn() const
{
    return purpose == Purpose::newSound ? std::optional{folder} : std::nullopt;
}

void NameEntry::openForRenaming(const juce::String& oldName, const SoundFolder& where, Accept whatToDo)
{
    open(oldName, where, Purpose::oldSound, std::move(whatToDo));
}

void NameEntry::openForFolder(const juce::String& suggestion, Accept whatToDo)
{
    open(suggestion, {}, Purpose::newFolder, std::move(whatToDo));
}

void NameEntry::openBesideWork(const OwnPresetId& suggestion, Accept whatToDo)
{
    open(toText(suggestion.name), {SoundFolder::Kind::own, suggestion.folder}, Purpose::newWave, std::move(whatToDo));
}

void NameEntry::setReady(bool ready)
{
    if (std::exchange(isReady, ready) != ready)
        showWhatNameMeans();
}

void NameEntry::open(const juce::String& newName, const SoundFolder& newFolder, Purpose newPurpose, Accept whatToDo)
{
    startName = newName;
    folder = newFolder;
    purpose = newPurpose;
    acceptName = std::move(whatToDo);
    isReady = purpose != Purpose::newWave;
    toReplace.reset(); // Nobody has been warned yet since the line is open.
    withoutFile.reset();
    name.setText(startName, false);
    showWhatNameMeans();
    if (!isReady)
        return;
    takeKeyboard();
    name.selectAll();
}

std::optional<juce::String> NameEntry::problemWithSoundName(const juce::String& typed) const
{
    return folder.kind == SoundFolder::Kind::song ? PresetList::problemWithName(typed)
                                                  : presets.problemWith({typed.toStdString(), folder.name});
}

void NameEntry::showWhatNameMeans()
{
    const auto isRename = purpose == Purpose::oldSound;
    const auto isFolder = purpose == Purpose::newFolder;
    const auto isWave = purpose == Purpose::newWave;
    const auto typed = name.getText().trim();
    const auto problem = isFolder ? presets.problemWithFolderName(typed) : problemWithSoundName(typed);
    const auto isItsOwn = isRename && isSameName(typed.toStdString(), startName.toStdString());
    const auto other = problem || isItsOwn || isFolder ? std::nullopt : presets.soundNamed(typed, folder);
    if (const auto lost = isRename ? std::nullopt : other;
        lost != toReplace) { // A warning about another sound is a new one.
        toReplace = lost;
        replacing.warningAppears();
        if (losesOther())
            replacing.moveOldFocusTo(name);
    }
    look::setWarning(acceptButton, losesOther());
    acceptButton.setEnabled(isReady && !problem && !(isRename && other));
    acceptButton.setButtonText(isFolder ? "Create" : (isRename ? "Rename" : (losesOther() ? "Replace" : "Save")));
    const auto noun = presets.noun();
    acceptButton.setTooltip(isFolder ? juce::String{"Makes an empty folder with this name"}
                                     : (isRename ? "Gives your " + noun : "Keeps this " + noun + " under") +
                                           " this name");

    if (problem)
        say(typed.isEmpty() ? juce::String{} : *problem);
    else if (other && isRename) // The list can show another folder.
        say(shortened(folder.shownName()) + " already has a sound with this name.");
    else if (other && !losesOther())
        say("The file of this sound is gone. This saves it again.", &look::Skin::textQuiet);
    else if (other)
        say((isWave ? "You already have a wave" : "This folder already has a sound") +
            juce::String{" with this name. This replaces it."});
    else if (folder.kind != SoundFolder::Kind::song && !presets.own().areKeptForNextTime())
        say("For now, your own " + noun + "s are gone when the app closes. The song keeps the ones it uses.");
    else if (isRename)
        say("Renames " + nameWithFolder(shortened(startName), shortened(folder.shownName())) + ".",
            &look::Skin::textQuiet);
    else
        say(isFolder || isWave ? juce::String{} : "Goes into " + folder.shownName() + ".", &look::Skin::textQuiet);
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
