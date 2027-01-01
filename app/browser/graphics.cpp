#include <juce_graphics/juce_graphics.cpp>

namespace juce {
namespace {
constexpr int size = 96, em = 1024, origin = 8, baseline = 72, scale = em / 64;
std::array<uint8_t, size * size> coverage;

struct Run {
    int left, right, top;
};
struct Glyph {
    int advance;
    std::vector<Run> runs;
};
struct Alphabet {
    explicit Alphabet(TypefaceVerticalMetrics m) : metrics(m) {}
    std::map<unsigned, unsigned> indices;
    std::vector<Glyph> glyphs{1}; // Glyph zero is reserved for missing characters.
    TypefaceVerticalMetrics metrics;
};

// Design-unit metrics from Helvetica Neue Regular, Bold and Menlo Regular.
// Move the regular baseline down without changing line height. JUCE rounds
// software glyph positions differently from Core Graphics at small sizes.
constexpr float baselineShift = 0.05f;
Alphabet letters[] = {Alphabet{{0.952f + baselineShift, 0.213f - baselineShift, 0.028f}},
                      Alphabet{{0.975f, 0.217f, 0.029f}},
                      Alphabet{{1901.f / 2048, 483.f / 2048, 0}}};

hb_bool_t nominal(hb_font_t*, void* data, hb_codepoint_t code, hb_codepoint_t* glyph, void*)
{
    const auto& indices = static_cast<Alphabet*>(data)->indices;
    const auto it = indices.find(code);
    if (it == indices.end())
        return false;
    *glyph = it->second;
    return true;
}

hb_position_t advance(hb_font_t*, void* data, hb_codepoint_t glyph, void*)
{
    return static_cast<Alphabet*>(data)->glyphs.at(glyph).advance;
}

hb_bool_t draw(hb_font_t*, void* data, hb_codepoint_t glyph, hb_draw_funcs_t* pen, void* path, void*)
{
    hb_draw_state_t state = HB_DRAW_STATE_DEFAULT;
    for (const auto& run : static_cast<Alphabet*>(data)->glyphs.at(glyph).runs) {
        hb_draw_move_to(pen, path, &state, run.left, run.top);
        hb_draw_line_to(pen, path, &state, run.right, run.top);
        hb_draw_line_to(pen, path, &state, run.right, run.top - scale);
        hb_draw_line_to(pen, path, &state, run.left, run.top - scale);
        hb_draw_close_path(pen, path, &state);
    }
    return true;
}

class BrowserTypeface final : public Typeface {
    static TypefaceNativeOptions options(Alphabet& alphabet)
    {
        HbFace face{hb_face_builder_create(), IncrementRef::no};
        hb_face_set_upem(face.get(), em);
        hb_face_set_glyph_count(face.get(), alphabet.glyphs.size());
        HbFont font{hb_font_create(face.get()), IncrementRef::no};
        HbFontFuncs funcs{hb_font_funcs_create(), IncrementRef::no};
        hb_font_funcs_set_nominal_glyph_func(funcs.get(), nominal, nullptr, nullptr);
        hb_font_funcs_set_glyph_h_advance_func(funcs.get(), advance, nullptr, nullptr);
        hb_font_funcs_set_draw_glyph_or_fail_func(funcs.get(), draw, nullptr, nullptr);
        hb_font_set_funcs(font.get(), funcs.get(), &alphabet, nullptr);
        return {std::move(font), alphabet.metrics};
    }
    unsigned index;
    Native native;

public:
    explicit BrowserTypeface(unsigned i)
        : Typeface(i == 2 ? "monospace" : "sans-serif", i == 1 ? "Bold" : "Regular"),
          index(i), native(options(letters[i]))
    {
    }
    const Native* getNativeDetails() const override { return &native; }
    Ptr cloneWithVariableSettings(Span<const FontVariableSetting>) const override { return new BrowserTypeface(index); }
    Ptr createSystemFallback(const String&, const String&) const override { return {}; }
};
Typeface::Ptr regular, heavyFace, mono;
} // namespace

extern "C" [[clang::export_name("glyphBuffer")]] uint8_t* glyphBuffer()
{
    return coverage.data();
}
extern "C" [[clang::export_name("addGlyph")]] void addGlyph(unsigned index, unsigned code, int width)
{
    auto& alphabet = letters[index];
    alphabet.indices.emplace(code, alphabet.glyphs.size());
    auto& glyph = alphabet.glyphs.emplace_back();
    glyph.advance = width;
    for (int y = 0; y < size; ++y) {
        int start = -1;
        for (int x = 0; x <= size; ++x) {
            if (x < size && coverage[y * size + x] >= 128) {
                if (start < 0)
                    start = x;
            } else if (start >= 0) {
                glyph.runs.push_back({(start - origin) * scale, (x - origin) * scale, (baseline - y) * scale});
                start = -1;
            }
        }
    }
}
extern "C" [[clang::export_name("finishFonts")]] bool finishFonts()
{
    for (auto& alphabet : letters)
        for (auto c : std::string_view{"0123456789ABCDEFG#-"})
            if (!alphabet.indices.contains(c) || alphabet.glyphs[alphabet.indices.at(c)].runs.empty())
                return false;
    regular = new BrowserTypeface(0);
    heavyFace = new BrowserTypeface(1);
    mono = new BrowserTypeface(2);
    return true;
}
Typeface::Ptr Font::Native::getDefaultPlatformTypefaceForFont(const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultMonospacedFontName())
        return mono;
    return f.isBold() ? heavyFace : regular;
}
Typeface::Ptr Typeface::createFromFontImpl(const Font& f)
{
    return Font::Native::getDefaultPlatformTypefaceForFont(f);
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
