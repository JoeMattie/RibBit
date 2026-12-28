#pragma once

#include "../patterns/PatternGlass.h"
#include "../patterns/PatternMetal.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence::songs {

// The finished chips of patterns with automation notes. It takes longer to work one out than to draw it, so there is
// one of each kind.
class FinishedChips {
public:
    // All that decides how one looks. The gradient is the same one only as long as the notes look the same.
    struct Kind {
        juce::Image gradient;
        juce::Colour colour; // Without a gradient
        patterns::PatternMetal metal;
        patterns::PatternGlass glass;
        juce::Colour behind;
        std::optional<int> number;
        float numberToLeft;
        juce::Point<float> size; // In pixels

        friend bool operator==(const Kind&, const Kind&) = default;
    };

    explicit FinishedChips(std::unique_ptr<juce::ImageType> typeOfImages) : type{std::move(typeOfImages)} {}

    // A new one comes from make().
    juce::Image get(const Kind&, const std::function<juce::Image(const juce::ImageType&)>& make);

private:
    // The 80 that fit in view, and some beside them. On a sharp screen each takes about 25 KB, with the copy that a
    // Mac draws from.
    static constexpr size_t mostKept = 128;

    struct Kept {
        Kind kind;
        juce::Image picture;
        std::uint64_t lastUsed;
    };

    std::unique_ptr<juce::ImageType> type;
    std::vector<Kept> kept;
    std::uint64_t timesUsed = 0;
};

} // namespace iconsequence::songs
