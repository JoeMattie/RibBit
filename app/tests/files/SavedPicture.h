#pragma once

#include "app.h"

#include "songs/SongPicture.h"

namespace iconsequence::test {

// Whether the file is the whole picture of the song, as the SONG window shows it on a sharp screen.
inline bool isPictureOf(const Song& song, const juce::File& file)
{
    constexpr int side = 936;
    const auto layout = songs::songPictureLayout(static_cast<int>(song.order.size()), side, 2);
    const auto expected = songs::songPicture(song, layout, songs::digitShapes(), *look::palette());
    const auto saved = juce::PNGImageFormat::loadFrom(file);
    if (saved.getBounds() != expected.getBounds())
        return false;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
            if (saved.getPixelAt(x, y) != expected.getPixelAt(x, y))
                return false;
    return true;
}

} // namespace iconsequence::test
