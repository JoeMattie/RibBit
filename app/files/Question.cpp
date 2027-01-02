#include "Question.h"
#include "ExportChoices.h"
#include "Paths.h"
#include "export/midi/MidiFile.h"
#include "songfile/format/FileKind.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderNames.h"
#include "songfile/storage/SafeSave.h"

namespace iconsequence::questions {

namespace {
const auto recycleBin =
#if JUCE_WINDOWS
    "Recycle Bin";
#else
    "Trash";
#endif

// The title of a recovered song is empty when the app cannot read what was written down with the copy.
juce::String quotedOrTheSong(const juce::String& title)
{
    return title.trim().isEmpty() ? juce::String{"The song"} : quoted(title);
}

juce::String nameOf(const std::filesystem::path& path)
{
    return fileOf(path).getFileName();
}

// A path from a note can have names in it that nobody can read.
juce::String placeOf(const std::filesystem::path& folder)
{
    const auto [readable, isOfOtherAccount, isCut] = readablePartOf(folder);
    const auto path =
        isOfOtherAccount ? toText(textOf(readable)).replaceCharacter('\\', '/') : fileOf(readable).getFullPathName();
    const auto place = !isCut           ? path
                       : path.isEmpty() ? juce::String{"a folder that cannot be listed"}
                                        : "a folder in " + path + " that cannot be listed";
    return place + (isOfOtherAccount ? " of another user or computer" : "");
}

juce::StringArray namesOf(const std::vector<std::filesystem::path>& paths)
{
    juce::StringArray names;
    for (const auto& path : paths)
        names.add(placeOf(path));
    return names;
}

// For a song, the storage offers another folder. Nobody can choose one for an own sound, so this says what helps there.
juce::String reasonForSound(const Error& error, const OwnWords& words = wordsForSounds)
{
    const auto reason = toText(error.message);
    const auto folder = "your " + juce::String{words.folderOnDisk} + " folder. ";
    if (reason.startsWith("Files cannot be saved safely on this drive."))
        return "Files cannot be saved safely on the drive with " + folder + words.inSongs;
    return reason.replace(toText(cannotSave(DiskResult::notAllowed).message), // It can come after other words.
                          "The app may not write in " + folder + "Make the folder writable again first.");
}

juce::String reasonFor(const std::filesystem::path& file, const Error& error)
{
    if (fileOf(file).hasFileExtension(toText(soundFile.ending)))
        return reasonForSound(error);
    if (fileOf(file).hasFileExtension(toText(effectFile.ending)))
        return reasonForSound(error, wordsForPresets);
    return toText(error.message);
}

juce::String dayAndTime(juce::Time time)
{
    return time.toString(true, true, false);
}

// What a person makes with the app, in the order in which a text names it.
struct KindInTexts {
    const FileKind& file;
    std::string_view folder; // In the home folder.
};
constexpr std::array<KindInTexts, 3> kindsInTexts{
    {{songFile, songsInHome}, {soundFile, soundsInHome}, {effectFile, effectsInHome}}};

// What has none of the endings counts as a song.
std::size_t kindOf(const std::string& name)
{
    for (std::size_t kind = 1; kind < kindsInTexts.size(); ++kind)
        if (toText(name).endsWithIgnoreCase(toText(kindsInTexts[kind].file.ending)))
            return kind;
    return 0;
}

juce::String nounFor(const std::string& name)
{
    return toText(kindsInTexts[kindOf(name)].file.noun);
}

// "Band/Tour" for "Songs/Band/Tour.rib".
juce::String shortNameOf(const std::string& nameInHome)
{
    const auto name = toText(nameInHome).upToLastOccurrenceOf(".", false, false);
    const auto isIn = [&](const KindInTexts& kind) { return name.startsWithIgnoreCase(toText(kind.folder) + "/"); };
    return std::ranges::any_of(kindsInTexts, isIn) ? name.fromFirstOccurrenceOf("/", false, false) : name;
}

juce::String lineFor(const std::string& nameInHome)
{
    return shortNameOf(nameInHome) + (kindOf(nameInHome) == 0 ? "" : " (" + nounFor(nameInHome) + ")");
}

// The folder inside the home folder that all of these are in, such as "Gigs". Empty when there is no such folder.
std::string commonFolderOf(const std::vector<std::string>& namesInHome)
{
    std::string common;
    for (const auto& name : namesInHome) {
        const auto folder = name.substr(0, name.find('/'));
        if (folder == name || (!common.empty() && folder != common))
            return {};
        common = folder;
    }
    return common;
}

// "songs, sounds and presets", with `last` as " and ".
juce::String listed(juce::StringArray words, const juce::String& last)
{
    const auto lastWord = words[words.size() - 1];
    words.remove(words.size() - 1);
    return words.isEmpty() ? lastWord : words.joinIntoString(", ") + last + lastWord;
}

// What a text calls songs, own sounds, presets or several of these, and the folders that they are in or go into.
class Kinds {
public:
    explicit Kinds(const std::vector<std::string>& names)
        : common(toText(commonFolderOf(names))),
          areInUsualFolders(std::ranges::all_of(names, [](const std::string& name) {
              return name.starts_with(std::string{kindsInTexts[kindOf(name)].folder} + "/");
          }))
    {
        for (const auto& name : names)
            ++numbers[kindOf(name)];
    }

    juce::String one() const { return listed(nouns(""), " or "); }
    juce::String all() const { return listed(nouns("s"), " and "); }
    juce::String count() const
    {
        return listed(wordsFor([this](std::size_t kind) {
                          const auto number = numbers[kind];
                          return juce::String{number} + " " + toText(kindsInTexts[kind].file.noun) +
                                 (number == 1 ? "" : "s");
                      }),
                      " and ");
    }
    juce::String pathIn(const AppFolders& folders) const
    {
        if (areInUsualFolders) {
            const std::array<juce::File, kindsInTexts.size()> usual{folders.songs, folders.sounds, folders.effects};
            const auto here = kindsHere();
            return (here.size() == 1 ? usual[here.front()] : folders.home).getFullPathName();
        }
        return (common.isEmpty() ? folders.home : folders.home.getChildFile(common)).getFullPathName();
    }
    // The folder that all of them were in.
    juce::File placeIn(const HomeOfSongs& home) const
    {
        return fileOf(common.isEmpty() ? home.folder : home.at(common.toStdString()));
    }
    // Where copies of them go.
    juce::String target(const AppFolders& folders) const
    {
        if (folders.home == folders.homeInDocuments)
            return "the folder " + pathIn(folders);
        if (areInUsualFolders)
            return "the folder" + end() + " " + folderNames() + " beside the app";
        return common.isEmpty() ? "the folder of the app" : "the folder " + quoted(common) + " beside the app";
    }

