#pragma once

#include <string>
#include <utility>
#include <variant>

namespace iconsequence {

enum class ErrorKind {
    refused,        ///< The change is not allowed, such as a transpose out of range. Nothing changed.
    cancelled,      ///< The person cancelled the job.
    fileMissing,
    cannotRead,
    cannotWrite,
    notASongFile,
    damagedFile,
    newerVersion,   ///< The file was made by a newer version of the app.
    encoderMissing, ///< This computer has no encoder for the format.
    notBuiltYet     ///< A stub was called.
};

struct Error {
    ErrorKind kind;
    std::string message; ///< Plain English, ready to show to the person.
};

/// Either a value or the reason there is none.
template <typename Value>
class [[nodiscard]] Result {
public:
    Result(Value value) : content(std::move(value)) {}
    Result(Error error) : content(std::move(error)) {}

    bool ok() const { return std::holds_alternative<Value>(content); }
    explicit operator bool() const { return ok(); }

    /// Call these only when ok() is true.
    const Value& value() const& { return std::get<Value>(content); }
    Value&& value() && { return std::get<Value>(std::move(content)); }

    /// Call this only when ok() is false.
    const Error& error() const { return std::get<Error>(content); }

private:
    std::variant<Value, Error> content;
};

struct Done {};

/// For work that either succeeds or fails, with nothing to return.
using Status = Result<Done>;

} // namespace iconsequence
