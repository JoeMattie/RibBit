#include "songfile/storage/GivenUp.h"

#include "songfile/storage/NoteLines.h"

#include <algorithm>
#include <charconv>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

// The names in the lines. None may change once a release has written it.
constexpr std::string_view turnName = "turn"; ///< It is for everything after it in its line.
constexpr std::string_view missing = "missing";
constexpr std::string_view deleted = "deleted";
constexpr std::string_view back = "back";

constexpr std::size_t longestList = 16 * 1024 * 1024;

std::size_t numberIn(const std::string& text)
{
    std::size_t number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

} // namespace

GivenUp::GivenUp(Disk& usedDisk, std::filesystem::path itsFile) : disk(usedDisk), file(std::move(itsFile)) {}

bool GivenUp::read()
{
    std::string text;
    if (disk.readPatiently(file, longestList, text) != DiskResult::done && !isFileDeleted(disk, file))
        return false;
    all.clear();
    for (const auto& line : linesOfNote(text)) {
        std::size_t turn = 0;
        for (const auto& [kind, value] : line) {
            if (kind == turnName)
                turn = numberIn(value);
            const auto content = Checksum::fromText(value);
            if (content && kind == missing)
                all[*content].missing = std::max(all[*content].missing, turn);
            else if (content && kind == deleted)
                all[*content].deleted = std::max(all[*content].deleted, turn);
            else if (content && kind == back)
                all.erase(*content);
        }
    }
    return true;
}

std::optional<GivenUp::Why> GivenUp::why(const Checksum& content, std::size_t turn) const
{
    const auto found = all.find(content);
    if (found == all.end())
        return std::nullopt;
    const auto counts = [turn](std::size_t then) { return then != 0 && then >= turn; };
    if (counts(found->second.deleted))
        return Why::deleted;
    return counts(found->second.missing) ? std::optional(Why::missing) : std::nullopt;
}

bool GivenUp::add(const std::set<Checksum>& contents, Why why, std::size_t turn)
{
    const auto turnOf = why == Why::missing ? &Turns::missing : &Turns::deleted;
    std::set<Checksum> news = contents;
    std::erase_if(news, [&](const Checksum& each) {
        const auto known = all.find(each);
        return (known == all.end() ? 0 : known->second.*turnOf) >= turn;
    });
    if (news.empty())
        return true;
    NoteLine line;
    line.add(turnName, std::to_string(turn));
    for (const Checksum& each : news)
        line.add(why == Why::missing ? missing : deleted, each.toText());
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    if (addToNote(disk, file, line.finish()) != DiskResult::done)
        return false;
    for (const Checksum& each : news)
        all[each].*turnOf = turn;
    return true;
}

bool GivenUp::isBack(const Checksum& content)
{
    if (!all.contains(content))
        return true;
    if (addToNote(disk, file, NoteLine().add(back, content.toText()).finish()) != DiskResult::done)
        return false;
    all.erase(content);
    return true;
}

} // namespace iconsequence