    // The same in the question about songs that are gone.
    juce::String shortTarget(const AppFolders& folders) const
    {
        if (folders.home == folders.homeInDocuments)
            return pathIn(folders);
        if (areInUsualFolders)
            return "the " + folderNames() + " folder" + end() + " beside the app";
        return target(folders);
    }

private:
    // Without any name it is about songs.
    std::vector<std::size_t> kindsHere() const
    {
        std::vector<std::size_t> here;
        for (std::size_t kind = 0; kind < numbers.size(); ++kind)
            if (numbers[kind] > 0)
                here.push_back(kind);
        return here.empty() ? std::vector<std::size_t>{0} : here;
    }
    template <typename WordFor>
    juce::StringArray wordsFor(WordFor wordFor) const
    {
        juce::StringArray words;
        for (const auto kind : kindsHere())
            words.add(wordFor(kind));
        return words;
    }
    juce::StringArray nouns(const char* ending) const
    {
        return wordsFor([&](std::size_t kind) { return toText(kindsInTexts[kind].file.noun) + ending; });
    }
    juce::String folderNames() const
    {
        return listed(wordsFor([](std::size_t kind) { return toText(kindsInTexts[kind].folder); }), " and ");
    }
    juce::String end() const { return kindsHere().size() == 1 ? "" : "s"; }

    std::array<std::size_t, kindsInTexts.size()> numbers{};
    juce::String common;
    bool areInUsualFolders;
};

// Such as "the sound “Bass”" or "3 songs and 1 sound".
juce::String oneOrCount(const std::vector<std::string>& names)
{
    if (names.size() != 1)
        return Kinds{names}.count();
    const auto& name = names.front();
    return (kindOf(name) == 0 ? "" : "the " + nounFor(name) + " ") + quoted(shortNameOf(name));
}

void addLines(juce::StringArray& all, const ReportLines& some)
{
    for (const auto& line : some.kept())
        all.add(toText(line));
    if (some.count() > some.kept().size())
        all.add("And " + juce::String(some.count() - some.kept().size()) + " more.");
}

Question message(const juce::String& title, const juce::String& text, const juce::StringArray& lines = {})
{
    return {.title = title, .text = text, .lines = lines, .answers = {{"OK"}}, .escape = 0};
}

Question haveNewNames(const std::vector<std::string>& arrivedNames, const BroughtOver& end, const AppFolders& folders,
                      bool fromPreviousVersion)
{
    const juce::String arrived = fromPreviousVersion ? "here" : "back";
    std::vector<std::string> names;
    juce::StringArray lines;
    const auto isTemplate = [&](const NewName& name) {
        return fromPreviousVersion && name.wanted == "Songs/_template.rib" && name.got.starts_with("Songs/_template");
    };
    for (const auto& name : end.newNames) {
        names.push_back(name.wanted);
        if (isTemplate(name))
            lines.add("Your old template file has been renamed to " +
                      toText(name.got).fromLastOccurrenceOf("/", false, false));
        else
            lines.add(lineFor(name.wanted) + " is now " + shortNameOf(name.got));
    }
    const auto folderOf = [](const std::string& name) { return toText(name).upToLastOccurrenceOf("/", true, false); };
    const auto isAboutFolder = [&](const NewName& name) { return folderOf(name.wanted) != folderOf(name.got); };
    const auto reason =
        (std::ranges::any_of(end.newNames, isAboutFolder) ? "Something else" : "Another " + Kinds{names}.one()) +
        " has the old name. ";
    const Kinds kinds{arrivedNames};
    auto all = arrivedNames;
    std::ranges::transform(end.newNames, std::back_inserter(all), &NewName::got);
    const auto place = " in the folder " + Kinds{all}.pathIn(folders) + ".";
    if (end.files == 1 && names.size() == 1 && isTemplate(end.newNames.front()))
        return message(lines[0], reason + "Both are" + place);
    if (end.files == 1 && names.size() == 1)
        return message(quoted(shortNameOf(names.front())) + " is " + arrived + " as " +
                           quoted(shortNameOf(end.newNames.front().got)) + ".",
                       reason + "Both are" + place);
    return message("The " + kinds.all() + " are " + arrived + ", and some have new names.",
                   reason + "All of them are" + place, lines);
}

juce::String nameIn(const HomeOfSongs& home, const std::filesystem::path& file)
{
    const auto name = juce::String{toText(textOf(file.lexically_relative(home.folder)))};
    return name.isEmpty() || name.startsWith("..") ? placeOf(file) : name.replaceCharacter('\\', '/');
}

// What a text calls songs, sounds and presets that did not come. Nobody knows what is in a folder that cannot be read.
struct NotOver {
    NotOver(const HomeOfSongs& from, const std::vector<std::filesystem::path>& files)
    {
        std::vector<std::string> names;
        for (const auto& file : files) {
            names.push_back(nameIn(from, file).toStdString());
            lines.add(isNamedLikeOurs(names.back()) ? lineFor(names.back()) : toText(names.back()));
        }
        const auto areFiles = std::ranges::all_of(names, isNamedLikeOurs);
        isOne = areFiles && names.size() == 1;
        const Kinds kinds{names};
        const auto what = isOne      ? "The " + kinds.one() + " " + quoted(shortNameOf(names.front()))
                          : areFiles ? kinds.count()
                                     : juce::String{"Some songs"};
        title = what + " could not be brought over.";
        if (isOne)
            lines.clear();
    }

