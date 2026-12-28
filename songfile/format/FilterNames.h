#pragma once

#include "core/model/Eq.h"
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

/// The same for a band of an EQ.
constexpr std::string_view nameInFile(EqBand::Type type)
{
    switch (type) {
    case EqBand::Type::bell: return "bell";
    case EqBand::Type::shelf: return "shelf";
    case EqBand::Type::pass: return "pass";
    }
    return {};
}

} // namespace iconsequence
