#include "CompressorPicture.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr int roomForDecibels = 34, roomForTimes = 17;
constexpr int barWidth = 56, besideBar = 12, aboveBar = 19;
constexpr float mostInBar = 24; // In decibels.
constexpr int wordHeight = 16;

juce::String inTenths(float decibels)
{
    const auto rounded = std::round(static_cast<double>(decibels) * 10) / 10;
    const auto sign = rounded > 0   ? juce::String{"+"}
                      : rounded < 0 ? juce::String::charToString(0x2212)
                                    : juce::String{};
    return sign + juce::String(std::abs(rounded), 1) + " dB";
}
} // namespace

juce::String loudestInWords(const std::optional<SquashHistory::Loudest>& loudest)
{
    return loudest ? "Loudest before " + inTenths(loudest->before) + ", after " + inTenths(loudest->after)
                   : juce::String{};
}

CompressorPicture::CompressorPicture(const SquashHistory& historyToShow, const EffectSetting& threshold)
    : history(historyToShow), line(threshold)
{
    setTitle("Sound in the compressor");
    setOpaque(true);
    addAndMakeVisible(line);
}

void CompressorPicture::show(const Compressor& compressor)
{
    line.showAmount(compressor.threshold.value());
    line.setAlpha(compressor.isOn ? 1.0f : 0.5f);
}

void CompressorPicture::soundMoved()
{
    repaint(getLocalBounds().withLeft(roomForDecibels));
}

juce::Rectangle<int> CompressorPicture::plot() const
{
    return getLocalBounds()
        .withTrimmedLeft(roomForDecibels)
        .withTrimmedBottom(roomForTimes)
        .withTrimmedRight(barWidth + besideBar);
}

juce::Rectangle<int> CompressorPicture::bar() const
{
    return getLocalBounds().removeFromRight(barWidth).withTrimmedTop(aboveBar).withTrimmedBottom(roomForTimes);
}

void CompressorPicture::resized()
{
    line.setBounds(plot());
}

void CompressorPicture::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    line.mouseWheelMove(event.getEventRelativeTo(&line), wheel);
}

float CompressorPicture::yOf(float decibels) const
{
    const auto area = plot().toFloat();
    return area.getY() + LoudnessScale::below(decibels, area.getHeight());
}

float CompressorPicture::barAt(float squashed) const
{
    const auto area = bar().toFloat();
    return area.getY() + area.getHeight() * std::min(squashed, mostInBar) / mostInBar;
}

void CompressorPicture::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::panel);
    g.setColour(look::fixed::meterGround);
    g.fillRect(plot());
    paintSound(g);
    paintScale(g);
    paintUnderPlot(g);
    paintBar(g);
}

void CompressorPicture::paintSound(juce::Graphics& g) const
{
    const auto area = plot().toFloat();
    const auto under = area.getBottom() + 1; // So that silence leaves no line.
    const auto& pieces = history.pieces();
    const auto widthOfPiece = area.getWidth() / static_cast<float>(pieces.size() - 1);
    const auto xOf = [&](size_t piece) { return area.getX() + static_cast<float>(piece) * widthOfPiece; };

    juce::Path stays, squashed;
    stays.startNewSubPath(area.getX(), under);
    std::vector<float> bottomOfSquashed;
    bottomOfSquashed.reserve(pieces.size());
    for (size_t number = 0; number < pieces.size(); ++number) {
        constexpr float widestGap = 1.5f; // A dark line between the two, which are then two things for every eye.
        const auto& piece = pieces[number];
        const auto before = inDecibels(piece.before);
        const auto top = std::min(under, yOf(before)), bottom = std::min(under, yOf(before - piece.squashed));
        if (number == 0)
            squashed.startNewSubPath(xOf(number), top);
        else
            squashed.lineTo(xOf(number), top);
        stays.lineTo(xOf(number), bottom + std::min(widestGap, bottom - top));
        bottomOfSquashed.push_back(bottom);
    }
    stays.lineTo(area.getRight(), under);
    stays.closeSubPath();
    for (size_t number = pieces.size(); number-- > 0;)
        squashed.lineTo(xOf(number), bottomOfSquashed[number]);
    squashed.closeSubPath();

    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(plot());
    g.setColour(look::fixed::soundLeft);
    g.fillPath(stays);
    g.setColour(look::fixed::squashed);
    g.fillPath(squashed);
}

