#include "PedalPicture.h"

namespace iconsequence::mixer {

namespace {
constexpr size_t sizesToKeep = 3; // The smallest has one pixel for each page unit.

juce::Image read(PedalPicture::File file)
{
    const auto image = juce::ImageFileFormat::loadFrom(file.data, static_cast<size_t>(file.size));
    jassert(image.isValid());
    return juce::SoftwareImageType{}.convert(image.convertedToFormat(juce::Image::ARGB));
}

juce::Image cutOut(juce::Image colours, const juce::Image& mask)
{
    jassert(colours.getBounds() == mask.getBounds());
    using juce::PixelARGB;
    juce::Image::BitmapData pixels{colours, juce::Image::BitmapData::readWrite};
    const juce::Image::BitmapData shows{mask, juce::Image::BitmapData::readOnly};
    for (int y = 0; y < pixels.height; ++y) {
        auto* pixel = pixels.getLinePointer(y);
        const auto* shown = shows.getLinePointer(y);
        for (int x = 0; x < pixels.width; ++x, pixel += pixels.pixelStride, shown += shows.pixelStride) {
            const int opacity = shown[PixelARGB::indexR];
            for (const auto part : {PixelARGB::indexR, PixelARGB::indexG, PixelARGB::indexB})
                pixel[part] = static_cast<juce::uint8>((pixel[part] * opacity + 127) / 255);
            pixel[PixelARGB::indexA] = static_cast<juce::uint8>(opacity);
        }
    }
    return colours;
}
} // namespace

juce::Image halfOf(const juce::Image& image)
{
    juce::Image half{juce::Image::ARGB, image.getWidth() / 2, image.getHeight() / 2, false, juce::SoftwareImageType{}};
    const juce::Image::BitmapData from{image, juce::Image::BitmapData::readOnly};
    juce::Image::BitmapData to{half, juce::Image::BitmapData::writeOnly};
    for (int y = 0; y < to.height; ++y) {
        const auto* above = from.getLinePointer(2 * y);
        const auto* below = from.getLinePointer(2 * y + 1);
        auto* line = to.getLinePointer(y);
        // The colours are stored multiplied with the opacity, so that a mean of the bytes is right for all four.
        for (int x = 0; x < to.width; ++x, above += 8, below += 8, line += 4)
            for (int part = 0; part < 4; ++part)
                line[part] = static_cast<juce::uint8>(
                    (above[part] + above[part + 4] + below[part] + below[part + 4] + 2) / 4);
    }
    return half;
}

PedalPicture::PedalPicture(File png, juce::Point<float> pointToUse) : colours(png), point(pointToUse) {}

PedalPicture::PedalPicture(File jpeg, File maskToUse) : colours(jpeg), mask(maskToUse) {}

void PedalPicture::omitColumn(int x, int width, int below, int lowerX)
{
    cut = Cut{x * pixelsPerUnit, width * pixelsPerUnit, below * pixelsPerUnit, lowerX * pixelsPerUnit};
}

const juce::Image& PedalPicture::sizeFor(float pixelsForUnit) const
{
    if (sizes.empty()) {
        sizes.push_back(mask.data == nullptr ? read(colours) : cutOut(read(colours), read(mask)));
        if (cut) {
            auto& body = sizes.front();
            const int width = body.getWidth() - cut->width;
            const int split = cut->below == 0 ? body.getHeight() : cut->below;
            body.moveImageSection(cut->x, 0, cut->x + cut->width, 0, width - cut->x, split);
            if (split < body.getHeight())
                body.moveImageSection(cut->lowerX, split, cut->lowerX + cut->width, split,
                                      width - cut->lowerX, body.getHeight() - split);
            body = body.getClippedImage({0, 0, width, body.getHeight()});
        }
        while (sizes.size() < sizesToKeep)
            sizes.push_back(halfOf(sizes.back()));
        for (auto& image : sizes)
            image = juce::NativeImageType{}.convert(image); // Windows would do it again each time it is drawn.
    }
    size_t choice = 0;
    for (auto smaller = pixelsPerUnit / 2.0f; choice + 1 < sizes.size() && smaller >= pixelsForUnit; smaller /= 2)
        ++choice;
    return sizes[choice];
}

void PedalPicture::draw(juce::Graphics& g, juce::Point<float> where, float opacity) const
{
    const auto& full = sizeFor(pixelsPerUnit);
    const auto& image = sizeFor(g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto shrunk = static_cast<float>(full.getWidth()) / static_cast<float>(image.getWidth());
    const juce::Graphics::ScopedSaveState asBefore{g};
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(opacity);
    g.drawImageTransformed(image, juce::AffineTransform::scale(shrunk / pixelsPerUnit).translated(where - point));
}

} // namespace iconsequence::mixer
