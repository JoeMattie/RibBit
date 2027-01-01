#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

class Surface {
public:
    explicit Surface(juce::Component& component) : root(component) {}
    void resize(int width, int height) { root.setSize(width, height); }

    const unsigned char* paint()
    {
        const auto image = root.createComponentSnapshot(root.getLocalBounds());
        pixels.resize(static_cast<size_t>(image.getWidth()) * image.getHeight() * 4);
        // PageView is opaque, so its JUCE software snapshot stores packed RGB.
        const juce::Image::BitmapData data(image, juce::Image::BitmapData::readOnly);
        auto* out = pixels.data();
        for (int y = 0; y < image.getHeight(); ++y) {
            const auto* row = reinterpret_cast<const juce::PixelRGB*>(data.getLinePointer(y));
            for (int x = 0; x < image.getWidth(); ++x) {
                const auto& c = row[x];
                *out++ = c.getRed();
                *out++ = c.getGreen();
                *out++ = c.getBlue();
                *out++ = 255;
            }
        }
        return pixels.data();
    }

private:
    juce::Component& root;
    std::vector<unsigned char> pixels;
};
