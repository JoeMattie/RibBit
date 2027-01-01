#include "Surface.h"
extern juce::Component& rootComponent();
static Surface& surface()
{
    static Surface instance{rootComponent()};
    return instance;
}
extern "C" {
[[clang::export_name("resize")]] void resize(int w, int h)
{
    surface().resize(w, h);
}
[[clang::export_name("paint")]] const unsigned char* paint()
{
    return surface().paint();
}
[[clang::export_name("pointer")]] void pointer(int phase, float x, float y, double ms)
{
    surface().pointer(static_cast<Surface::Phase>(phase), {x, y}, juce::Time{static_cast<juce::int64>(ms)});
}
}
