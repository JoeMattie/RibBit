#include "core/support/Text.h"
#include "songfile/format/AutomationRules.h"
#include "songfile/format/CleanText.h"
#include "songfile/format/DrawnWaveText.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/JsonWriter.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/WaveNames.h"

#include <algorithm>
#include <set>
#include <utility>

namespace iconsequence {

namespace {

std::string finishedText(const std::string& text, int mostCharacters)
{
    return std::string(firstCharacters(validText(text), mostCharacters));
}

/// Settings that the app does not know are all kept as JSON, however they got into the song.
UnknownValue asUnknown(const ControlValue& value)
{
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        return {withoutSpaces(unknown->json)};
    if (const auto* wave = std::get_if<DrawnWave>(&value))
        return {drawnWaveText(*wave)};
    JsonWriter json;
    if (const auto* number = std::get_if<double>(&value))
        json.number(*number);
    else
        json.text(validText(std::get<std::string>(value)));
    std::string text = std::move(json).take();
    text.pop_back(); // the line break at the end
    return {std::move(text)};
}

void finishPatterns(Song& song)
{
    std::set<PatternId> played;
    for (const Column& column : song.order)
        for (const auto& pattern : column.patterns)
            if (pattern)
                played.insert(*pattern);
    std::erase_if(song.patterns, [&](const Pattern& pattern) {
        return !played.contains(pattern.id) && pattern == Pattern{.id = pattern.id};
    });
    std::set<PatternId> present;
    for (const Pattern& pattern : song.patterns)
        present.insert(pattern.id);
    for (const PatternId id : played)
        if (!present.contains(id))
            song.patterns.push_back({.id = id});
    std::ranges::sort(song.patterns, {}, &Pattern::id);
}

/// A change of the wrong kind can only come from a mistake in the app. It must not become another one.
void finishAutomation(Song& song, const SoundRules& rules)
{
    const auto isWrong = [&](const auto& change) {
        const SettingRule* rule = ruleForControl(change.first, rules);
        return rule && !isOfRightKind(*rule, change.second);
    };
    for (Pattern& pattern : song.patterns)
        for (auto& [position, note] : pattern.automation) {
            std::erase_if(note.changes, isWrong);
            for (auto& [control, value] : note.changes) {
                if (const SettingRule* rule = ruleForControl(control, rules))
                    makeFit(*rule, value);
                else
                    value = asUnknown(value);
                if (auto* choice = std::get_if<std::string>(&value))
                    *choice = validText(*choice);
            }
        }
}

void finishSettings(SoundSettings& settings, const SoundRules& rules)
{
    for (auto& [id, value] : settings) {
        auto* wave = std::get_if<DrawnWave>(&value);
        if (wave)
            wave->name = finishedText(wave->name, DrawnWave::longestName);
        if (!rules.find(id) && !(wave && id == drawnWaveSetting && knowsDrawnWaves(rules)))
            value = asUnknown(value);
    }
    for (const SettingRule& rule : rules.settings) {
        const auto [setting, added] = settings.try_emplace(rule.id, rule.startingValue);
        if (!added)
            makeFit(rule, setting->second);
        if (auto* choice = std::get_if<std::string>(&setting->second))
            *choice = validText(*choice);
        if (lacksDrawnWave(settings, rules, rule))
            setting->second = rule.startingValue;
    }
    finishWidth(settings, rules);
}

} // namespace

Instrument finishedSound(Instrument sound, const SoundRules& rules)
{
    sound.name = finishedText(sound.name, longestInstrumentName);
    finishSettings(sound.controls, rules);
    if (hasOtherOscillators(sound)) {
        const SoundRules rulesOfOthers = rulesOfOscillator(rules);
        for (SoundSettings& oscillator : sound.otherOscillators)
            if (!oscillator.empty())
                finishSettings(oscillator, rulesOfOthers);
    }
    return sound;
}

Song finishedSong(Song song, const SoundRules& rules)
{
    song.name = finishedText(song.name, longestSongName);
    song.author = finishedText(song.author, longestAuthor);
    song.comment = finishedText(song.comment, longestComment);
    for (SoundOrigin& origin : song.origins.value) {
        origin.name = finishedText(origin.name, longestInstrumentName);
        origin.state = finishedText(origin.state, longestSoundState);
    }
    for (Instrument& instrument : song.instruments)
        instrument = finishedSound(std::move(instrument), rules);
    for (Instrument& sound : song.savedSounds)
        sound = finishedSound(std::move(sound), rules);
    finishPatterns(song);
    finishAutomation(song, rules);
    storeTrackInstruments(song); // Another program can have written other numbers. They would not count anyway.
    return song;
}

} // namespace iconsequence
