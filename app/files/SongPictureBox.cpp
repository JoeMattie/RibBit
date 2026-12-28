#include "SongPictureBox.h"
#include "SharpSquare.h"

namespace iconsequence {

namespace {
constexpr int frameAndSpace = 4; // On each side of the picture

juce::Image drawn(const Song& song, int side, float pixelsInUnit, const songs::DigitShapes& digits,
                  const look::Palette& palette)
{
    const auto columns = static_cast<int>(song.order.size());
    return songs::songPicture(song, songs::songPictureLayout(columns, side, pixelsInUnit), digits, palette);
}
} // namespace

SongPictureBox::SongPictureBox()
{
    setTitle("Picture of the song");
    setInterceptsMouseClicks(false, false);
}

void SongPictureBox::show(const Song& newSong)
{
    auto shown = newSong;
    shown.name.clear();
    shown.author.clear();
    shown.comment.clear();
    if (shown == song)
        return;
    song = std::move(shown);
    isOutdated = true;
    repaint();
}

void SongPictureBox::showNothing()
{
    song = {};
    picture = {};
    drawing.forget();
    repaint();
}

std::function<juce::Image()> SongPictureBox::drawingForFile() const
{
    return [shown = song, digitsToUse = digits, palette = look::palette()] {
        return songs::songPictureForFile(shown, digitsToUse, *palette);
    };
}

void SongPictureBox::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::behindSongPicture);
    g.setColour(look::colour::divider);
    g.drawRect(getLocalBounds());

    const SharpSquare square{*this, g, getLocalBounds().reduced(frameAndSpace)};
    draw(square.side, square.pixelsInUnit);
    square.draw(g, picture);
}

// Only one at a time. When it is there, paint() comes back for what has changed meanwhile.
void SongPictureBox::draw(int side, float pixelsInUnit)
{
    if (song.order.empty() || side <= 0 || drawing.isWaiting() || (side == sideAskedFor && !isOutdated))
        return;
    sideAskedFor = side;
    isOutdated = false;
    drawing.ask([shown = song, side, pixelsInUnit, digitsToUse = digits,
                 palette = look::palette()] { return drawn(shown, side, pixelsInUnit, digitsToUse, *palette); },
                [this](const juce::Image& newPicture) {
                    picture = newPicture;
                    repaint();
                });
}

std::unique_ptr<juce::AccessibilityHandler> SongPictureBox::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence
