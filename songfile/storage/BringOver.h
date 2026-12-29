#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace iconsequence {

/// What the app does with songs, sounds and presets that have been here before and are not here now.
enum class Known {
    staysAway, ///< Somebody has deleted or changed them.
    comesBack  ///< They were lost. What somebody has deleted is not in the other folder any more.
};

struct NotBrought {
    /// Where it still is. This can also be a folder that cannot be read. If an earlier start has begun on another
    /// account or computer, it begins with {Documents} or {User}, and that is all this account can say.
    std::filesystem::path file;
    DiskResult why;
    /// A file or folder here that cannot be read, if that is the reason. The song could be the same as one in it, and
    /// nothing comes twice.
    std::filesystem::path because;
    std::optional<Checksum> content = {}; ///< Of the song, if somebody could read it.
};

/// What the app should do about the songs, sounds and presets in another home folder.
struct SongsElsewhere {
    enum class Next {
        nothing,
        ask,     ///< "2 songs in … are not here. Bring them over?" If nobody answers now, call remember().
        bring,   ///< Without asking: a new copy without anything in Songs, and nobody ever said No, or an earlier
                 ///< start has not finished.
        remember ///< Call remember(). No song can come now, but the app has something to note.
    };
    Next next = Next::nothing;
    HomeOfSongs from; ///< Where an earlier start has not finished, this is still the folder of that one.
    std::vector<std::string> files; ///< Names in that folder. Their endings tell songs from sounds.
    /// The same with their contents, and what cannot be read. This is for bring() and leaveThere().
    FolderNote::Unfinished asked = {};
    /// Nobody can say whether these are here. Say so, whatever comes next. One with the reason missing could never be
    /// read and is gone now. The app hears of it only until it has done what comes next.
    std::vector<NotBrought> notReadable;
    /// Folders about which somebody has said No while they were away, or while their notes could not be read. A song
    /// that was deleted in one of them can be among files if that one was used after this one. Say so in the question.
    std::vector<std::filesystem::path> givenUpUnread;
    /// Here is no song yet, and nobody has ever said No. The files can come without asking if nothing else is against
    /// that.
    bool isForNewCopy = false;
    /// Nothing is left to do for this folder. What it knew is noted here, or somebody has said No about it before
    /// anybody could read that. Only then look into an older one, also at a later start. Otherwise a song that somebody
    /// deleted in this folder could come from the older one without a word.
    bool isSettled = false;

    /// Of files and notReadable, as far as somebody could read them.
    std::set<Checksum> contents() const;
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
    std::set<Checksum> contents; ///< Of everything that was to come, also at earlier starts. Only if it is complete.
    /// Songs are left there about which nobody was asked. Look again, and that also finds what is missing.
    bool othersAreThere = false;
    bool anotherIsAtIt = false; ///< Another running copy of the app is bringing songs over just now.
    /// Why nothing more could come, if it was not a single file. When nothing is missing, it is why the app could not
    /// note that. Until the next start has done so, a song that somebody deletes here can come again.
    std::optional<DiskResult> stoppedBy;
};

struct LeftThere {
    /// Say once where they are, so that Open other can find them.
    std::vector<std::filesystem::path> files;
    /// Why the app could not note the answer. Say so and try again before the app closes. Until that has worked, the
    /// next start knows nothing of it. Then it asks again, or it even brings the songs if it does not have to ask: into
    /// a new copy, or when somebody had agreed to that before.
    std::optional<DiskResult> notNoted;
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

    /// Reads all songs and sounds in both folders and changes nothing. When it must ask, nothing comes without that
    /// but what somebody has agreed to at an earlier start.
    SongsElsewhere lookAt(const HomeOfSongs& from, bool mustAsk, Known known = Known::staysAway);

    /// Brings what lookAt() has found, and nothing else. Look again in any case: if a song was saved or changed since
    /// then, or a new file cannot be read, the app has to ask about that.
    ///
    /// If an earlier start has not finished, this only goes on with that one, also when it was another folder. When
    /// that folder has another path now, look at the new one, and the app knows it by its mark.
    BroughtOver bring(const SongsElsewhere& found, Known known = Known::staysAway);

    /// The same with everything that is there at this moment. This is for a folder in which only the app itself writes.
    BroughtOver bringAll(const HomeOfSongs& from, Known known = Known::staysAway);

    /// Only notes what is missing and what must not come again, so that the app still knows it when that folder is
    /// gone. If one of the songs can be read by now, the next start asks.
    void remember(const HomeOfSongs& from);
    /// The same when only songs are left there that nobody can read. remember() begins a list with them, and then every
    /// other folder waits for that one. This only notes what must not come again. False when that did not work.
    bool rememberWithoutUnread(const HomeOfSongs& from);

    /// The person does not want them, or they cannot come any more. The app does not ask for them again, and neither
    /// does a later release that brings songs from this one. If their folder is away now, the same songs from another
    /// one are still offered.
    ///
    /// This is only about files and notReadable, so take out what the question did not show. Look again afterwards, and
    /// the app asks about the rest, such as a song that was saved while the question was open.
    LeftThere leaveThere(const SongsElsewhere& found);

private:
    BroughtOver work(const HomeOfSongs& from, bool isAgreed, Known known, std::optional<FolderNote::Unfinished> asked,
                     bool leavesUnread = false);

    Disk& disk;
    const HomeOfSongs to;
    const UserFolders user;
    const GoOn goOn;
};

} // namespace iconsequence
