#pragma once

#include "DriveWait.h"
#include "LatestAnswer.h"
#include "Moved.h"
#include "Paths.h"
#include "SongDesk.h"
#include "songfile/storage/FolderReader.h"

namespace iconsequence {

// What the SONG window shows of the disk: one folder with its folders and songs, or the list of drives.
//
// It draws nothing. A drive can take as long as it likes, so the screen's thread never asks one. Until the drive has
// answered, there is no row but the way up, and a message says why. Each request takes the place of the one before it.
//
// In Version mode, all versions of a song are one row. Who opens it or saves over it means the newest file. Who moves
// or deletes it means all files that it had when they did that. It counts as the open song when one of its files is it.
//
// When the other of two open songs comes into view, that one is chosen in its folder. One without a file leaves the
// folder as it is, so that it can be saved there.
class SongBrowser final : private juce::ChangeListener {
public:
    struct Row {
        enum class Kind { above, folder, song, drive }; // The one above is always the first row, and its name is "..".

        Kind kind;
        std::filesystem::path path;
        juce::String name; // As people see it, so a song has no ending.
        std::optional<std::filesystem::file_time_type> changed = {};
        std::filesystem::path leadsTo = {}; // The song in another place, if this is only a link to it.
        juce::String where = {};            // The path of a folder that lies elsewhere. The name does not tell it.
        // The files of an entry in Version mode, the newest last. The path and the date are those of the newest. Empty
        // for a song with one version.
        std::vector<std::filesystem::path> versions = {};

        std::vector<std::filesystem::path> files() const { return versions.empty() ? std::vector{path} : versions; }
        bool stands(const std::filesystem::path& file) const // For this file, alone or with others.
        {
            return path == file || std::ranges::find(versions, file) != versions.end();
        }
        juce::String fileName() const; // Without its ending. In Version mode, the name can be another one.
        bool operator==(const Row&) const = default;
    };

    explicit SongBrowser(SongDesk&);
    ~SongBrowser() override;

    std::function<bool()> hasPathDraft = [] { return false; };
    juce::ChangeBroadcaster changes; // Tells its listeners about everything here, a moment later.

    // To the folder of the open song, with that song chosen. A song that was never saved leads to the folder for new
    // songs.
    void goHome();
    bool isAway() const; // Whether goHome() would lead anywhere.
    // Give it a whole path. The path of a file leads to its folder.
    void goTo(const std::filesystem::path& folder, const std::filesystem::path& toChoose = {});
    void goToTyped(const juce::String&);
    // To the folder above, or from the top of a drive to the list of drives. Where it came from is chosen.
    void goUp();
    void refresh(); // Reads the same folder again. Its rows stay until the new ones are there.
    void setVersionMode(bool); // What is chosen stays so.
    bool isVersionMode() const { return isGrouped; }

    // Only the ways out while the message stands in place of the rest.
    const std::vector<Row>& rows() const { return isRead && message().isEmpty() ? all : waysOut; }
    juce::String message() const;
    juce::String pathText() const; // Empty in the list of drives.
    int visits() const { return visited; } // One more each time that somebody goes somewhere, also to the same place.
    bool isOpenSong(const Row& row) const { return !openFileIn(row).empty(); }
    // The file of this row that is the open song. Empty when none is.
    std::filesystem::path openFileIn(const Row& row) const { return fileAmong(openRows, row); }
    // The file of this row that is the other of two open songs. Empty when none is.
    std::filesystem::path otherFileIn(const Row& row) const { return fileAmong(otherRows, row); }
    WhichSong placeOfOther() const { return otherSong.place; }
    // In Version mode, an older version can be the open song. Then the newest one can still be opened.
    bool canOpen(const Row&) const;
    // The other of two open songs keeps its file. The other versions of it can go.
    bool canDelete(const Row&) const;
    bool canOverwrite(const Row&) const;

    // Where a new song can go. Empty for the list of drives, and for a folder that is not read or cannot be.
    std::filesystem::path folderToSaveIn() const;
    bool showsFolderOfOpenSong() const { return !openFile.empty() && folder == openFile.parent_path(); }
    // The files of all songs in the folder of the open one, also while another folder is shown. Only in Version mode,
    // and only once that folder was read.
    std::vector<std::filesystem::path> songsBesideOpenOne() const;
    // Another file than the open one in the folder that is shown, by its name as a drive compares them. It is a row of
    // its own, also in Version mode, and not the entry that it belongs to.
    const Row* otherSongCalled(const juce::String& name) const;

