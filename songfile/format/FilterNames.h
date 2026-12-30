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

/// The same for the shape of Wobble. These are the names that a sound has for its LFO.
constexpr std::string_view nameInFile(TrackFilter::Shape shape)
{
    switch (shape) {
    case TrackFilter::Shape::sine: return "sine";
    case TrackFilter::Shape::ramp: return "ramp";
    case TrackFilter::Shape::square: return "square";
    case TrackFilter::Shape::random: return "random";
    }
    return {};
}

} // namespace iconsequence
