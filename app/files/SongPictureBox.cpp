#include "SongPictureBox.h"
#include "../grid/RaisedKey.h"

namespace iconsequence {

namespace {
constexpr int frameAndSpace = 4; // On each side of the picture

juce::Image drawn(const Song& song, int side, float pixelsInUnit, const songs::DigitShapes& digits)
{
    const auto columns = static_cast<int>(song.order.size());
    return songs::songPicture(song, songs::songPictureLayout(columns, side, pixelsInUnit), digits);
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
    constexpr int side = 936;
    constexpr float pixelsInUnit = 2;
    return [shown = song, digitsToUse = digits] { return drawn(shown, side, pixelsInUnit, digitsToUse); };
}

void SongPictureBox::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    g.setColour(look::colour::divider);
    g.drawRect(getLocalBounds());

    const auto area = getLocalBounds().reduced(frameAndSpace);
    const auto pixels = grid::Pixels::under(*this, g);
    // Only whole pixels. Rounding may have made it smaller by a hair.
    const auto side = static_cast<int>(static_cast<float>(area.getWidth()) * pixels.perUnit + 0.01f);
    draw(side, pixels.perUnit);
    if (!picture.isValid())
        return;
    // It begins on a whole pixel, so that it stays sharp.
    const auto corner = (pixels.origin + area.getPosition().toFloat() * pixels.perUnit).roundToInt().toFloat();
    const auto size = static_cast<float>(side) / static_cast<float>(picture.getWidth()); // 1, or still the old one
    g.drawImageTransformed(
        picture, juce::AffineTransform::scale(size).translated(corner - pixels.origin).scaled(1.0f / pixels.perUnit));
}

// Only one at a time. When it is there, paint() comes back for what has changed meanwhile.
void SongPictureBox::draw(int side, float pixelsInUnit)
{
    if (song.order.empty() || side <= 0 || drawing.isWaiting() || (side == sideAskedFor && !isOutdated))
        return;
    sideAskedFor = side;
    isOutdated = false;
    drawing.ask(
        [shown = song, side, pixelsInUnit, digitsToUse = digits] {
            return drawn(shown, side, pixelsInUnit, digitsToUse);
        },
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
