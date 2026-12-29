#pragma once

#include "core/model/Automation.h"

#include <string>

namespace iconsequence {

/// The same changes under other names. Names that this app does not know stay as they are.
template <typename Rename>
ControlChanges renamed(const ControlChanges& changes, Rename rename)
{
    ControlChanges result;
    for (const bool isOwn : {false, true}) // When both names mean the same control, the own one counts.
        for (const auto& [text, value] : changes) {
            const auto name = ControlName::from(text);
            if ((name && name->isOwn()) == isOwn)
                result.insert_or_assign(name ? rename(*name).text() : text, value);
        }
    return result;
}

} // namespace iconsequence
