#pragma once

#include "core/model/TrackFilter.h"

#include <string_view>

namespace iconsequence {

/// What the type of a filter for whole tracks is called in a file.
constexpr std::string_view nameInFile(TrackFilter::Type type)
{
    switch (type) {
    case TrackFilter::Type::low: return "low";
    case TrackFilter::Type::band: return "band";
    case TrackFilter::Type::high: return "high";
    }
    return {};
}

} // namespace iconsequence