    juce::String title;
    juce::StringArray lines; // Their names, if the title does not have them.
    bool isOne = false;
};

// Why a song did not come. When the app had to stop, it was about writing, and otherwise mostly about reading.
juce::String whyNotOver(const NotBrought& missing, std::optional<DiskResult> stoppedBy)
{
    if (!missing.because.empty())
        return "The app cannot read " + fileOf(missing.because).getFullPathName() +
               ". The same song could already be in there.";
    switch (stoppedBy.value_or(missing.why)) {
    case DiskResult::full:
        return toText(cannotSave(DiskResult::full).message);
    case DiskResult::notAllowed:
        return stoppedBy ? "The app may not write in its folder." : "The app may not read everything there.";
    case DiskResult::inUse:
        return "Another program is using a file.";
    case DiskResult::unreachable:
        return "Its drive may have been taken out.";
    default:
        return "A file could not be read or written.";
    }
}

// "track 3" or "tracks 1, 3 and 4", counted from 1 as on screen.
juce::String nameTracks(const std::vector<int>& tracks)
{
    juce::StringArray numbers;
    for (const auto track : tracks)
        numbers.add(juce::String{track + 1});
    const auto last = numbers.size() - 1;
    return last == 0 ? "track " + numbers[0]
                     : "tracks " + numbers.joinIntoString(", ", 0, last) + " and " + numbers[last];
}

juce::String formatDecibels(double value)
{
    const double normalized = value > -0.05 && value <= 0.0 ? 0.0 : value;
    return juce::String{normalized, 1};
}

juce::String loudnessLine(const std::optional<ExportLoudness>& loudness)
{
    if (!loudness || !loudness->samplePeakDbfs)
        return {};
    const juce::String integrated =
        loudness->integratedLufs ? formatDecibels(*loudness->integratedLufs) + " LUFS" : juce::String{"-- LUFS"};
    const juce::String peak = formatDecibels(*loudness->samplePeakDbfs) + " dBFS";
    return "Integrated loudness: " + integrated + ", Peak: " + peak + ".";
}

Question isInFolder(const juce::String& whatWasDone, const juce::File& file, const juce::String& more)
{
    const auto folder = file.getParentDirectory();
    return {.title = whatWasDone + quoted(file.getFileName()) + ".",
            .text = "It is in the folder " + quoted(folder.isRoot() ? folder.getFullPathName() : folder.getFileName()) +
                    "." + (more.isEmpty() ? more : "\n" + more),
            .lines = {},
            .answers = {{"OK"}, {"Show in folder"}},
            .escape = 0};
}
} // namespace

juce::String quoted(const juce::String& text)
{
    constexpr juce::juce_wchar opening = 0x201c, closing = 0x201d;
    return juce::String::charToString(opening) + text + juce::String::charToString(closing);
}

juce::String closingWaits()
{
    return "RibBit can only close after your answer.";
}

Question saveChanges(const juce::String& title)
{
    return {.title = "Save changes to " + quoted(title) + "?",
            .text = "If you don't save, what you changed since the last save is lost.",
            .lines = {},
            .answers = {{"Save"}, {"Don't save", true}, {"Cancel"}},
            .escape = 2};
}

Question switchTrackLockOn(int changedNotes)
{
    const auto count = juce::String{changedNotes} + (changedNotes == 1 ? " note." : " notes.");
    const auto changes = changedNotes == 0
                             ? juce::String{"No note in the song changes its instrument."}
                             : "The instruments that your notes have now will be lost. This changes " + count;
    return {.title = "Switch on Instrument Track Lock Mode?",
            .text = "Track 1 will play instrument 1, track 2 instrument 2, and so on up to 16. " + changes,
            .lines = {},
            .answers = {{"Switch on", changedNotes > 0}, {"Cancel"}},
            .escape = 1};
}

Question losesChangesByOpening(const juce::String& title, const juce::String& songToOpen)
{
    return {.title = "You are about to lose changes in " + quoted(title) + ".",
            .text = "Save them before opening " + quoted(songToOpen) + "?",
            .lines = {},
            .answers = {{"Save and open"}, {"Lose changes", true}, {"Cancel"}},
            .escape = 2};
}

Question copyStaysBehind()
{
    return {.title = "The recovery copy could not be deleted.",
            .text = "If you close the song anyway, the app may offer it again the next time it starts.",
            .lines = {},
            .answers = {{"Try again"}, {"Cancel"}, {"Close anyway", true}},
            .escape = 1};
}

Question fileChangedOnDisk(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " was changed somewhere else.",
            .text = "The file is not the one that you opened or saved here last. Save as keeps both. Replace throws "
                    "away what is in the file now.",
            .lines = {},
            .answers = {{"Save as"}, {"Replace", true}, {"Cancel"}},
            .escape = 2};
}

Question nameIsTaken(const juce::String& fileName)
{
    return {.title = "There already is a file called " + quoted(fileName) + ".",
            .text = "Replace throws away what is in that file now.",
            .lines = {},
            .answers = {{"Replace", true}, {"Other name"}, {"Cancel"}},
            .escape = 2};
}

Question fileIsReadOnly(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " is read-only.",
            .text = "The song cannot be saved over it. Save it under another name or in another place.",
            .lines = {},
            .answers = {{"Save as"}, {"Cancel"}},
            .escape = 1};
}

Question cannotSaveThere(const Error& error)
{
    return {.title = "Nothing was saved.",
            .text = toText(error.message),
            .lines = {},
            .answers = {{"Other place"}, {"Cancel"}},
            .escape = 1};
}

Question couldNotSave(const juce::String& fileName, const Error& error)
{
    return {.title = quoted(fileName) + " was not saved.",
            .text = toText(error.message),
            .lines = {},
            .answers = {{"Try again"}, {"Other place"}, {"Cancel"}},
            .escape = 2};
}

Question couldNotReplace(const juce::String& fileName)
{
    return {.title = "Nothing was saved.",
            .text = quoted(fileName) +
                    " cannot be replaced, because the app cannot read it. Another program may be using it. Close it "
                    "there and try again, or choose another name.",
            .lines = {},
            .answers = {{"Try again"}, {"Other name"}, {"Cancel"}},
            .escape = 2};
}

Question replaceWithRecovered(const juce::String& fileName)
{
    return {.title = "Replace " + quoted(fileName) + " with the recovered song?",
            .text = "The file can hold newer work than the recovered song, for example from another computer. Save as "
                    "keeps both. Replace throws away what is in the file now.",
            .lines = {},
            .answers = {{"Save as"}, {"Replace", true}, {"Cancel"}},
            .escape = 2};
}

