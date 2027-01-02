#include "SoundOrder.h"
#include "ToText.h"
#include "synth/voices/SoundScore.h"

namespace iconsequence {

namespace {
constexpr auto orderMode = "presetOrder.mode";

juce::String orderKey(const SoundFolder& folder)
{
    return "presetOrder." + SoundOrder::folderKey(folder);
}

juce::String favoriteKey(const SoundFolder& folder)
{
    return "presetFavorites." + SoundOrder::folderKey(folder);
}
} // namespace

SoundOrder::SoundOrder(juce::PropertySet& store) : settings(store)
{
    const auto saved = settings.getValue(orderMode);
    selected = saved == "sound" ? Mode::sound : saved == "az" ? Mode::alphabetic : Mode::custom;
}

void SoundOrder::select(Mode mode)
{
    selected = mode;
    settings.setValue(orderMode, mode == Mode::sound ? "sound" : mode == Mode::alphabetic ? "az" : "custom");
}

juce::String SoundOrder::folderKey(const SoundFolder& folder)
{
    return (folder.kind == SoundFolder::Kind::own ? "own." : "factory.") + toText(folder.name);
}

void SoundOrder::arrange(const SoundFolder& folder, std::vector<PresetList::Entry>& entries)
{
    favorites.clear();
    if (folder.kind == SoundFolder::Kind::song)
        return;

    const auto key = orderKey(folder);
    const auto own = folder.kind == SoundFolder::Kind::own;
    if (own || selected == Mode::custom) {
        const auto saved = juce::StringArray::fromLines(settings.getValue(key));
        if (!own && folder.name.empty() && saved.isEmpty())
            bySound(folder, entries);
        std::map<juce::String, int> rank;
        for (int i = 0; i < saved.size(); ++i)
            rank.emplace(saved[i], i);
        const auto position = [&](const auto& entry) {
            const auto found = rank.find(toText(entry.sound->name));
            return found == rank.end() ? (own ? -1 : saved.size()) : found->second;
        };
        if (!saved.isEmpty())
            std::ranges::stable_sort(entries, {}, position);
        names.clear();
        for (const auto& entry : entries)
            names.add(toText(entry.sound->name));
        if (own && names != saved)
            settings.setValue(key, names.joinIntoString("\n"));
    }
    if (selected == Mode::alphabetic)
        std::ranges::stable_sort(entries, [](const auto& a, const auto& b) {
            return toText(a.sound->name).compareIgnoreCase(toText(b.sound->name)) < 0;
        });
    if (selected == Mode::sound && (own || folder.name.empty()))
        bySound(folder, entries);

    favorites = juce::StringArray::fromLines(settings.getValue(favoriteKey(folder)));
    if (favorites.isEmpty())
        return;
    std::map<juce::String, int> priority;
    for (int i = 0; i < favorites.size(); ++i)
        priority.emplace(favorites[i], selected == Mode::custom ? i : 0);
    std::ranges::stable_sort(entries, {}, [&](const auto& entry) {
        const auto found = priority.find(toText(entry.sound->name));
        return found == priority.end() ? favorites.size() : found->second;
    });
}

void SoundOrder::toggleFavorite(const SoundFolder& folder, const juce::String& name)
{
    if (isFavorite(name))
        favorites.removeString(name);
    else
        favorites.add(name);
    settings.setValue(favoriteKey(folder), favorites.joinIntoString("\n"));
}

void SoundOrder::swap(const SoundFolder& folder, const juce::String& first, const juce::String& second)
{
    const auto starred = isFavorite(first);
    if (starred != isFavorite(second))
        return;
    auto& group = starred ? favorites : names;
    const auto a = group.indexOf(first);
    const auto b = group.indexOf(second);
    if (selected != Mode::custom || a < 0 || b < 0 || a == b)
        return;
    group.strings.swap(a, b);
    settings.setValue(starred ? favoriteKey(folder) : orderKey(folder), group.joinIntoString("\n"));
}

void SoundOrder::bySound(const SoundFolder& folder, std::vector<PresetList::Entry>& entries)
{
    const auto key = folderKey(folder);
    auto& cache = scores[key];
    std::vector<Instrument> missing;
    for (const auto& entry : entries) {
        const auto& sound = *entry.sound;
        const auto found = cache.find(sound.name);
        if (found == cache.end() || found->second.sound != sound) {
#if defined(__EMSCRIPTEN__)
            // The browser has no worker threads. Yield between notes.
            cache.insert_or_assign(sound.name, Scored{sound, std::round(100 * soundScore(sound))});
            juce::Timer::callAfterDelay(1, scoresReady);
            return;
#else
            if (worker && worker->isRunning())
                return;
            missing.push_back(sound);
            if (missing.size() == 16)
                break;
#endif
        }
    }
    if (missing.empty()) {
        std::ranges::stable_sort(entries, [&](const auto& a, const auto& b) {
            const auto left = cache.at(a.sound->name).score;
            const auto right = cache.at(b.sound->name).score;
            return left == right && a.isOwn() ? a.sound->name < b.sound->name : left < right;
        });
        return;
    }
#if !defined(__EMSCRIPTEN__)
    if (!worker)
        worker.emplace();
    worker->run([batch = std::move(missing)] {
        std::vector<Scored> results;
        for (const auto& item : batch)
            results.push_back({item, std::round(100 * soundScore(item))});
        return results;
    }, [this, key](std::vector<Scored> batch) {
        for (auto& item : batch) {
            const auto name = item.sound.name;
            scores[key].insert_or_assign(name, std::move(item));
        }
        scoresReady();
    });
#endif
}

} // namespace iconsequence