void CompressorPicture::paintScale(juce::Graphics& g) const
{
    const auto area = plot().toFloat();
    g.setColour(look::fixed::meterMark.withAlpha(0.12f));
    for (const int decibels : {0, -6, -12, -24})
        g.fillRect(area.withHeight(1).withY(yOf(static_cast<float>(decibels))));

    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const auto beside = [&](const juce::String& text, float middle) {
        const juce::Rectangle<float> place{0, middle - wordHeight / 2.0f, area.getX() - 5, wordHeight};
        g.drawText(text, place, juce::Justification::centredRight, false);
    };
    beside("dB", wordHeight / 2.0f);
    for (const int decibels : {0, -6, -12, -24})
        beside(gainText(2 * decibels).upToFirstOccurrenceOf(".", false, false), yOf(static_cast<float>(decibels)));
}

void CompressorPicture::paintUnderPlot(juce::Graphics& g) const
{
    const auto area = plot();
    const auto row = getLocalBounds().removeFromBottom(roomForTimes);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    for (int ago = 1; ago < SquashHistory::seconds; ++ago) {
        const int middle = area.getRight() - area.getWidth() * ago / SquashHistory::seconds;
        g.drawText(juce::String(ago) + " s ago", row.withX(middle - 30).withWidth(60), juce::Justification::centred,
                   false);
    }
    g.drawText("now", row.withRight(area.getRight()), juce::Justification::centredRight, false);
    g.drawText("Squashed", row.withLeft(bar().getX() - besideBar), juce::Justification::centredRight, false);
    g.setColour(look::colour::text);
    g.drawText(loudestInWords(history.loudest()), row.withLeft(area.getX()), juce::Justification::centredLeft, false);
}

void CompressorPicture::paintBar(juce::Graphics& g) const
{
    const auto area = bar().toFloat();
    const auto most = history.mostSquashed();
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(inTenths(-most), getLocalBounds().withLeft(plot().getRight()).withHeight(aboveBar - 1),
               juce::Justification::centredRight, false);

    g.setColour(look::fixed::meterGround);
    g.fillRect(area);
    g.setColour(look::fixed::squashed);
    g.fillRect(area.withBottom(barAt(history.squashedNow())));
    constexpr float thicknessOfMost = 2, widthOfMark = 7;
    if (most > 0)
        g.fillRect(area.withHeight(thicknessOfMost).withY(barAt(most) - thicknessOfMost / 2));
    g.setColour(look::fixed::meterMark.withAlpha(0.5f));
    for (const float decibels : {6.0f, 12.0f, 18.0f})
        g.fillRect(area.withLeft(area.getRight() - widthOfMark).withHeight(1).withY(barAt(decibels)));
    g.setColour(look::colour::divider);
    g.drawRect(area, 1.0f);
}

// For people who do not see it. It changes all the time, so it is put into words only when somebody asks.
juce::String CompressorPicture::inWords()
{
    return "Threshold " + line.getTextFromValue(line.getValue()) + ", squashed by up to " +
           juce::String(juce::roundToInt(history.mostSquashed())) + " dB in the last second";
}

std::unique_ptr<juce::AccessibilityHandler> CompressorPicture::createAccessibilityHandler()
{
    class Reader final : public juce::AccessibilityHandler {
    public:
        explicit Reader(CompressorPicture& pictureToRead)
            : AccessibilityHandler(pictureToRead, juce::AccessibilityRole::image), picture(pictureToRead)
        {
        }
        juce::String getDescription() const override { return picture.inWords(); }

    private:
        CompressorPicture& picture;
    };
    return std::make_unique<Reader>(*this);
}

} // namespace iconsequence::mixer
