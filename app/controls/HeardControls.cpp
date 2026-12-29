#include "HeardControls.h"
#include "core/edit/AutomationCommands.h"
#include "core/model/EffectControls.h"
#include "core/model/Racks.h"
#include "synth/engine/SongAutomation.h"

#include <tuple>
#include <utility>

namespace iconsequence {

namespace {
bool hasReached(const HeardValues::News& now, const HeardValues::News& wanted)
{
    return now.songs >= wanted.songs && now.commands >= wanted.commands;
}

/// Only good for comparing. Another sound in the same slot counts as another value, as it does for the engine.
struct Stored {
    std::optional<Identity> sound;
    std::optional<ControlValue> value;

    friend bool operator==(const Stored&, const Stored&) = default;
};

Stored storedIn(const Song& song, std::size_t control)
{
    const auto numberOf = [](Volume volume) { return ControlValue{static_cast<double>(volume.value())}; };
    const auto switched = [](bool isOn) { return ControlValue{std::string{isOn ? "on" : "off"}}; };
    if (control == automated::masterVolume)
        return {{}, numberOf(song.masterVolume)};
    if (control >= automated::firstOfEffects) {
        const auto setting = automated::EffectSetting::from(control);
        const auto& info = effectControls()[setting.control];
        const auto value = info.valueIn(effectAt(song, static_cast<int>(setting.place)));
        return {{}, value ? std::optional{info.stored(*value)} : std::nullopt};
    }
    if (control >= automated::firstOfTracks) {
        const auto setting = automated::StripSetting::from(control);
        const auto track = setting.allIn(song);
        switch (setting.control) {
        case automated::TrackControl::mute:
            return {{}, switched(track.mute)};
        case automated::TrackControl::solo:
            return {{}, switched(track.solo)};
        case automated::TrackControl::volume:
            return {{}, numberOf(track.volume)};
        default:
            return {{}, numberOf(track.sends.at(automated::placeOf(setting.control)))};
        }
    }
    const auto setting = automated::Setting::from(control);
    if (setting.instrument >= song.instruments.size())
        return {};
    const auto& instrument = song.instruments[setting.instrument];
    const auto& settings = settingsOf(instrument, setting.oscillator);
    const auto found = settings.find(std::string{controlInfo(setting.control).id});
    return {instrument.sound, found == settings.end() ? std::nullopt : std::optional{found->second}};
}

bool isIn(const Song& song, std::size_t control)
{
    return control >= automated::firstOfTracks ||
           automated::Setting::from(control).instrument < song.instruments.size();
}
} // namespace

HeardControls::Token HeardControls::show(Part part)
{
    auto& ofPart = inView[static_cast<std::size_t>(part)];
    auto token = ofPart.lock();
    if (!token) {
        token = std::make_shared<const Part>(part);
        ofPart = token;
    }
    return token;
}

HeardControls::Token HeardControls::hold(const ControlName& name)
{
    const auto control = automated::numberOf(name);
    if (!control)
        return nullptr;
    auto& hand = hands[*control];
    auto held = hand.lock();
    if (!held) {
        const auto found = shown.find(*control);
        held = std::make_shared<Held>(Held{found == shown.end() ? std::nullopt : std::optional{found->second}});
        hand = held;
    }
    return held;
}

template <typename Action>
void HeardControls::forEachInView(Action action) const
{
    if (view.instrument) {
        const auto first = static_cast<std::size_t>(view.instrument->value() - 1) * automated::controlsOfInstrument;
        for (std::size_t control = first; control < first + automated::controlsOfInstrument; ++control)
            action(control);
    }
    if (view.hasMixer)
        for (std::size_t control = automated::firstOfTracks; control < automated::count; ++control)
            action(control);
    else if (view.hasMuteAndSolo)
        for (std::size_t control = automated::firstOfTracks; control < automated::masterVolume; ++control)
            if (automated::StripSetting::from(control).isSwitch())
                action(control);
}

HeardControls::Values HeardControls::valuesInView() const
{
    Values values;
    forEachInView([&](std::size_t control) {
        if (const auto value = engine.heardValues().at(control))
            values.emplace_hint(values.end(), control, *value);
    });
    return values;
}

/// Something that has just come into view shows at once what the engine has. It would jump otherwise.
void HeardControls::look(const Moment& moment)
{
    const bool showsInstrument = !moment.isCovered && isInView(Part::instrument);
    const View viewNow{showsInstrument ? std::optional{moment.instrument} : std::nullopt,
                       !moment.isCovered && isInView(Part::mixer), isInView(Part::muteAndSolo)};
    const bool isOtherView = std::exchange(view, viewNow) != viewNow;
    const bool wasPlaying = std::exchange(isPlaying, moment.isPlaying);
    if (isOtherView || !isPlaying)
        forgetLooks();
    if (!isPlaying)
        byHand.clear();
    if (!isPlaying || view.isEmpty())
        return;

    const News news = engine.heardValues().news();
    if (std::exchange(seen, news) != news)
        waiting.add({news, valuesInView()}, moment.now, isOtherView && wasPlaying ? 0.0 : moment.delaySeconds);
    while (auto next = waiting.next(moment.now))
        heard = std::move(*next);
}

bool HeardControls::isTakenIn(std::size_t control, const News& news) const
{
    const auto found = byHand.find(control);
    return found == byHand.end() || hasReached(news, found->second);
}

HeardControls::Values HeardControls::shownNow(std::uint64_t playCommand)
{
    std::erase_if(byHand, [&](const auto& change) { return hasReached(heard.news, change.second); });
    std::erase_if(hands, [](const auto& hand) { return hand.second.expired(); });
    Values now;
    if (heard.news.commands >= playCommand)
        for (const auto& [control, value] : heard.values)
            if (isTakenIn(control, heard.news))
                now.emplace_hint(now.end(), control, value);
    for (const auto& [control, hand] : hands) {
        const auto held = hand.lock();
        if (held->value)
            now[control] = *held->value;
        else
            now.erase(control);
    }
    return now;
}

bool HeardControls::update(const Moment& moment)
{
    look(moment);
    auto now = shownNow(moment.playCommand);
    if (now == shown)
        return false;
    shown = std::move(now);
    return true;
}

void HeardControls::followSong(std::shared_ptr<const Song> now)
{
    const auto before = std::exchange(song, std::move(now));
    // Undo can take an instrument away while a hand is still on a button that was for it.
    std::erase_if(hands, [this](const auto& hand) { return !isIn(*song, hand.first); });
    std::erase_if(shown, [this](const auto& each) { return !isIn(*song, each.first); });
    if (!before || before == song || (!isPlaying && shown.empty()))
        return;
    forEachInView([&](std::size_t control) {
        if (storedIn(*before, control) != storedIn(*song, control))
            changedByHand(control);
    });
}

void HeardControls::changedByHand(const ControlName& name)
{
    if (const auto control = automated::numberOf(name))
        changedByHand(*control);
}

/// The engine hears of it a moment later, and what it has worked out before that still has to be heard. None of that
/// counts for this control any more.
void HeardControls::changedByHand(std::size_t control)
{
    byHand[control] = {.songs = engine.songsSent(), .commands = engine.commandsSent()};
    shown.erase(control);
    if (const auto found = hands.find(control); found != hands.end())
        if (const auto held = found->second.lock())
            held->value.reset();
}

void HeardControls::forgetLooks()
{
    waiting = {};
    heard = {};
    seen.reset();
}

void HeardControls::forget()
{
    forgetLooks();
    isPlaying = false;
    byHand.clear();
    hands.clear();
    shown.clear();
}

void HeardControls::changeSongs(std::shared_ptr<const Song> now, bool isPlayingNow)
{
    forget();
    song = std::move(now); // Or all that is different in it would look like a change by hand.
    view = {};
    isPlaying = isPlayingNow;
}

const Song* HeardControls::over(const std::shared_ptr<const Song>& original) const
{
    if (shown.empty()) {
        copy = {};
        return nullptr;
    }
    if (copy.of != original)
        copy = {.of = original, .song = std::make_shared<Song>(*original), .values = {}};
    if (copy.values == shown)
        return copy.song.get();
    copy.song->tracks = original->tracks;
    copy.song->trackGroups = original->trackGroups;
    copy.song->masterVolume = original->masterVolume;
    copy.song->effects = original->effects;
    copy.song->masterEffects = original->masterEffects;
    std::optional<std::size_t> restored;
    for (const auto& [control, value] : copy.values) {
        if (control >= automated::firstOfTracks || !isIn(*original, control))
            break; // They come in the order of their numbers, so the next ones are not in it either.
        const auto instrument = automated::Setting::from(control).instrument;
        if (std::exchange(restored, instrument) != instrument)
            copy.song->instruments[instrument] = original->instruments[instrument];
    }
    for (const auto& [control, value] : shown) // What the song has no place for is not heard either.
        std::ignore = setControl(automated::nameOf(control), automated::toStore(control, value)).change(*copy.song);
    copy.values = shown;
    return copy.song.get();
}

bool HeardControls::isChanged(const ControlName& name) const
{
    const auto control = automated::numberOf(name);
    const auto& values = engine.heardValues();
    return control && isTakenIn(*control, values.news()) && values.at(*control).has_value();
}

} // namespace iconsequence
