#include "SongIcons.h"
#include "SongPreview.h"
#include "SynthRules.h"

namespace iconsequence {

namespace {
constexpr size_t mostIcons = 120; // On a sharp screen, one takes about 300 KB.
}

SongIcons::SongIcons(Disk& disk)
    : tools(std::make_shared<const Tools>(disk, soundRulesOf(controlTable()), songs::digitShapes()))
{
}

void SongIcons::want(std::vector<SongBrowser::Row> songs, int newSide, float newPixelsInUnit)
{
    wanted = std::move(songs);
    side = newSide;
    pixelsInUnit = newPixelsInUnit;
    if (icons.size() > mostIcons)
        std::erase_if(icons, [this](const auto& icon) {
            return std::ranges::find(wanted, icon.first, &SongBrowser::Row::path) == wanted.end();
        });
    drawNext();
}

const juce::Image* SongIcons::find(const SongBrowser::Row& song) const
{
    const auto found = icons.find(song.path);
    return found != icons.end() ? &found->second.picture : nullptr;
}

void SongIcons::startAgain()
{
    reading.forget();
    wanted.clear();
    std::erase_if(icons, [](const auto& icon) { return !icon.second.picture.isValid(); });
}

bool SongIcons::isThere(const SongBrowser::Row& song) const
{
    const auto found = icons.find(song.path);
    return found != icons.end() && found->second.changed == song.changed && found->second.side == side;
}

void SongIcons::drawNext()
{
    if (reading.isWaiting() || side <= 0)
        return;
    const auto next = std::ranges::find_if(wanted, [this](const auto& song) { return !isThere(song); });
    if (next == wanted.end())
        return;
    reading.ask([toUse = tools, song = next->path, pixels = side, inUnit = pixelsInUnit] {
                    return draw(*toUse, song, pixels, inUnit);
                },
                [this, song = *next, pixels = side](const juce::Image& picture) {
                    icons.insert_or_assign(song.path, Icon{song.changed, pixels, picture});
                    drawNext();
                    onNewIcon();
                });
}

juce::Image SongIcons::draw(const Tools& tools, const std::filesystem::path& song, int side, float pixelsInUnit)
{
    const auto shown = lookAtSong(tools.disk, song, tools.rules).song;
    if (shown == nullptr || shown->order.empty())
        return {};
    const auto columns = static_cast<int>(shown->order.size());
    return songs::songPicture(*shown, songs::songPictureLayout(columns, side, pixelsInUnit), tools.digits);
}

} // namespace iconsequence
