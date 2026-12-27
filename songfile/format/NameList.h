#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace iconsequence {

/// Names of fields for a message. It keeps the first ones and counts the rest, because a damaged file can have
/// millions.
class NameList {
public:
    static constexpr std::size_t mostKept = 100;

    void add(std::string_view name)
    {
        ++total;
        if (names.size() < mostKept)
            names.push_back(name);
    }

    /// Adds a name that is not in this list yet.
    void addNew(std::string_view name)
    {
        if (std::ranges::find(names, name) == names.end())
            add(name);
    }

    /// Adds the names that are not in this list yet.
    void addNew(const NameList& others)
    {
        for (const std::string_view name : others.names)
            addNew(name);
        total += others.total - others.names.size();
    }

    bool empty() const { return total == 0; }
    std::size_t count() const { return total; }
    const std::vector<std::string_view>& first() const { return names; }

private:
    std::vector<std::string_view> names;
    std::size_t total = 0;
};

} // namespace iconsequence
