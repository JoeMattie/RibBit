#pragma once

#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

// Our own small view of the JSON library, so that only JsonTree.cpp and JsonWriter.cpp know which one it is.
struct yyjson_doc;
struct yyjson_val;

namespace iconsequence {

class JsonMembers;

/// One value in a JSON text. It points into its JsonTree and must not outlive it.
class JsonValue {
public:
    JsonValue() = default; ///< No value at all, which answers no to everything.
    explicit JsonValue(const yyjson_val* source) : value(source) {}

    bool exists() const { return value != nullptr; }
    bool isObject() const;
    bool isList() const;

    /// Each of these is empty when the value is of another kind.
    std::optional<double> number() const; ///< Always finite: 1e999 becomes the largest number there is.
    std::optional<std::string_view> text() const;
    std::optional<bool> flag() const;

    /// What is inside an object or a list. Nothing for other kinds.
    JsonMembers members() const;

    /// The value as JSON without spaces. Numbers keep the digits they have in the file.
    std::string compactText() const;

private:
    const yyjson_val* value = nullptr;
};

struct JsonMember {
    std::string_view name; ///< Empty in a list.
    JsonValue value;
};

class JsonMembers {
public:
    class Iterator {
    public:
        using value_type = JsonMember;
        using difference_type = std::ptrdiff_t;

        Iterator() = default;
        Iterator(const yyjson_val* first, std::size_t count, bool named) : next(first), left(count), hasNames(named) {}

        JsonMember operator*() const;
        Iterator& operator++();
        void operator++(int) { ++*this; }
        friend bool operator==(const Iterator& iterator, std::default_sentinel_t) { return iterator.left == 0; }

    private:
        const yyjson_val* next = nullptr;
        std::size_t left = 0;
        bool hasNames = false;
    };

    JsonMembers(Iterator first, std::size_t count) : start(first), length(count) {}

    Iterator begin() const { return start; }
    std::default_sentinel_t end() const { return {}; }
    std::size_t size() const { return length; }

private:
    Iterator start;
    std::size_t length;
};

enum class JsonProblem {
    notJson, ///< Cut short, damaged, or something else entirely.
    tooBig   ///< Too long, too many values or nested too deeply.
};

/// A whole JSON text, taken apart. Memory use is limited, whatever the text holds.
class JsonTree {
public:
    /// Sets problem when the result is empty.
    static std::optional<JsonTree> read(std::string_view text, JsonProblem& problem);

    JsonValue root() const;

private:
    struct Release {
        void operator()(yyjson_doc* source) const;
    };

    explicit JsonTree(yyjson_doc* source) : document(source) {}

    std::unique_ptr<yyjson_doc, Release> document;
};

} // namespace iconsequence
