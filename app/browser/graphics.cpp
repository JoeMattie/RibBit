#include <juce_graphics/juce_graphics.cpp>

namespace juce {
namespace {
constexpr int size = 80, em = 64, origin = 4, baseline = 60;
std::array<uint8_t, size * size> coverage;

struct Run {
    int left, right, top;
};
struct Glyph {
    int advance;
    std::vector<Run> runs;
};
using Alphabet = std::array<Glyph, 128>;
Alphabet letters[2];

hb_bool_t nominal(hb_font_t*, void*, hb_codepoint_t code, hb_codepoint_t* glyph, void*)
{
    if (code < 32 || code > 126)
        return false;
    *glyph = code;
    return true;
}

hb_position_t advance(hb_font_t*, void* data, hb_codepoint_t glyph, void*)
{
    return static_cast<Alphabet*>(data)->at(glyph).advance;
}

hb_bool_t draw(hb_font_t*, void* data, hb_codepoint_t glyph, hb_draw_funcs_t* pen, void* path, void*)
{
    hb_draw_state_t state = HB_DRAW_STATE_DEFAULT;
    for (const auto& run : static_cast<Alphabet*>(data)->at(glyph).runs) {
        hb_draw_move_to(pen, path, &state, run.left, run.top);
        hb_draw_line_to(pen, path, &state, run.right, run.top);
        hb_draw_line_to(pen, path, &state, run.right, run.top - 1);
        hb_draw_line_to(pen, path, &state, run.left, run.top - 1);
        hb_draw_close_path(pen, path, &state);
    }
    return true;
}

class BrowserTypeface final : public Typeface {
    static TypefaceNativeOptions options(Alphabet& alphabet)
    {
        HbFace face{hb_face_builder_create(), IncrementRef::no};
        hb_face_set_upem(face.get(), em);
        hb_face_set_glyph_count(face.get(), alphabet.size());
        HbFont font{hb_font_create(face.get()), IncrementRef::no};
        HbFontFuncs funcs{hb_font_funcs_create(), IncrementRef::no};
        hb_font_funcs_set_nominal_glyph_func(funcs.get(), nominal, nullptr, nullptr);
        hb_font_funcs_set_glyph_h_advance_func(funcs.get(), advance, nullptr, nullptr);
        hb_font_funcs_set_draw_glyph_or_fail_func(funcs.get(), draw, nullptr, nullptr);
        hb_font_set_funcs(font.get(), funcs.get(), &alphabet, nullptr);
        return {std::move(font), {0.93f, 0.24f, 0}};
    }
    bool bold;
    Native native;

public:
    explicit BrowserTypeface(bool heavy)
        : Typeface("sans-serif", heavy ? "Bold" : "Regular"), bold(heavy), native(options(letters[heavy]))
    {
    }
    const Native* getNativeDetails() const override { return &native; }
    Ptr cloneWithVariableSettings(Span<const FontVariableSetting>) const override { return new BrowserTypeface(bold); }
    Ptr createSystemFallback(const String&, const String&) const override { return {}; }
};
Typeface::Ptr regular, heavyFace;
} // namespace

extern "C" [[clang::export_name("glyphBuffer")]] uint8_t* glyphBuffer()
{
    return coverage.data();
}
extern "C" [[clang::export_name("addGlyph")]] void addGlyph(bool bold, unsigned code, int width)
{
    auto& glyph = letters[bold].at(code);
    glyph.advance = width;
    glyph.runs.clear();
    for (int y = 0; y < size; ++y) {
        int start = -1;
        for (int x = 0; x <= size; ++x) {
            if (x < size && coverage[y * size + x] >= 128) {
                if (start < 0)
                    start = x;
            } else if (start >= 0) {
                glyph.runs.push_back({start - origin, x - origin, baseline - y});
                start = -1;
            }
        }
    }
}
extern "C" [[clang::export_name("finishFonts")]] bool finishFonts()
{
    for (auto& alphabet : letters)
        for (auto c : std::string_view{"0123456789ABCDEFG#-"})
            if (alphabet[c].runs.empty())
                return false;
    regular = new BrowserTypeface(false);
    heavyFace = new BrowserTypeface(true);
    return true;
}
Typeface::Ptr Font::Native::getDefaultPlatformTypefaceForFont(const Font& f)
{
    return f.isBold() ? heavyFace : regular;
}
Typeface::Ptr Typeface::createFromFontImpl(const Font& f)
{
    return f.isBold() ? heavyFace : regular;
}
Typeface::Ptr Typeface::createFromDataImpl(Span<const std::byte>)
{
    return {};
}
Typeface::Ptr Typeface::findSystemTypeface()
{
    return regular;
}
} // namespace juce
