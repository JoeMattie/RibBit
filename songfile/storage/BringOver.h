#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence {

struct NotBrought {
    /// Where it still is. This can also be a folder that cannot be read. If an earlier start has begun on another
    /// account or computer, it begins with {Documents} or {User}, and that is all this account can say.
    std::filesystem::path file;
    DiskResult why;
    /// A file or folder here that cannot be read, if that is the reason. The song could be the same as one in it, and
    /// nothing comes twice.
    std::filesystem::path because;
};

/// What the app should do about the songs and sounds in another home folder.
struct SongsElsewhere {
    enum class Next {
        nothing,
        ask,     ///< "2 songs in … are not here. Bring them over?"
        bring,   ///< Without asking: this is a new copy of the app, or an earlier start has not finished.
        remember ///< Call remember(). No song can come now, but the app has something to note.
    };
    Next next = Next::nothing;
    HomeOfSongs from; ///< Where an earlier start has not finished, this is still the folder of that one.
    std::vector<std::string> files; ///< Names in that folder. Their endings tell songs from sounds.
    std::vector<NotBrought> notReadable; ///< Nobody can say whether these are here. Say so, whatever comes next.
};

struct BroughtOver {
    std::filesystem::path from;
    std::size_t files = 0; ///< How many have come this time.
    /// Both stay when another file has the name. Say so. This also has those from earlier starts that did not finish.
    std::vector<NewName> newNames;
    /// Say how many and where they are. This is only empty when everything is here, when somebody closes the app, and
    /// when nobody could look, for which stoppedBy has the reason.
    std::vector<NotBrought> missing;
    bool isComplete = false; ///< Everything that was to come is here, and noted. If not, the next start goes on.
    bool anotherIsAtIt = false; ///< Another running copy of the app is bringing songs over just now.
    /// Why nothing more could come, if it was not a single file. When nothing is missing, it is why the app could not
    /// note that. Until the next start has done so, a song that somebody deletes here can come again.
    std::optional<DiskResult> stoppedBy;
};

/// Brings songs and sounds from the home folder of one copy of the app into that of another, such as from the last
/// release into a new one. This is "Bringing songs over" in docs/spec/saving-and-export.md.
///
/// Nothing changes in the folder that they come from, and in the other one nothing is replaced. The app may stop at any
/// moment. Use it on another thread than the screen's, and only after findLeftBehind(): a file that an earlier save put
/// aside must have its name again before.
class BringOver {
public:
    /// The private folder of this user has a lock, so that only one copy of the app copies. When goOn says no, it is
    /// the same as if the app had been stopped.
    BringOver(Disk& disk, HomeOfSongs to, UserFolders user, GoOn goOn = {});

    /// Reads all songs and sounds in both folders and changes nothing.
    SongsElsewhere lookAt(const HomeOfSongs& from, bool isOnRemovableDrive);

    /// If an earlier start has not finished, this only goes on with that one, also when it was another folder. Then
    /// look again. When that folder has another path now, give the new one, and the app knows it by its mark.
    BroughtOver bring(const HomeOfSongs& from);

    /// Only notes what is missing and what must not come again, so that the app still knows it when that folder is
    /// gone. If one of the songs can be read by now, the next start asks.
    void remember(const HomeOfSongs& from);

    /// The person does not want them, or they cannot come any more. The app does not ask for them again. They stay
    /// where they are: say once where that is, so that Open other can find them. If their folder is away now, the same
    /// songs from another one are still offered.
    std::vector<std::filesystem::path> leaveThere(const HomeOfSongs& from);

private:
    BroughtOver work(const HomeOfSongs& from, bool isAgreed);

    Disk& disk;
    const HomeOfSongs to;
    const UserFolders user;
    const GoOn goOn;
};

} // namespace iconsequence
