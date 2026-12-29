#pragma once

#include "../sound/UntilHeard.h"
#include "core/model/Automation.h"
#include "core/model/Song.h"
#include "synth/engine/LiveEngine.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>

namespace iconsequence {

/// What automation notes have made of the controls while the song plays, for the screen. Each value waits until it is
/// heard, as HeardPlayhead does it with the steps. Only what is in view is looked at.
///
/// It never changes the song. It gives a copy, which is only good to be shown: whatever saves, copies or takes back
/// something asks for the song itself.
class HeardControls {
public:
    using Clock = LiveEngine::Clock;
    /// Whoever gets one keeps it for as long as what it stands for is so.
    using Token = std::shared_ptr<const void>;

    explicit HeardControls(const LiveEngine& engineToFollow) : engine(engineToFollow) {}

    /// The controls of the open instrument, all of the Mixer, or only MUTE and SOLO, which the grid shows as well.
    enum class Part { instrument, mixer, muteAndSolo };
    /// These are in view.
    [[nodiscard]] Token show(Part);
    /// A hand is on this control, so it stays where it is, whatever is heard. Only the song can still move it.
    [[nodiscard]] Token hold(const ControlName&);

    struct Moment {
        InstrumentNumber instrument; ///< The open one.
        bool isPlaying;
        std::uint64_t playCommand; ///< What is heard from before this one is out of date.
        Clock::time_point now;
        double delaySeconds; ///< Until the ears get what the engine works out.
        bool isCovered = false; ///< An armed note has the controls for itself. The grid still shows what is heard.
    };
    /// Call it once per screen refresh. Returns whether a control has to show something else than before.
    bool update(const Moment&);

    /// Call it after each edit. A control that this has changed shows what the song has until the next automation note.
    void followSong(std::shared_ptr<const Song>);
    /// The same for a control that a person has set to what the song has already.
    void changedByHand(const ControlName&);
    /// For another song. All that was heard until now belongs to the one before.
    void forget();
    /// The same for a song that was open already. If it plays, the screen shows at once what is heard. Call it after
    /// LiveEngine::changeSongs().
    void changeSongs(std::shared_ptr<const Song>, bool isPlayingNow);

    /// This song, with the controls as they are heard. Null while all in view are as the song has them. Good until the
    /// next call of anything here.
    const Song* over(const std::shared_ptr<const Song>&) const;
    /// Whether the engine plays this control as an automation note has it, as far as anybody can know here.
    bool isChanged(const ControlName&) const;

private:
    using News = HeardValues::News;
    using Values = std::map<std::size_t, float>; ///< By the numbers in SongAutomation.h.

    struct View {
        std::optional<InstrumentNumber> instrument;
        bool hasMixer = false;
        bool hasMuteAndSolo = false;

        bool isEmpty() const { return !instrument && !hasMixer && !hasMuteAndSolo; }
        friend bool operator==(const View&, const View&) = default;
    };
    struct Look {
        News news;
        Values values;
    };
    struct Held {
        std::optional<float> value; ///< Empty when it shows what the song has.
    };

    void look(const Moment&);
    void forgetLooks();
    Values shownNow(std::uint64_t playCommand);
    Values valuesInView() const;
    void changedByHand(std::size_t control);
    bool isTakenIn(std::size_t control, const News&) const;
    bool isInView(Part part) const { return !inView[static_cast<std::size_t>(part)].expired(); }
    template <typename Action>
    void forEachInView(Action) const;

    const LiveEngine& engine;
    std::array<std::weak_ptr<const void>, 3> inView; ///< In the order of Part.
    View view;
    bool isPlaying = false;

    std::optional<News> seen; ///< At the last look.
    UntilHeard<Look> waiting;
    Look heard;
    std::map<std::size_t, News> byHand; ///< What the engine has to take in before its values count again.
    std::map<std::size_t, std::weak_ptr<Held>> hands;
    Values shown;
    std::shared_ptr<const Song> song;

    /// Made once for each song, because that takes longer than a change of a few controls in it.
    struct Copy {
        std::shared_ptr<const Song> of;
        std::shared_ptr<Song> song;
        Values values;
    };
    mutable Copy copy;
};

} // namespace iconsequence
