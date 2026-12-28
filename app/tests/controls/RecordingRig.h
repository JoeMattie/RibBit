#pragma once

#include "../midi/MidiRig.h"

#include <array>
#include <chrono>
#include <string>

namespace iconsequence::test {

using Clock = LiveEngine::Clock;

inline constexpr int stepMilliseconds = 125; // At 120 BPM.
inline constexpr int framesPerMillisecond = 48;

/// Lets sound go by in blocks of 10 ms, as a sound device would ask for it.
inline void makeSound(LiveEngine& engine, Clock::time_point& now, int milliseconds,
                      const std::function<void()>& afterBlock)
{
    constexpr int longestBlock = 10;
    std::array<float, longestBlock * framesPerMillisecond> left{}, right{};
    for (int done = 0; done < milliseconds;) {
        const int block = std::min(longestBlock, milliseconds - done);
        engine.process(left.data(), right.data(), block * framesPerMillisecond, now);
        now += std::chrono::milliseconds{block};
        done += block;
        afterBlock();
    }
}

/// The first steps of a track: a note of the take is n and one from before is o, and then come - for a stop, ~ for a
/// glide and . for nothing.
inline std::string stepsOf(const Song& song, int steps, int track = 1, int place = 0)
{
    std::string text;
    for (int step = 0; step < steps; ++step) {
        const Slot& slot = slotAt(song, song.order.at(static_cast<std::size_t>(place)), {track - 1, step});
        const auto* note = std::get_if<Note>(&slot);
        const bool isOld = note && note->pitch == Pitch{40};
        text += note ? (note->glide ? '~' : isOld ? 'o' : 'n') : std::holds_alternative<Stop>(slot) ? '-' : '.';
    }
    return text;
}

inline const Note oldNote{.pitch = Pitch{40}};

enum class Keys { screen, letters, midi };

/// Write is on, and the cursor stands on step 1 of track 1. Time goes by only in goTo(), so each key comes at an exact
/// moment. It counts in milliseconds from Play, and there is no sound delay.
struct RecordingRig : MidiRig {
    /// So long is the pattern, which comes round again and again.
    explicit RecordingRig(int steps = stepCount, bool withRecord = true) : length(steps)
    {
        clock = Clock::time_point{std::chrono::seconds{1000}};
        app.midi.clock = [this] { return secondsNow(); };
        if (steps < stepCount)
            put(trackCount - 1, steps, PatternBreak{});
        cursorOn(1, 1);
        app.workspace.setRecordOn(withRecord);
    }

    void play()
    {
        app.workspace.togglePlay();
        begin = clock;
        before = app.editor.song();
    }

    void goTo(int milliseconds)
    {
        const auto passed = std::chrono::duration_cast<std::chrono::milliseconds>(clock - begin);
        wait(milliseconds - static_cast<int>(passed.count()));
    }
    void wait(int milliseconds)
    {
        makeSound(app.engine, clock, milliseconds, [this] {
            model.refreshHeardPlayhead();
            app.workspace.hearSteps();
        });
    }

    /// The loudest sound of a track in the next 10 ms.
    float levelOf(int track)
    {
        app.engine.takeLevels();
        wait(10);
        return app.engine.takeLevels().tracks.at(static_cast<std::size_t>(track - 1));
    }

    /// C-1 or E-1.
    void press(Keys keys, bool isSecond = false)
    {
        switch (keys) {
        case Keys::screen:
            return touch(isSecond ? 2 : 1, isSecond ? 52 : 48);
        case Keys::letters:
            return HeldLetters::press(isSecond ? 'C' : 'Z');
        case Keys::midi:
            return midi.send("Keyboard A", keyDown(isSecond ? 52 : 48).withTimeStamp(secondsNow()));
        }
    }
    void letGo(Keys keys, bool isSecond = false)
    {
        switch (keys) {
        case Keys::screen:
            return lift(isSecond ? 2 : 1);
        case Keys::letters:
            return letGoOf(isSecond ? 'C' : 'Z');
        case Keys::midi:
            return midi.send("Keyboard A", keyUp(isSecond ? 52 : 48).withTimeStamp(secondsNow()));
        }
    }

    std::string steps(int track = 1, int place = 0) const { return stepsOf(app.editor.song(), length, track, place); }
    double secondsNow() const { return std::chrono::duration<double>(clock.time_since_epoch()).count(); }

    int length;
    Clock::time_point begin;
    Song before; ///< The song right after Play.
};

} // namespace iconsequence::test
