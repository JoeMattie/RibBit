#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace iconsequence {

// The app writes notes for its next start as lines of the form {"name":"value","name":"value"}. Lines are only ever
// added, and one that was cut short does not count.

class NoteLine {
public:
    /// Numbers are written as text too, to keep every digit.
    NoteLine& add(std::string_view name, std::string_view value);
    /// It begins with a line break, in case the line before was cut short.
    std::string finish() { return std::move(text) + "}\n"; }

private:
    std::string text;
};

struct NoteValue {
    std::string name;
    std::string value;
};

/// Every line that was completely written. Anything else in the text is left out.
std::vector<std::vector<NoteValue>> linesOfNote(std::string_view text);

} // namespace iconsequence