juce::String savedElsewhere(const juce::File& song, bool isAppBesideItsSongs)
{
    return "Saved " + song.getFileName() + ", but not in the " +
           (isAppBesideItsSongs ? "Songs folder beside the app" : "app's Songs folder") + ". It is in " +
           placeOf(pathTo(song.getParentDirectory())) + ".";
}

Question savingLosesParts()
{
    return {.title = "Part of this song cannot be saved.",
            .text = "The song comes from a newer version and has parts that this version does not know. They will be "
                    "missing from the file you save. The original stays as it is.",
            .lines = {},
            .answers = {{"Save as"}, {"Cancel"}},
            .escape = 1};
}

Question nothingToExport(const Error& why)
{
    return message("There is nothing to export yet.", toText(why.message));
}

Question foldersAreGone(const std::vector<GoneFolder>& gone)
{
    juce::StringArray files, texts;
    for (const auto& each : gone) {
        files.add(each.files);
        texts.add(each.chosen.getFullPathName() + " cannot be reached. Until it is back, new " + each.files +
                  " go to the usual folder: " + each.usual.getFullPathName() + ".");
    }
    const auto last = files.size() - 1;
    const auto all = (last > 0 ? files.joinIntoString(", ", 0, last) + " and " : juce::String{}) + files[last];
    return {.title = last > 0 ? "The folders for your " + all + " are not there."
                              : "The folder for your " + all + " is not there.",
            .text = texts.joinIntoString("\n"),
            .lines = {},
            .answers = {{"Try again"}, {"OK"}},
            .escape = 1};
}

Question folderNotUsed(const juce::File& folder, const juce::String& why)
{
    return {.title = "This folder cannot be used.",
            .text = folder.getFullPathName() + "\n" + why + "\nNothing has changed.",
            .lines = {},
            .answers = {{"Other folder"}, {"Cancel"}},
            .escape = 1};
}

Question exportSong(const ExportOffer& offer)
{
    return {.title = "Export WAV, MP3 or MIDI",
            .text = {},
            .lines = {},
            .answers = {{"Export"}, {"Cancel"}},
            .escape = 1,
            .exportOffer = std::make_shared<ExportOffer>(offer)};
}

juce::String exporting(const juce::String& fileName)
{
    return "Exporting " + quoted(fileName);
}

juce::String leftOut(const LeftOutTracks& tracks)
{
    juce::StringArray parts;
    if (!tracks.muted.empty())
        parts.add(nameTracks(tracks.muted) + " (muted)");
    if (!tracks.throughSolo.empty())
        parts.add(nameTracks(tracks.throughSolo) + " (another track is on solo)");
    return parts.isEmpty() ? juce::String{} : "Left out: " + parts.joinIntoString(", ") + ".";
}

Question exported(const juce::File& file, const juce::String& leftOut, std::optional<ExportLoudness> loudness)
{
    juce::StringArray more{loudnessLine(loudness), leftOut};
    more.removeEmptyStrings();
    return isInFolder("Exported ", file, more.joinIntoString("\n"));
}

Question midiExported(const juce::File& file, const juce::String& leftOut, int tracksInFile)
{
    juce::StringArray more{leftOut};
    if (tracksInFile > midiChannelCount)
        more.add("It has " + juce::String(tracksInFile) + " tracks. FL Studio may join some of them.");
    more.removeEmptyStrings();
    return isInFolder("Exported ", file, more.joinIntoString("\n"));
}

Question pictureSaved(const juce::File& file)
{
    return isInFolder("Saved ", file, {});
}

Question exportStillRuns(const juce::String& fileName)
{
    return {.title = quoted(fileName) + " is still being exported.",
            .text = "If you close the app now, the export is cancelled and there is no new file.",
            .lines = {},
            .answers = {{"Keep exporting"}, {"Cancel export", true}},
            .escape = 0};
}

Question couldNotOpen(const juce::String& fileName, const Error& error, const juce::String& openSong)
{
    const auto stays = openSong.isEmpty() ? juce::String{"The song that was open"} : quoted(openSong);
    return message(quoted(fileName) + " was not opened.", toText(error.message) + "\n" + stays + " is still open.");
}

juce::String letterOf(WhichSong song)
{
    return song == WhichSong::a ? "X" : "Y";
}

juce::String isOpenIn(const juce::String& it, WhichSong place, bool isCertain)
{
    if (isCertain)
        return it + " is open in " + letterOf(place) + ".";
    return it + " may be the song that is open in " + letterOf(place) +
           ". RibBit cannot tell, because its drive does not answer.";
}

Question about(const juce::String& song, Question question)
{
    constexpr int longestInOneLine = 60; // The box cuts the end of a longer title, and there the place can be.
    if (!question.title.contains(quoted(song)) || question.title.length() > longestInOneLine)
        question.text = ("This is about " + quoted(song) + ".\n" + question.text).trim();
    return question;
}

Question alreadyOpen(const juce::String& fileName, WhichSong place, bool isCertain)
{
    const auto letter = letterOf(place);
    auto question = isCertain ? message(quoted(fileName) + " is already open in " + letter + ".",
                                        "A song cannot be open in both places. To go on with a copy of it, save it "
                                        "under another name in " + letter + " first.")
                              : message(quoted(fileName) + " was not opened.", isOpenIn("It", place, false));
    question.answers.push_back({"Show " + letter});
    return question;
}

Question driveDoesNotAnswer(const juce::String& fileName, WhichSong place)
{
    const auto letter = letterOf(place);
    return {.title = quoted(fileName) + " is not open yet.",
            .text = "Its drive does not answer, and " + letter + " waits for it. Do not open leaves " + letter +
                    " as it is, so you can go on.",
            .answers = {{"Keep waiting"}, {"Do not open"}}};
}

bool hasSomethingToSay(const ReadReport& report)
{
    return report.keepOriginalSong();
}

Question openedWithReport(const juce::String& fileName, const ReadReport& report)
{
    juce::StringArray lines;
    addLines(lines, report.newerParts);
    addLines(lines, report.repairs);
    addLines(lines, report.differentSounds);
    return message(quotedOrTheSong(fileName) + " is open, but not everything is as it was.",
                   toText(openingMessage(report, songFile)) +
                       "\nThe file stays as it is. Save will ask for a new name.",
                   lines);
}

Question openedFromUnsafeDrive(const juce::String& fileName)
{
    return message(quotedOrTheSong(fileName) + " is open, but it cannot be saved on this drive.",
                   "Files cannot be saved safely here. When you save, choose a folder on another drive. Then copy the "
                   "finished file back in Finder.");
}

