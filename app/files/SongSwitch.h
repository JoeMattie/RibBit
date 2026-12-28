#pragma once

#include "../controls/ButtonKey.h"
#include "../keyboard/ComputerKeyboard.h"
#include "songfile/storage/WhichSong.h"

#include <array>
#include <optional>

namespace iconsequence {

/// The buttons A and B, for the two songs that can be open at once. The one in view is lit. A small triangle stands
/// before the letter of the song that plays, which can be the other one. A dot says that a song has changes to save.
///
/// One key of the computer goes from each song to the other: the one beside ], whatever stands on it. It does what a
/// click on the button would do right now, so nothing while the buttons are grey or something lies over them. While
/// the mouse or a finger holds something, it does nothing either.
class SongSwitch final : public juce::Component {
public:
    using LetterAt = std::function<char32_t(char place)>;
    struct Songs {
        WhichSong inView = WhichSong::a;
        std::optional<WhichSong> playing = std::nullopt;
        bool isAUnsaved = false;
        bool isBUnsaved = false;
        bool canChange = true;
    };

    /// `letterAt` says what stands on the computer's keyboard. Tests can bring a German or a French one.
    explicit SongSwitch(LetterAt letterAt = [](char place) { return systemLetterAt(place); });
    ~SongSwitch() override;

    std::function<void(WhichSong)> onSwitch = [](WhichSong) {};
    void show(const Songs&);

    bool isItsKey(const juce::KeyPress&) const;
    /// Returns whether it is the key of these buttons, also when it did nothing.
    bool press(const juce::KeyPress&);

    void resized() override;

private:
    class LetterButton;

    const LetterAt letterAt;
    std::array<std::unique_ptr<LetterButton>, 2> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongSwitch)
};

} // namespace iconsequence
