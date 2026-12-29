#pragma once

#include "../synth/OwnPresets.h"
#include "core/model/Effects.h"

#include <array>
#include <functional>
#include <memory>

namespace iconsequence {

// The presets that the person has saved for effects. Each kind of effect has a list of its own.
class OwnEffects {
public:
    using List = OwnPresetsOf<NamedEffect>;
    using ListFor = std::function<std::unique_ptr<List>(const Effect& kind)>;

    // They forget everything when the app closes. For tests and checks, which leave the person's files alone.
    static std::unique_ptr<List> inMemory(const Effect& kind);
    // The folder with the files of this kind, such as "Tube drive". It never changes, whatever the screen calls that
    // effect, or nobody would find their presets again.
    static std::string folderOf(const Effect& kind);

    explicit OwnEffects(const ListFor& listFor = inMemory);

    // An empty place has a list too, with nothing.
    List& of(const Effect& kind) const { return *lists.at(kind.index()); }
    const auto& all() const { return lists; }

private:
    std::array<std::unique_ptr<List>, std::variant_size_v<Effect>> lists; // As in Effect.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnEffects)
};

} // namespace iconsequence
