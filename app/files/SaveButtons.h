#pragma once

#include "songfile/storage/FileNames.h"
#include "songfile/storage/WhichSong.h"

namespace iconsequence {

// What the SONG window knows when it decides about its two buttons that save.
struct SaveState {
    bool hasFile = false;       // The open song has one.
    bool needsSaving = false;   // Save has something to do for it.
    bool canRename = false;     // Nothing forbids to change the file that it has.
    bool isOtherChosen = false; // Another song is selected in the list.
    bool hasNewTitle = false;   // Somebody has typed another title than the name of its file.
    bool isSameName = false;    // And only capitals or accents are different.
    std::optional<NameProblem> problem; // With the title as the name of a file.
    enum class Folder { own, other, none } folder = Folder::own; // The one that is shown. None for the list of drives.
    bool isTaken = false; // Another song in the folder that is shown has this title.
    std::optional<WhichSong> openIn = {}; // The song that Overwrite would write over is open in this other place.
    // Only in Version mode, and for a new title: how many versions get another name with it, where one of the others is
    // open, and which song in the own folder of this one has the same words before the version already.
    bool isVersionMode = false;
    int versionsToRename = 1;
    std::optional<WhichSong> versionOpenIn = {};
    juce::String sameSong = {};
};

struct SaveButtons {
    // The first saves the open song into its own file, which Rename then gives the new title.
    enum class First { save, rename } first = First::save;
    bool canUseFirst = false;
    // The second makes a new file, or puts the open song into the file of another one. In Version mode, it makes the
    // next version where Save new would be grey.
    enum class Second { saveNew, saveNewVersion, overwrite } second = Second::saveNew;
    bool canUseSecond = false;
    // One of them is grey although somebody could expect it to work, or does more than that. Beside a grey Overwrite,
    // it is never about Rename.
    juce::String why;

    bool operator==(const SaveButtons&) const = default;
};

SaveButtons saveButtonsFor(const SaveState&);

} // namespace iconsequence