Question deleteSong(const juce::String& fileName, bool hasSpareCopy)
{
    juce::String text = "You can get it back from there.";
    if (hasSpareCopy)
        text += "\nRibBit keeps a spare copy in the folder missing.";
    return {.title = "Move " + quoted(fileName) + " to the " + recycleBin + "?",
            .text = text,
            .lines = {},
            .answers = {{"Delete", true}, {"Cancel"}},
            .escape = 1};
}

Question couldNotDelete(const juce::String& fileName)
{
    return message(quoted(fileName) + " was not deleted.",
                   juce::String("The system did not move it to the ") + recycleBin + ". The file is still there.");
}

Question changedSinceAsked(const juce::String& fileName, bool isThere)
{
    const juce::String why = "It has changed since the app asked.";
    return message(quoted(fileName) + " was not deleted.", isThere ? why + " The file is still there." : why);
}

Question notDeleted(const juce::String& fileName, const Error& error)
{
    return message(quoted(fileName) + " was not deleted.", toText(error.message));
}

Question notMoved(const juce::String& fileName, const Error& error)
{
    return message(quoted(fileName) + " was not moved.", toText(error.message));
}

Question deleteVersions(const juce::String& title, const juce::StringArray& fileNames, bool hasSpareCopy)
{
    juce::String text = "You can get them back from there.";
    if (hasSpareCopy)
        text += "\nRibBit keeps spare copies in the folder missing.";
    const auto versions = juce::String{fileNames.size()} + " versions of " + quoted(title);
    return {.title = "Move " + versions + " to the " + recycleBin + "?",
            .text = text,
            .lines = fileNames,
            .answers = {{"Delete", true}, {"Cancel"}},
            .escape = 1};
}

juce::String inRecycleBin()
{
    return juce::String{"in the "} + recycleBin;
}

Question versionsStayed(const SeveralFilesEnd& end, const juce::String& where, bool canTryAgain)
{
    const auto done = end.done.size();
    const auto all = juce::String{done + end.stayed.size()} + " versions are " + where + ".";
    const auto some = done == 0 ? juce::String{"None"} : juce::String{done};
    auto question = message(some + " of " + all, "The rest stays as it was:");
    for (const auto& file : end.stayed)
        question.lines.add(nameOf(file.step.file) + ": " + toText(file.why.error.message));
    if (canTryAgain) {
        question.answers = {{"Try again"}, {"OK"}};
        question.escape = 1;
    }
    return question;
}

Question notDeletedWithoutFolder(const juce::String& name)
{
    return message(quoted(name) + " was not deleted.", "Its folder or drive is not there any more.");
}

Question versionsNotRenamed(const FileThatStays& inTheWay)
{
    const auto& [file, newFile] = inTheWay.step;
    return message("No version was renamed.", quoted(nameOf(file)) + " cannot be called " + quoted(nameOf(newFile)) +
                                                  ". " + toText(inTheWay.why.error.message));
}

Question versionsAreThere(const juce::String& title)
{
    return message(quoted(title) + " was not renamed.", "The folder already has versions with the new title.");
}

Question notRenamedHere(const juce::String& title, bool hasVersions, const juce::String& why)
{
    return message(hasVersions ? juce::String{"No version was renamed."} : quoted(title) + " was not renamed.", why);
}

Question nextVersionTooLong(const juce::String& title)
{
    return message("No new version was saved.", "It would be called " + quoted(title) +
                                                    ", and that is too long. Give the song a shorter title first.");
}

Question songIsGone(const juce::String& fileName)
{
    return message(quoted(fileName) + " is not there any more.",
                   "It may have been moved, renamed or deleted, or its drive is not connected.");
}

Question recoverSong(const LeftCopy& copy)
{
    const auto title = toText(copy.title).trim();
    const auto made = copy.secondsSince1970 == 0
                          ? juce::String{"There is a copy, but it is not known from when."}
                          : "There is a copy from " + dayAndTime(juce::Time{copy.secondsSince1970 * 1000}) + ".";
    juce::String file;
    if (copy.original.empty() && copy.originalUnknown)
        file = "It is not known where it was saved. Save will ask for a new name.";
    else if (copy.original.empty()) // It never had a file, or the app does not know which one is its own by now.
        file = "The app does not know of a file with this song. Save will ask for a name.";
    else if (copy.originalSaved)
        file = "Its file " + quoted(nameOf(copy.original)) + " was saved on " +
               dayAndTime(timeOf(*copy.originalSaved)) + ".";
    else
        file = "It is not known when its file " + quoted(nameOf(copy.original)) + " was last saved. It may be gone.";
    if (copy.openAs == WhichSong::b)
        file += "\nIt comes back in Y.";
    return {.title = title.isEmpty() ? juce::String{"Recover an unsaved song?"} : "Recover " + quoted(title) + "?",
            .text = "The app stopped before this song was saved. " + made + "\n" + file,
            .lines = {},
            .answers = {{"Recover"}, {"Delete", true}, {"Later"}},
            .escape = 2};
}

Question couldNotRecover(const juce::String& title, const Error& error)
{
    return message(quotedOrTheSong(title) + " could not be recovered.",
                   toText(error.message) + "\nThe copy is kept, and the app offers it again next time.");
}

Question cameBackWithoutFile(const juce::String& song, const juce::String& whyNot)
{
    return message(quoted(song) + " came back without its file.",
                   whyNot + "\nSave will ask for a new name, and that file stays as it is.");
}

