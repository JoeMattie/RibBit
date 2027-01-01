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
        auto* out = pixels.data();
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x) {
                const auto c = image.getPixelAt(x, y);
                *out++ = c.getRed();
                *out++ = c.getGreen();
                *out++ = c.getBlue();
                *out++ = c.getAlpha();
            }
        return pixels.data();
    }

    enum class Phase { down, drag, up };
    void pointer(Phase phase, juce::Point<float> p, juce::Time time)
    {
        using Source = juce::MouseInputSource;
        if (phase == Phase::down) {
            start = p;
            pressed = time;
        }
        const juce::MouseEvent event{juce::Desktop::getInstance().getMainMouseSource(),
                                     p,
                                     juce::ModifierKeys::leftButtonModifier,
                                     Source::defaultPressure,
                                     Source::defaultOrientation,
                                     Source::defaultRotation,
                                     Source::defaultTiltX,
                                     Source::defaultTiltY,
                                     &root,
                                     &root,
                                     time,
                                     start,
                                     pressed,
                                     1,
                                     p != start};
        switch (phase) {
        case Phase::down:
            root.mouseDown(event);
            break;
        case Phase::drag:
            root.mouseDrag(event);
            break;
        case Phase::up:
            root.mouseUp(event);
            break;
        }
    }

private:
    juce::Component& root;
    juce::Point<float> start;
    juce::Time pressed;
    std::vector<unsigned char> pixels;
};
