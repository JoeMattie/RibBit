#include "TypedPath.h"

#include <algorithm>
#include <vector>

namespace iconsequence {

namespace {
struct Way {
    std::string top; // Such as "/", "E:\" or "\\computer\folder\".
    std::vector<std::string> names;
};

std::string_view withoutSpacesAndQuotes(std::string_view text)
{
    const auto trim = [&text] {
        constexpr std::string_view spaces = " \t\r\n";
        const auto first = std::min(text.find_first_not_of(spaces), text.size());
        text = text.substr(first, text.find_last_not_of(spaces) + 1 - first);
    };
    trim();
    if (text.size() > 1 && text.front() == '"' && text.back() == '"') { // As Explorer copies a path.
        text = text.substr(1, text.size() - 2);
        trim();
    }
    return text;
}

std::vector<std::string> namesIn(std::string_view text, char separator)
{
    std::vector<std::string> names;
    while (!text.empty()) {
        const auto end = std::min(text.find(separator), text.size());
        if (end > 0)
            names.emplace_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return names;
}

bool isLetter(char sign)
{
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z');
}

std::string asOnWindows(std::string_view typed)
{
    std::string text{typed};
    std::ranges::replace(text, '/', '\\');
    // The long way to write a path, for programs.
    constexpr std::string_view longPath = R"(\\?\)", longPathOnNetwork = R"(\\?\UNC\)";
    if (text.starts_with(longPathOnNetwork))
        return R"(\\)" + text.substr(longPathOnNetwork.size());
    return text.starts_with(longPath) ? text.substr(longPath.size()) : text;
}

// A whole path in its parts. Its top is empty when it is not a whole one.
Way wayOnWindows(std::string_view text)
{
    if (text.starts_with(R"(\\)")) {
        auto names = namesIn(text, '\\');
        const auto isDevice = !names.empty() && (names.front() == "." || names.front() == "?");
        if (names.size() < 2 || isDevice)
            return {};
        const auto top = R"(\\)" + names[0] + '\\' + names[1] + '\\';
        names.erase(names.begin(), names.begin() + 2);
        return {top, std::move(names)};
    }
    if (text.size() > 1 && isLetter(text[0]) && text[1] == ':')
        return {std::string{text.substr(0, 2)} + '\\', namesIn(text.substr(2), '\\')};
    return {{}, namesIn(text, '\\')};
}

Way wayOf(std::string_view text, bool isOnWindows)
{
    if (isOnWindows)
        return wayOnWindows(text);
    return {text.starts_with('/') ? "/" : "", namesIn(text, '/')};
}
} // namespace

std::string wholePath(std::string_view typed, const TypedIn& place)
{
    const auto separator = place.isOnWindows ? '\\' : '/';
    const auto wanted = withoutSpacesAndQuotes(typed);
    auto text = place.isOnWindows ? asOnWindows(wanted) : std::string{wanted};
    if (text.empty())
        return {};
    if (text == "~" || text.starts_with(std::string{'~'} + separator))
        text = place.home + text.substr(1);

    auto way = wayOf(text, place.isOnWindows);
    const auto isOnNetwork = place.isOnWindows && text.starts_with(R"(\\)");
    if (way.top.empty() && !isOnNetwork) {
        auto shown = wayOf(place.folder, place.isOnWindows);
        if (text.starts_with(separator)) // From the top of this drive.
            shown.names.clear();
        shown.names.insert(shown.names.end(), way.names.begin(), way.names.end());
        way = std::move(shown);
    }
    if (way.top.empty())
        return {};

    std::vector<std::string> names;
    for (auto& name : way.names) {
        if (name == ".." && !names.empty())
            names.pop_back();
        else if (name != "." && name != "..")
            names.push_back(std::move(name));
    }
    auto path = way.top;
    for (const auto& name : names)
        path += name + separator;
    if (!names.empty())
        path.pop_back();
    return path;
}

} // namespace iconsequence