Question copyNotDeleted()
{
    return {.title = "The recovery copy could not be deleted.",
            .text = "If it stays, the app asks about it again next time.",
            .lines = {},
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question bringBackSongs(const SongsToBringBack& found, const AppFolders& folders)
{
    juce::StringArray lines;
    for (const auto& song : found.songs)
        lines.add(lineFor(song.name) + (song.changed ? ", " + dayAndTime(timeOf(*song.changed)) : juce::String{}));
    const auto names = found.names();
    const Kinds kinds{names};
    const auto isOne = names.size() == 1;

    const auto gone = (isOne ? "This " + kinds.one() + " is" : "These " + kinds.all() + " are") + " no longer in " +
                      kinds.placeIn(found.lost.home).getFullPathName() + ".";
    const auto date = found.songs.front().changed;
    const auto made = !isOne ? juce::String{"The app has a copy of each one."}
                      : date ? "The app has a copy from " + dayAndTime(timeOf(*date)) + "."
                             : juce::String{"The app has a copy, but it is not known from when."};
    return {.title = "Bring back " + oneOrCount(names) + "?",
            .text = gone + "\n" + made + "\nBring back puts the " + (isOne ? "copy" : "copies") + " into " +
                    kinds.shortTarget(folders) + " and replaces no other " + kinds.one() + ".",
            .lines = isOne ? juce::StringArray{} : lines,
            .answers = {{"Bring back"},
                        {isOne ? "Delete the copy" : "Delete the copies", true, "Really delete?"},
                        {"Later"}},
            .escape = 2};
}

juce::String areBack(const SongsToBringBack& found)
{
    return "Brought back " + Kinds{found.names()}.count() + ".";
}

Question noRoomForCopies()
{
    static_assert(SpareCopies::usualLimit == 100'000'000);
    return {.title = "No room for more spare copies",
            .text = "The spare copies of your songs take up 100 MB. The app makes no new ones until there is room. "
                    "Your songs are saved as usual.",
            .answers = {{"OK"}}};
}

Question copiesNotDeleted(const SongsToBringBack& found, DiskResult why)
{
    const auto isOne = found.songs.size() == 1;
    auto reason = juce::String{"A file could not be changed or deleted."};
    if (why == DiskResult::full)
        reason = toText(cannotSave(why).message);
    else if (why == DiskResult::inUse)
        reason = juce::String{"Another program is using "} + (isOne ? "it" : "them") + " right now.";
    return {.title = isOne ? "The copy could not be deleted." : "The copies could not be deleted.",
            .text = reason + "\nThe app asks again later.",
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question songsAreBack(const SongsToBringBack& found, const BroughtOver& end, const AppFolders& folders)
{
    return haveNewNames(found.names(), end, folders, false);
}

Question songsNotBack(const BroughtOver& end)
{
    std::vector<std::string> names;
    juce::StringArray lines;
    for (const auto& missing : end.missing) {
        names.push_back(textOf(missing.file.filename()));
        lines.add(lineFor(names.back()));
    }
    const auto isOne = names.size() == 1;
    auto reason = juce::String{"A file could not be read or written."};
    if (const auto why = end.stoppedBy.value_or(end.missing.front().why); why == DiskResult::full)
        reason = toText(cannotSave(why).message);
    else if (why == DiskResult::notAllowed)
        reason = "The app may not write in its folder.";
    return {.title =
                (isOne ? quoted(shortNameOf(names.front())) : Kinds{names}.count()) + " could not be brought back.",
            .text = reason + (isOne ? "\nThe copy is kept" : "\nThe copies are kept") +
                    ", and the app tries again next time.",
            .lines = isOne ? juce::StringArray{} : lines,
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question bringOverSongs(const SongsElsewhere& found, const AppFolders& folders)
{
    const Kinds kinds{found.files};
    const auto isOne = found.files.size() == 1;
    juce::StringArray lines;
    for (const auto& name : found.files)
        lines.add(lineFor(name));
    const auto from = placeOf(found.from.folder);
    const auto these = isOne ? "This " + kinds.one() + " is" : "These " + kinds.all() + " are";
    auto text = these + " in " + from + " and not here.\n" + (isOne ? "A copy goes" : "Copies go") + " into " +
                kinds.target(folders) + ". No other " + kinds.one() +
                " is replaced, and the old folder stays as it is.";
    if (!found.givenUpUnread.empty())
        text += "\nThe app cannot look into " + namesOf(found.givenUpUnread).joinIntoString(" and ") + ", so " +
                (isOne ? "this can be a " + kinds.one() + " that you deleted there."
                       : kinds.all() + " that you deleted there can be among these.");
    return {.title = "Bring over " + oneOrCount(found.files) + "?",
            .text = text,
            .lines = isOne ? juce::StringArray{} : lines,
            .answers = {{"Bring over"}, {isOne ? "Leave it there" : "Leave them there"}, {"Later"}},
            .escape = 2};
}

juce::String areOver(size_t files, const SongsElsewhere& found)
{
    const auto count = Kinds{found.files}.count();
    return "Brought over " + (files == found.files.size() ? count : juce::String{files} + " of " + count) + ".";
}

Question songsAreOver(const SongsElsewhere& found, const BroughtOver& end, const AppFolders& folders)
{
    if (!end.newNames.empty())
        return haveNewNames(found.files, end, folders, true);
    return message(areOver(end.files, found), "They come from " + placeOf(found.from.folder) +
                                                  ", where the last copy of the app kept them. Now they are in " +
                                                  Kinds{found.files}.target(folders) +
                                                  ".\nThe old folder stays as it is.");
}

Question songsNotOver(const HomeOfSongs& from, const std::vector<NotBrought>& missing,
                      std::optional<DiskResult> stoppedBy)
{
    const auto isAllOfIt = [&](const NotBrought& each) { return each.file == from.folder; };
    const auto folder = placeOf(from.folder);
    const std::vector<Question::Answer> answers{{"Try again"}, {"Leave them there"}, {"Later"}};
    if (std::ranges::any_of(missing, isAllOfIt))
        return {.title = "A folder with songs cannot be read.",
                .text = "The app kept songs in " + folder + ". " + whyNotOver(missing.front(), stoppedBy) +
                        "\nSo the app cannot tell whether a song is missing here.",
                .lines = {},
                .answers = answers,
                .escape = 2};
    std::vector<std::filesystem::path> files;
    for (const auto& each : missing)
        files.push_back(each.file);
    const NotOver songs{from, files};
    return {.title = songs.title,
            .text = whyNotOver(missing.front(), stoppedBy) + "\n" + (songs.isOne ? "It stays" : "They stay") + " in " +
                    folder + ", and the app tries again next time.",
            .lines = songs.lines,
            .answers = answers,
            .escape = 2};
}

Question listNotRead(const NotBrought& list)
{
    return {.title = "The app cannot read one of its own lists.",
            .text = "It says where your songs were and which ones you deleted. " + whyNotOver(list, {}) +
                    "\nSo the app cannot tell whether a song is missing here.",
            .lines = {},
            .answers = {{"Try again"}, {"Later"}},
            .escape = 1};
}

Question songsStayThere(const HomeOfSongs& from)
{
    return message("The songs stay where they are.",
                   "They are in " + placeOf(from.folder) +
                       ". To open one of them there, go to that folder in the Song window.");
}

Question answerNotNoted(DiskResult why)
{
    const auto reason =
        why == DiskResult::full ? toText(cannotSave(why).message) : juce::String{"Its folder takes no files just now."};
    return message("The app could not note your answer.",
                   reason + "\nIt tries again until it closes. If that does not work, it asks again next time.");
}

Question songsWereNeverRead(const GoneUnread& gone)
{
    const NotOver songs{gone.from, gone.files};
    const auto folder = placeOf(gone.from.folder);
    return message(songs.title,
                   songs.isOne
                       ? "It was in " + folder + ". The app could not read it at an earlier start, and now it " +
                             "is not there any more."
                       : "They were in " + folder + ". The app could not read them at an earlier start, and " +
                             "now they are not there any more.",
                   songs.lines);
}

Question startedInsideZip(const AppFolders& folders)
{
    auto text = "So your songs are saved in " + folders.home.getFullPathName() +
                ".\nTo keep them beside the app, close it, right-click the zip, choose Extract All and start the app " +
                "from the new folder. It brings these songs along.";
    if (folders.found.leavesSongs)
        text += "\nThe songs in the zip are not in the list until then.";
    return message("The app was started inside its zip.", text);
}

// Windows can use another account for this, with Documents of its own.
Question startedAsAdministrator(const AppFolders& folders)
{
    return message("The app was started as administrator.",
                   "So new songs are saved in " + folders.homeInDocuments.getFullPathName() +
                       ". The next usual start may not find them there.\nClose the app and start it as usual, " +
                       "without Run as administrator.");
}

Question songsAreInDocuments(WhyDocuments why, const AppFolders& folders)
{
    const auto because = [&](const juce::String& title, const juce::String& help) {
        return message(title, "So your songs are saved in " + folders.home.getFullPathName() +
                                  " and not beside the app.\n" + help);
    };
    switch (why) {
    case WhyDocuments::notOnWindows:
    case WhyDocuments::insideZip:
    case WhyDocuments::asAdministrator:
        break;
    case WhyDocuments::maybeInsideZip:
        return because("The app cannot tell whether it was started inside its zip.",
                       "Windows does not say which folder is the one for temporary files.");
    case WhyDocuments::withoutItsFiles:
        return because("The other files from the zip are not beside the app.",
                       "To keep songs beside it, unpack the whole zip and start the app from the new folder.");
    case WhyDocuments::amongPrograms:
        return because("The app is in a folder for programs.",
                       "Usually nobody can save files there. To keep songs beside the app, close it, move its folder "
                       "to another place, such as your Music folder, and start it there.");
    case WhyDocuments::pathTooLong:
        return because("The folder of the app has a very long path.",
                       "It leaves no room for the names of songs. To keep them beside the app, close it, move its "
                       "folder to a place with a shorter path, and start it there.");
    case WhyDocuments::cannotWrite:
        return because("The app cannot write in its own folder.", "The folder or its drive may be protected.");
    }
    return because("The songs are not beside the app.", {});
}

Question cannotWriteBesideTheApp(const AppFolders& folders)
{
    return message("The app cannot write in its own folder.",
                   "It shows the songs that are there, but new ones are saved in " +
                       folders.homeInDocuments.getFullPathName() + ".\nThe folder or its drive may be protected.");
}

Question trouble(const KeeperTrouble& trouble)
{
    const auto fileName = quoted(nameOf(trouble.save.file));
    const auto reason = reasonFor(trouble.save.file, trouble.error);
    const auto files = namesOf(trouble.save.leftThere);
    switch (trouble.kind) {
    case KeeperTrouble::Kind::noCopies:
        return message("Recovery copies cannot be written.",
                       reason + "\nIf the app stops now, unsaved work is lost. Save your song often.");
    case KeeperTrouble::Kind::saveNotFinished:
        return {.title = "Saving " + fileName + " is not finished.",
                .text =
                    reason + "\nNothing was deleted, and the app keeps trying. Give up leaves every file where it is.",
                .lines = files,
                .answers = {{"Keep trying"}, {"Give up", true}},
                .escape = 0};
    case KeeperTrouble::Kind::filesLeft:
        return filesLeft(trouble.save);
    case KeeperTrouble::Kind::workNotReadable:
        return message("Something from last time could not be read.", reason, files);
    }
    return message("Something went wrong with a file.", reason);
}

Question keptOldSong(const SaveEnd& end)
{
    if (end.oldSongReason == OldSongReason::beforeTrackLock)
        // Also true after Save as over another song, which the mode has not touched.
        return message(quoted(nameOf(end.file)) + " is saved, and the old song is kept.",
                       "Instrument Track Lock Mode changes the instruments of notes. The song that was in this file "
                       "before is beside it as " +
                           quoted(nameOf(end.oldSong)) + ", with the instruments that its notes had.");
    return message(quoted(nameOf(end.file)) + " has " + juce::String{trackCount} + " tracks now.",
                   "Older versions of RibBit cannot open it any more. The song as it was, with 8 tracks, is beside it "
                   "as " +
                       quoted(nameOf(end.oldSong)) + ".");
}

Question filesLeft(const SaveEnd& end)
{
    juce::StringArray text{reasonFor(end.file, end.error), // Empty when the save itself worked.
                           "The app did not delete them, because it cannot tell that nobody needs them."};
    text.removeEmptyStrings();
    return message("Files from saving " + quoted(nameOf(end.file)) + " are still there.", text.joinIntoString("\n"),
                   namesOf(end.leftThere));
}

Question saveEndedLater(const SaveEnd& end)
{
    const auto fileName = quoted(nameOf(end.file));
    return end.saved ? message(fileName + " is saved now.", "Saving it was not finished before. It worked in the end.")
                     : message(fileName + " was not saved in the end.", reasonFor(end.file, end.error));
}

Question soundsNotRead(const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("Your own " + noun + "s are not in the list.", toText(error.message));
}

Question soundsNotOpened(const juce::StringArray& filesAndReasons, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("Some of your own " + noun + "s could not be opened.",
                   "The files stay as they are. The app mentions them again only if they work in between.",
                   filesAndReasons);
}

Question soundNotSaved(const juce::String& name, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The " + noun + " " + quoted(name) + " was not saved as a file.",
                   reasonForSound(error, words) + "\nThe " + noun +
                       " stays in the list until the app closes. Save it once more to try again.");
}

Question soundNotSavedOver(const juce::String& name, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The " + noun + " " + quoted(name) + " was not saved as a file.",
                   reasonForSound(error, words) + "\nThe " + juce::String{words.user} +
                       " keeps your change. Press Save to try again.");
}

Question soundGotOtherName(const juce::String& name, const juce::String& newName, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The new " + noun + " is called " + quoted(newName) + ".",
                   "You already have a " + noun + " called " + quoted(name) + ", and it was not replaced.");
}

Question overwriteSong(const juce::String& other, const juce::String& openSong, const juce::String& remark)
{
    // The title has only one line, which cuts a long name. So the text says again which song is lost.
    return {.title = "Replace " + quoted(other) + " with your song " + quoted(openSong) + "?",
            .text = ("The old " + quoted(other) + " is lost then.\n" + remark).trim(),
            .lines = {},
            .answers = {{"Overwrite", true}, {"Cancel"}},
            .escape = 1};
}

Question songNotRenamed(const juce::String& title, const Error& error)
{
    return message(quoted(title) + " was not renamed.", "Your song is saved under its old name. " + toText(error.message));
}

Question soundNotRenamed(const OwnPresetId& id, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The " + noun + " " + nameWithFolder(id, words) + " was not renamed.", reasonForSound(error, words));
}

Question folderNotMade(const juce::String& name, const Error& error)
{
    return message("The folder " + quoted(name) + " was not made.", toText(error.message));
}

Question soundNotMoved(const OwnPresetId& id, const std::string& folder, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The " + noun + " " + nameWithFolder(id, words) + " was not moved to " +
                       shownFolderName(folder, words) + ".",
                   reasonForSound(error, words));
}

Question folderNotRenamed(const juce::String& name, const Error& error)
{
    return message("The folder " + quoted(name) + " was not renamed.", toText(error.message));
}

Question folderNotDeleted(const juce::String& name, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The folder " + quoted(name) + " was not deleted.",
                   toText(error.message) + "\nThe " + noun + "s in it that RibBit can read are deleted.");
}

Question soundsStay(const juce::String& folder, const juce::StringArray& names, const Error& error,
                    const OwnWords& words)
{
    const juce::String noun{words.noun};
    const auto count = names.size() == 1 ? "One " + noun : juce::String{names.size()} + " " + noun + "s";
    return message(count + " of " + quoted(folder) + (names.size() == 1 ? " stays" : " stay") + " in there.",
                   reasonForSound(error, words), names);
}

Question soundNotDeleted(const OwnPresetId& id, const Error& error, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message("The " + noun + " " + nameWithFolder(id, words) + " was not deleted.", toText(error.message));
}

Question oldSoundStays(const juce::String& oldName, const juce::String& newName, const OwnWords& words)
{
    const juce::String noun{words.noun};
    return message(
        "The file of " + quoted(oldName) + " stays.",
        "The " + noun + " is saved as " + quoted(newName) +
            ". The old file comes from a newer version, was damaged, or was changed by something else, so the "
            "app did not delete it.");
}

Question skinNotSaved(const juce::String& name, const Error& error)
{
    return message("The skin " + quoted(name) + " was not saved.",
                   toText(error.message) + "\nThe app keeps its colours, so nothing is lost. Press Save to try again.");
}

Question skinNotRenamed(const juce::String& name, const Error& error)
{
    return message("The skin " + quoted(name) + " was not renamed.", toText(error.message));
}

Question skinNotDeleted(const juce::String& name, const Error& error)
{
    return message("The skin " + quoted(name) + " was not deleted.", toText(error.message));
}

Question skinNotOpened(const juce::String& fileName, const Error& error)
{
    return message(quoted(fileName) + " was not opened.",
                   toText(error.message) + "\nThe app keeps the skin that it has.");
}

Question oldSkinStays(const juce::String& oldName, const juce::String& newName)
{
    return message("The file of " + quoted(oldName) + " stays.",
                   "The skin is saved as " + quoted(newName) +
                       ". The old file comes from a newer version, was damaged, or was changed by something else, so "
                       "the app did not delete it.");
}

Question sameSkinStays(const juce::String& name, const std::filesystem::path& folder)
{
    return message("The skin " + quoted(name) + " is in another folder too.",
                   "That file stays, and so the skin is still in the list. It is in " + placeOf(folder) + ".");
}

Question skinGotOtherName(const juce::String& name, const juce::String& newName)
{
    return message("The skin is saved as " + quoted(newName) + ".",
                   "Another skin has the name " + quoted(name) + " already. It stays as it is.");
}

Question skinGotNewFile(const juce::String& name, const juce::String& newName)
{
    return message("The skin is saved as " + quoted(newName) + ".",
                   "The file of " + quoted(name) + " was not there any more, so it has a new one.");
}

Question oldFileOfSkinStays(const juce::String& name, const juce::String& newName)
{
    return message("The skin is saved as " + quoted(newName) + ".",
                   "The file of " + quoted(name) +
                       " comes from a newer version, was damaged, or was changed by something else. It stays as it "
                       "is.");
}

Question soundsWouldBeLost(const juce::StringArray& names, const Error& why, const OwnWords& words)
{
    const juce::String noun{words.noun};
    const auto isOne = names.size() == 1;
    return {.title = isOne ? "The " + noun + " " + quoted(names[0]) + " is not saved as a file."
                           : "Some of your own " + noun + "s are not saved as files.",
            .text = reasonForSound(why, words) + "\nIf you close the app now, " + (isOne ? "it is" : "they are") +
                    " lost. Songs keep the " + noun + "s they use.",
            .lines = isOne ? juce::StringArray{} : names,
            .answers = {{"Try again"}, {"Cancel"}, {"Close anyway", true}},
            .escape = 1};
}

Question manualNotOpened(const juce::String& address, bool isInNetwork)
{
    return message(isInNetwork ? "The manual could not be opened in a browser."
                               : "The manual needs a connection to the internet.",
                   "You can copy its address:", {address});
}

} // namespace iconsequence::questions
