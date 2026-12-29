#pragma once

#include "../synth/OwnPresets.h"
#include "core/model/Effects.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>

namespace iconsequence {

// The presets that the person has saved for effects. Each kind of effect has a list of its own.
//
// It also remembers which of them an effect got, because the song has only an Identity for that. See
// Song::effectPresets.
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

    struct Pick {
        OwnPresetNumber preset;
        // What was in it when the person picked it, and what they have saved in it from this effect since then. While
        // it has something else, somebody has put that there from elsewhere.
        std::vector<Effect> versions;

        bool knows(const Effect& settings) const;
    };
    Identity pick(OwnPresetNumber, const Effect& settings); // Each time another one.
    const Pick* find(const std::optional<Identity>&) const;
    void addVersion(const Identity&, const Effect& settings);

private:
    std::array<std::unique_ptr<List>, std::variant_size_v<Effect>> lists; // As in Effect.
    std::map<Identity, Pick> picks;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnEffects)
};

} // namespace iconsequence
