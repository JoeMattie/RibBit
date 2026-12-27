#pragma once

#include "songfile/storage/FileNames.h"

namespace iconsequence {

// What the SONG window knows when it decides about its two buttons that save.
struct SaveState {
    bool hasFile = false;       // The open song has one.
    bool needsSaving = false;   // It has changes that are not saved, or its file is not there any more.
    bool canRename = false;     // Nothing forbids to change the file that it has.
    bool isOtherChosen = false; // Another song is selected in the list.
    bool hasNewTitle = false;   // Somebody has typed another title than the name of its file.
    bool isSameName = false;    // And only capitals or accents are different.
    std::optional<NameProblem> problem; // With the title as the name of a file.
    enum class Folder { own, other, none } folder = Folder::own; // The one that is shown. None for the list of drives.
    bool isTaken = false; // Another song in the folder that is shown has this title.
};

struct SaveButtons {
    // The first saves the open song into its own file, which Rename then gives the new title.
    enum class First { save, rename } first = First::save;
    bool canUseFirst = false;
    // The second makes a new file, or puts the open song into the file of another one.
    enum class Second { saveNew, overwrite } second = Second::saveNew;
    bool canUseSecond = false;
    juce::String why; // One of them is grey although somebody could expect it to work.

    bool operator==(const SaveButtons&) const = default;
};

SaveButtons saveButtonsFor(const SaveState&);

} // namespace iconsequence
