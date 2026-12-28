#include "SaveButtons.h"
#include "Question.h"

namespace iconsequence {

namespace {
juce::String textFor(NameProblem problem)
{
    switch (problem) {
    case NameProblem::empty:
        return "Type a title.";
    case NameProblem::forbiddenSign:
        return "A title cannot have \\ / : * ? \" < > |";
    case NameProblem::badEnd:
        return "A title cannot end with a dot.";
    case NameProblem::reserved:
        return "Windows keeps this name for itself.";
    case NameProblem::hiddenOnMac:
        return "A title cannot begin with \"._\".";
    case NameProblem::tooLong:
        break;
    }
    return "This title is too long.";
}

const juce::String titleIsTaken = "This folder already has a song with that name.";

SaveButtons forNewSong(const SaveState& song)
{
    if (song.isTaken)
        return {.second = SaveButtons::Second::overwrite, .canUseSecond = true, .why = titleIsTaken};
    return {.canUseFirst = true};
}

SaveButtons forNewTitle(const SaveState& song)
{
    SaveButtons buttons{.first = SaveButtons::First::rename, .canUseFirst = song.canRename};
    if (!song.canRename)
        buttons.why = "This song cannot be renamed now. Use Save new.";
    if (song.isTaken) {
        buttons.second = SaveButtons::Second::overwrite;
        if (song.folder == SaveState::Folder::own) { // Rename leaves the song in its own folder.
            buttons.canUseFirst = false;
            buttons.why = titleIsTaken;
        }
    }
    if (buttons.canUseFirst && song.sameSong.isNotEmpty()) { // They would be one song.
        buttons.canUseFirst = false;
        const juce::String where = song.folder == SaveState::Folder::own ? "here." : "in the folder of your song.";
        buttons.why = "There are already versions of " + song.sameSong + " " + where;
    } else if (buttons.canUseFirst && song.versionOpenIn) {
        buttons.canUseFirst = false;
        buttons.why = questions::isOpenIn("Another version", *song.versionOpenIn, true);
    } else if (buttons.canUseFirst && song.versionsToRename > 1) {
        buttons.why = "Rename changes all " + juce::String{song.versionsToRename} + " versions.";
    }
    const auto isOwnFile = song.isSameName && song.folder == SaveState::Folder::own;
    buttons.canUseSecond = song.folder != SaveState::Folder::none && !isOwnFile;
    return buttons;
}

SaveButtons forSameTitle(const SaveState& song)
{
    return {.canUseFirst = song.needsSaving,
            .second = song.isTaken ? SaveButtons::Second::overwrite : SaveButtons::Second::saveNew,
            .canUseSecond = song.folder == SaveState::Folder::other && !song.problem};
}

SaveButtons withoutVersions(const SaveState& song)
{
    if (song.isOtherChosen)
        return {.canUseFirst = song.needsSaving, .second = SaveButtons::Second::overwrite, .canUseSecond = true};
    if (song.hasFile && !song.hasNewTitle)
        return forSameTitle(song);
    if (song.problem)
        return {.first = song.hasFile ? SaveButtons::First::rename : SaveButtons::First::save,
                .why = textFor(*song.problem)};
    return song.hasFile ? forNewTitle(song) : forNewSong(song);
}
} // namespace

SaveButtons saveButtonsFor(const SaveState& song)
{
    auto buttons = withoutVersions(song);
    if (song.openIn && buttons.second == SaveButtons::Second::overwrite && buttons.canUseSecond) {
        buttons.canUseSecond = false;
        buttons.why =
            questions::isOpenIn(song.isOtherChosen ? "This song" : "The song with this name", *song.openIn, true);
    }
    const auto isGreySaveNew = buttons.second == SaveButtons::Second::saveNew && !buttons.canUseSecond;
    if (song.isVersionMode && isGreySaveNew && !(song.hasFile && song.hasNewTitle)) {
        buttons.second = SaveButtons::Second::saveNewVersion;
        buttons.canUseSecond = song.hasFile;
    }
    return buttons;
}

} // namespace iconsequence
