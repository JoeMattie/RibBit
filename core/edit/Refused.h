#pragma once

#include "core/support/Result.h"

#include <string>
#include <utility>

namespace iconsequence {

/// What a command returns when it will not make the change. The person sees the message.
inline Error refused(std::string message)
{
    return {ErrorKind::refused, std::move(message)};
}

} // namespace iconsequence
