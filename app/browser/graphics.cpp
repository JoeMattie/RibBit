#include <juce_graphics/juce_graphics.cpp>

namespace juce {
class BrowserTypeface final : public Typeface {
    static TypefaceVerticalMetrics metrics(hb_font_t* font)
    {
        hb_font_extents_t bounds{};
        hb_font_get_h_extents(font, &bounds);
        const float units = static_cast<float>(hb_face_get_upem(hb_font_get_face(font)));
        return {bounds.ascender / units, -bounds.descender / units, bounds.line_gap / units};
    }
    static TypefaceNativeOptions options(HbFont f)
    {
        // JUCE divides portable extents by units per em. Keep the face in design units.
        const auto m = metrics(f.get());
        return {std::move(f), m};
    }
    Native native;

public:
    explicit BrowserTypeface(hb_face_t* face)
        : Typeface(Native::getTypefaceName(face), Native::getTypefaceStyle(face)),
          native(options(HbFont{hb_font_create(face), IncrementRef::no}))
    {
    }
    const Native* getNativeDetails() const override { return &native; }
    Ptr cloneWithVariableSettings(Span<const FontVariableSetting>) const override
    {
        return new BrowserTypeface(hb_font_get_face(native.getFont()));
    }
    Ptr createSystemFallback(const String&, const String&) const override { return {}; }
};
static Typeface::Ptr regular, heavyFace;
static Typeface::Ptr loadFace(const char* bytes, unsigned n, unsigned index)
{
    auto* blob = hb_blob_create(bytes, n, HB_MEMORY_MODE_DUPLICATE, nullptr, nullptr);
    auto* face = hb_face_create(blob, index);
    hb_blob_destroy(blob);
    Typeface::Ptr result;
    if (hb_face_get_glyph_count(face) > 0)
        result = new BrowserTypeface(face);
    hb_face_destroy(face);
    return result;
}
extern "C" [[clang::export_name("loadFont")]] int loadFont(const char* bytes, unsigned n, unsigned index, int heavy)
{
    auto& target = heavy ? heavyFace : regular;
    auto face = loadFace(bytes, n, index);
    if (!face || face->getName() != "Helvetica Neue" || face->getStyle() != (heavy ? "Bold" : "Regular"))
        return 0;
    target = std::move(face);
    return 1;
}
Typeface::Ptr Font::Native::getDefaultPlatformTypefaceForFont(const Font& f)
{
    return f.isBold() && heavyFace ? heavyFace : regular;
}
Typeface::Ptr Typeface::createFromFontImpl(const Font& f)
{
    return f.isBold() && heavyFace ? heavyFace : regular;
}
Typeface::Ptr Typeface::createFromDataImpl(Span<const std::byte> data)
{
    return loadFace(reinterpret_cast<const char*>(data.data()), data.size(), 0);
}
Typeface::Ptr Typeface::findSystemTypeface()
{
    return regular;
}
} // namespace juce
