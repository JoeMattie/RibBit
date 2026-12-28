#include "SaveButtons.h"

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
} // namespace

SaveButtons saveButtonsFor(const SaveState& song)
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

} // namespace iconsequence
