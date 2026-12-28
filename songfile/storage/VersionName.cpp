#include "songfile/storage/VersionName.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/NumberedName.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <iterator>
#include <map>
#include <optional>
#include <tuple>

namespace iconsequence {

namespace {

constexpr std::size_t mostDigits = 9;
constexpr std::string_view usualSign = " v";

/// A song that never got a title. The next one is another song and no version of it.
constexpr std::string_view newSong = "new song";
constexpr NumberedName numberedNewSong{"new song ", ""};

/// "Song (02)" is the song "Song", the sign " (", the digits "02" and the end ")".
struct Parts {
    std::string_view song;
    std::string_view sign = {};
    std::string_view digits = {}; ///< Empty when the name has no version.
    std::string_view end = {};

    std::uint32_t number() const
    {
        std::uint32_t value = 0;
        std::from_chars(digits.data(), digits.data() + digits.size(), value);
        return value;
    }
    std::string whole() const { return std::string(song) + std::string(sign) + std::string(digits) + std::string(end); }
    bool hasVersion() const { return !digits.empty(); }
    bool isWithV() const { return sign.ends_with('v') || sign.ends_with('V'); }
};

bool isDigit(char letter)
{
    return letter >= '0' && letter <= '9';
}

/// Everything beyond ASCII counts as a letter.
bool isLetter(char letter)
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || static_cast<unsigned char>(letter) >= 0x80;
}

char smallLetter(char letter)
{
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

/// Capitals do not matter. This is asked for every name in a folder, so it makes no new text.
bool isSame(std::string_view one, std::string_view other)
{
    return std::ranges::equal(one, other, {}, smallLetter, smallLetter);
}

std::string_view without(std::string_view text, std::string_view end)
{
    return text.substr(0, text.size() - end.size());
}

std::string_view digitsAtEnd(std::string_view text)
{
    const auto count = std::find_if_not(text.rbegin(), text.rend(), isDigit) - text.rbegin();
    return text.substr(text.size() - static_cast<std::size_t>(count));
}

/// Whether this can be that part of a date. No month and no day has more than two digits.
bool isBetween(std::string_view digits, int first, int last)
{
    int value = 0;
    const auto read = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    return read.ec == std::errc{} && value >= first && value <= last;
}

bool isYear(std::string_view digits)
{
    return digits.size() == 4 && isBetween(digits, 1900, 2099);
}

bool isMonth(std::string_view digits)
{
    return digits.size() <= 2 && isBetween(digits, 1, 12);
}

bool isDay(std::string_view digits)
{
    return digits.size() <= 2 && isBetween(digits, 1, 31);
}

bool isDayAndMonth(std::string_view one, std::string_view other)
{
    return (isDay(one) && isMonth(other)) || (isMonth(one) && isDay(other));
}

/// before ends with the sign that joins these digits to the numbers of the date. After a v they are no date: "v1-2".
bool endsDate(std::string_view before, std::string_view digits)
{
    if (digits.size() == 8 && isYear(digits.substr(0, 4)) && isMonth(digits.substr(4, 2)) && isDay(digits.substr(6)))
        return true;
    if (before.empty() || std::string_view("-._").find(before.back()) == std::string_view::npos)
        return false;
    const char sign = before.back();
    before.remove_suffix(1);
    const std::string_view second = digitsAtEnd(before);
    before = without(before, second);
    std::string_view first;
    if (before.ends_with(sign)) {
        before.remove_suffix(1);
        first = digitsAtEnd(before);
        before = without(before, first);
    }
    if (before.ends_with('v') || before.ends_with('V'))
        return false;
    const bool isWhole = (isYear(first) && isMonth(second) && isDay(digits)) ||
                         (first.size() == 2 && second.size() == 2 && digits.size() == 2 && isDayAndMonth(first, second));
    const bool isShort =
        sign == '-' && ((isYear(second) && digits.size() == 2 && isMonth(digits)) || isDayAndMonth(second, digits));
    return isWhole || isShort;
}

/// As in "Symphony No.5" or "Summer of '69".
bool isAfterShortWord(std::string_view before)
{
    constexpr std::array<std::string_view, 8> words{"no.", "op.", "pt.", "vol.", "nr.", "№", "'", "’"};
    return std::ranges::any_of(words, [&](std::string_view word) {
        if (before.size() < word.size() || !isSame(before.substr(before.size() - word.size()), word))
            return false;
        return before.size() == word.size() || !isLetter(before[before.size() - word.size() - 1]);
    });
}

/// The sign at the end of what stands before the number. Nothing when the number belongs to the name.
std::optional<std::string_view> signAtEnd(std::string_view before)
{
    if (before.empty() || before.ends_with(' '))
        return std::nullopt;
    std::string_view song = before;
    if (isLetter(before.back())) {
        do
            song.remove_suffix(1);
        while (!song.empty() && (static_cast<unsigned char>(before[song.size()]) & 0xc0) == 0x80);
        const bool isAlone = song.empty() || !(isLetter(song.back()) || isDigit(song.back()));
        if (!isAlone && !isSame(before.substr(song.size()), "v"))
            return std::nullopt;
        if (!song.empty() && std::string_view(".([{").find(song.back()) != std::string_view::npos)
            song.remove_suffix(1);
    } else {
        song.remove_suffix(1);
    }
    const std::size_t last = song.find_last_not_of(" _-");
    song = song.substr(0, last == std::string_view::npos ? 0 : last + 1);
    return before.substr(song.size());
}

Parts partsOf(std::string_view name)
{
    constexpr std::array<std::string_view, 3> brackets{"()", "[]", "{}"};
    const Parts whole{.song = name};
    std::string_view before = name;
    std::string_view end;
    const auto closed = std::ranges::find_if(brackets, [&](std::string_view pair) { return name.ends_with(pair[1]); });
    if (closed != brackets.end()) {
        end = name.substr(name.size() - 1);
        before.remove_suffix(1);
    }
    const std::string_view digits = digitsAtEnd(before);
    before = without(before, digits);
    if (digits.empty() || digits.size() > mostDigits || isYear(digits) || endsDate(before, digits) ||
        isAfterShortWord(before))
        return whole;
    const auto sign = signAtEnd(before);
    if (!sign || (!end.empty() && sign->find((*closed)[0]) == std::string_view::npos))
        return whole;
    return {.song = without(before, *sign), .sign = *sign, .digits = digits, .end = end};
}

/// A name without a version belongs to those with v. If there are none, to those with the highest number.
std::string_view signForFirst(const std::vector<Parts>& ofSong)
{
    const auto worth = [](const Parts& each) { return std::tuple(each.isWithV(), each.number(), each.sign); };
    const auto best = std::ranges::max_element(ofSong, {}, worth);
    return best == ofSong.end() || !best->hasVersion() ? usualSign : best->sign;
}

/// The names in one folder, so that each is taken apart only once.
class Folder {
public:
    explicit Folder(const std::vector<std::string>& itsNames) : names(itsNames)
    {
        for (const std::string& name : names)
            all.push_back(partsOf(name));
    }

    /// The versions that a name with these parts goes on from, the oldest first.
    std::vector<Parts> versionsOf(const Parts& own) const
    {
        std::vector<Parts> ofSong;
        std::ranges::copy_if(all, std::back_inserter(ofSong),
                             [&](const Parts& each) { return isSameFileName(each.song, own.song); });
        const std::string_view signOfFirst = signForFirst(ofSong);
        const auto signOf = [&](const Parts& each) { return each.hasVersion() ? each.sign : signOfFirst; };
        std::erase_if(ofSong, [&](const Parts& each) { return !isSame(signOf(each), signOf(own)); });
        std::ranges::sort(ofSong, {}, [](const Parts& each) { return std::tuple(each.number(), each.song, each.digits); });
        return ofSong;
    }

    std::string nextOf(const Parts& own) const
    {
        const std::vector<Parts> versions = versionsOf(own);
        const Parts& last = versions.empty() ? own : versions.back();
        const Parts& written = own.hasVersion() ? own : last;
        const std::string_view sign = written.hasVersion() ? written.sign : usualSign;
        std::uint32_t number = written.hasVersion() ? std::max(own.number(), last.number()) : 1;
        std::string next;
        do {
            std::string digits = std::to_string(++number);
            if (digits.size() < written.digits.size())
                digits.insert(0, written.digits.size() - digits.size(), '0');
            next = std::string(own.song) + std::string(sign) + digits + std::string(written.end);
        } while (has(next));
        return next;
    }

    std::string nextFreeVersion(std::string_view name) const
    {
        for (std::uint64_t number = 2;; ++number) {
            std::string next = std::string(name) + " v" + std::to_string(number);
            if (!has(next))
                return next;
        }
    }

    std::string nextNewSong(std::string_view name, std::uint64_t number) const
    {
        for (const std::string& each : names)
            number = std::max(number, numberOfNewSong(each).value_or(0));
        return std::string(name.substr(0, newSong.size())) + " " + std::to_string(number + 1);
    }

    static std::optional<std::uint64_t> numberOfNewSong(std::string_view name)
    {
        const std::string small = withSmallLetters(name);
        return small == newSong ? 1 : numberedNewSong.numberIn(small);
    }

private:
    bool has(const std::string& name) const
    {
        return std::ranges::any_of(names, [&](const std::string& each) { return isSameFileName(each, name); });
    }

    const std::vector<std::string>& names;
    std::vector<Parts> all;
};

using Places = std::vector<std::size_t>;

bool isAscii(std::string_view text)
{
    return std::ranges::all_of(text, [](char letter) { return static_cast<unsigned char>(letter) < 0x80; });
}

/// The places of the names with the same song before the version, whatever sign follows. Small letters find nearly all
/// of them. Only names with other letters than A to Z ask the system, because that takes much longer.
std::vector<Places> placesBySong(const std::vector<Parts>& names)
{
    std::vector<Places> songs;
    std::map<std::string, std::size_t> known;
    for (std::size_t place = 0; place < names.size(); ++place) {
        const std::string_view song = names[place].song;
        const auto [entry, isNew] = known.try_emplace(withSmallLetters(song), songs.size());
        if (isNew) {
            const auto isOneOf = [&, onlyAscii = isAscii(song)](const Places& others) {
                const std::string_view other = names[others.front()].song;
                return !(onlyAscii && isAscii(other)) && isSameFileName(other, song);
            };
            const auto found = std::ranges::find_if(songs, isOneOf);
            entry->second = static_cast<std::size_t>(found - songs.begin());
            if (found == songs.end())
                songs.emplace_back();
        }
        songs[entry->second].push_back(place);
    }
    return songs;
}

/// The same places again, but those with different signs apart.
std::vector<Places> placesBySign(const std::vector<Parts>& names, const Places& ofSong)
{
    std::vector<Parts> parts;
    for (const std::size_t place : ofSong)
        parts.push_back(names[place]);
    const std::string_view signOfFirst = signForFirst(parts);
    std::map<std::string, Places> bySign;
    for (const std::size_t place : ofSong)
        bySign[withSmallLetters(names[place].hasVersion() ? names[place].sign : signOfFirst)].push_back(place);
    std::vector<Places> all;
    for (auto& [sign, places] : bySign)
        all.push_back(std::move(places));
    return all;
}

} // namespace

VersionName versionOf(std::string_view name, const std::vector<std::string>& namesInFolder)
{
    const Folder folder(namesInFolder);
    const Parts own = partsOf(name);
    VersionName version{.song = std::string(own.song), .sign = std::string(own.sign), .number = own.number()};
    for (const Parts& each : folder.versionsOf(own))
        version.versions.push_back(each.whole());
    if (const auto number = Folder::numberOfNewSong(name)) {
        version.next = folder.nextNewSong(name, *number);
        return version;
    }
    version.next = folder.nextOf(own);
    // The next number can be a year or a date, for example. Then nobody could tell any more that it is a version.
    if (!isSameFileName(partsOf(version.next).song, own.song))
        version.next = folder.nextFreeVersion(name);
    return version;
}

std::vector<SongWithVersions> songsWithVersions(const std::vector<NamedSongFile>& files)
{
    std::vector<Parts> names;
    for (const NamedSongFile& file : files)
        names.push_back(partsOf(file.name));
    const auto age = [&](std::size_t place) {
        const Parts& name = names[place];
        const std::uint32_t number = name.hasVersion() ? name.number() : 1;
        return std::tuple(number, files[place].changed, name.hasVersion(), name.digits);
    };
    std::vector<SongWithVersions> songs;
    for (const Places& ofSong : placesBySong(names)) {
        std::vector<Places> bySign = placesBySign(names, ofSong);
        for (Places& versions : bySign) {
            std::ranges::sort(versions, {}, age);
            const std::size_t newest = versions.back();
            const bool isClear = bySign.size() == 1 && !names[newest].song.empty();
            songs.push_back({isClear ? std::string(names[newest].song) : files[newest].name, std::move(versions)});
        }
    }
    std::ranges::sort(songs, {}, &SongWithVersions::newest);
    return songs;
}

NewNames newNamesFor(std::string_view name, std::string_view newName, const std::vector<std::string>& namesInFolder)
{
    const Parts own = partsOf(name);
    const Parts asked = partsOf(newName);
    const NewNames onlyThis{.files = {{std::string(name), std::string(newName)}}};
    if (asked.song.empty() || name.substr(own.song.size()) != newName.substr(asked.song.size()))
        return onlyThis;

    NewNames all = onlyThis;
    for (const Parts& version : Folder(namesInFolder).versionsOf(own)) {
        const std::string before = version.whole();
        const std::string after = std::string(asked.song) + before.substr(version.song.size());
        if (partsOf(after).song != asked.song) // With these words, its number would be a part of a date, for example.
            return onlyThis;
        if (before != name)
            all.files.push_back({before, after});
    }

    std::vector<std::string> wanted;
    std::vector<std::string> folderAfter = namesInFolder;
    for (const NewNames::File& file : all.files) {
        std::erase(folderAfter, file.name);
        wanted.push_back(file.newName);
    }
    folderAfter.insert(folderAfter.end(), wanted.begin(), wanted.end());
    std::vector<std::string> together;
    for (const Parts& version : Folder(folderAfter).versionsOf(asked))
        together.push_back(version.whole());
    std::ranges::sort(wanted);
    std::ranges::sort(together);
    all.wouldMixSongs = together != wanted;
    return all;
}

} // namespace iconsequence