    void choose(const std::filesystem::path&); // Empty for none.
    const Row* chosen() const;
    // Goes into a folder or a drive. A song opens as soon as its drive has answered, if nobody has gone on by then.
    void openChosen();
    void newFromChosen();
    void setDefaultChosen();
    void deleteChosen(); // Only a song, and never the open one.
    // The desk asks before it puts the open song into this file. The remark is about what is in there now.
    void overwrite(const Row& song, const juce::String& remark);

    // Where a song goes that is dropped on this row. Empty when it can go nowhere from there.
    std::filesystem::path folderBehind(const Row&) const;
    // The same folder stays in sight. The open song can be moved as well.
    void moveSong(const Row& song, const Row& onto);
    // The last one, until somebody goes on to something else.
    const std::optional<Moved>& moved() const { return lastMoved; }
    void forgetMoved() { lastMoved.reset(); }

    // For tests, which have to wait for it.
    bool isWorking() const
    {
        return isReading || isReadingHome || checking.isWaiting() || comparing.isWaiting() ||
               comparingFolder.isWaiting() || isMoving;
    }

private:
    // A song, right before it is opened or deleted.
    struct Checked {
        std::vector<std::filesystem::path> files; // Those that are there, with the links on the way followed.
        LeadsToOpenSong isOpen = LeadsToOpenSong::no; // One of them.
    };
    // A song and its new folder, right before the move.
    struct ToMove {
        std::vector<std::filesystem::path> files; // Those that are there.
        std::filesystem::path folder;             // With the links on the way followed, as in the files.
        DiskResult found = DiskResult::failed;
    };

    using Path = std::filesystem::path;
    struct RowsOfSong;

    static Path fileAmong(const std::vector<Path>& files, const Row&);
    Path homeFolder() const;
    void leave();
    void stopChecking();
    void showWaysOut(bool isChosenFolder = false);
    void read();
    void show(const FolderContents&);
    void makeRows();
    void showDrives(const Path& toChoose);
    enum class Reason { open, newFromFile, remove, overwrite };
    // It goes ahead for the song that is in view now, also when the other one is by then.
    using ThenDo = std::function<void(const std::vector<juce::File>&, WhichSong pressedIn)>;
    void check(const Row* song, ThenDo then, Reason);
    static Checked lookBefore(Disk&, const std::vector<Path>& files, const Path& open);
    static ToMove lookBeforeMove(Disk&, const std::vector<Path>& files, const Path& target, const Path& open,
                                 bool mayMakeUsual);
    void moveEnded(const std::optional<SaveProblem>& whyNot);
    void severalMoved(const SeveralFilesEnd&);
    void followMove();
    void lookBesideOpenSong();
    void noteBesideOpenSong(const Path& itsFolder, const std::vector<FolderContents::SongHere>&);
    void chooseOpenSong();
    RowsOfSong rowsLeadingTo(const std::vector<Path>& files, const std::vector<Path>& markedBefore) const;
    void findOpenSongs();
    void markOpenSong(std::vector<Path> rows);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    SongDesk& desk;
    const BrowsedDisk disk;

    Path folder; // Empty in the list of drives.
    Path parent; // Empty when only the list of drives is above it.
    bool showsDrives = false;
    bool isLost = false; // Somebody has typed a path to nowhere.
    bool isReading = false;
    bool isRead = false; // Since somebody has come here.
    juce::String trouble;
    // The way up, and from the usual folder for songs to the chosen one and back. None in the list of drives.
    std::vector<Row> waysOut;
    std::vector<Row> inFolder; // One for each folder and each file, also in Version mode.
    std::vector<Row> all;      // The ways out come first here, too.
    bool isGrouped = false;
    Path chosenPath; // Of a row, or of a version in it.
    bool followsOpenSong = false; // After Cancel, until somebody chooses another row.
    Path openFile; // Of the open song. Empty when it has none.
    struct SongsIn {
        Path folder;
        std::vector<Path> files;
    };
    SongsIn besideOpen; // The folder of the open song, when it was read.
    bool isReadingHome = false;
    std::vector<Path> openRows; // Of the same song. Links can lead to it as well.
    OpenElsewhere otherSong;
    std::vector<Path> otherRows;
    Path chosenFolder;          // For songs, in Settings. Empty while there is none, or while it is gone.
    int visited = 0;
    int filesChanged;
    int songsOpened;
    WhichSong inView;           // The song that all of this is about.
    bool keepsChecking = false; // While the other song comes into view.
    bool isMoving = false;
    Path movesTo; // This folder, while it is.
    Moved nowMoving;
    std::optional<Moved> lastMoved;

    DriveWait forFolder, forSong, forMove;
    FolderReader reader, homeReader;
    LatestAnswer checking, comparing, comparingFolder, lookingToMove;
    const std::shared_ptr<int> life = std::make_shared<int>(); // For the desk, which can answer when this is gone.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongBrowser)
};

} // namespace iconsequence
