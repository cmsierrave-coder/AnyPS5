#include "prx/libcairo/libcairo.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <stdexcept>

extern "C" {
#ifdef _WIN32
void _cairo_mutex_initialize();
#endif
void* aps5_cairo_image_surface_create(int, int, int);
void aps5_cairo_surface_destroy(void*);
void* aps5_cairo_toy_font_face_create(const char*, int, int);
void aps5_cairo_font_face_destroy(void*);
void* aps5_cairo_font_options_create();
void aps5_cairo_font_options_set_antialias(void*, int);
void aps5_cairo_font_options_destroy(void*);
void* aps5_cairo_scaled_font_create(void*, const CairoMatrix*, const CairoMatrix*, void*);
void aps5_cairo_scaled_font_destroy(void*);
}

namespace {

constexpr int CairoFormatArgb32 = 0;
constexpr int CairoStatusSuccess = 0;
constexpr int CairoStatusNullPointer = 7;

template<typename Func>
void RequireUnsupported(Func&& fn) {
    bool threw = false;
    try {
        fn();
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw);
}

}

int main() {
#ifdef _WIN32
    _cairo_mutex_initialize();
#endif
    void* surface = aps5_cairo_image_surface_create(CairoFormatArgb32, 64, 32);
    CairoContext* cr = cairo_create(static_cast<CairoSurface*>(surface));

    void* toyFace = aps5_cairo_toy_font_face_create("", 0, 0);
    CairoMatrix fontMatrix{14.0, 0.0, 0.0, 14.0, 0.0, 0.0};
    CairoMatrix ctm{1.0, 0.0, 0.0, 1.0, 0.0, 0.0};
    void* nativeOptions = aps5_cairo_font_options_create();
    aps5_cairo_font_options_set_antialias(nativeOptions, CAIRO_ANTIALIAS_GRAY);
    auto* scaledFont = static_cast<CairoScaledFont*>(
        aps5_cairo_scaled_font_create(toyFace, &fontMatrix, &ctm, nativeOptions));
    assert(scaledFont != nullptr);

    cairo_set_scaled_font(cr, scaledFont);

    cairo_font_options_t* queried = cairo_font_options_create();
    cairo_scaled_font_get_font_options(scaledFont, queried);
    assert(cairo_font_options_get_antialias(queried) == CAIRO_ANTIALIAS_GRAY);
    cairo_font_options_destroy(queried);

    CairoGlyph* glyphs = nullptr;
    int numGlyphs = 0;
    int clusterFlags = -1;
    assert(cairo_scaled_font_text_to_glyphs(scaledFont, 4.0, 20.0, "Hello", 5, &glyphs, &numGlyphs, nullptr, nullptr,
                                            &clusterFlags) == CairoStatusSuccess);
    assert(numGlyphs == 5);
    assert(glyphs != nullptr);
    assert(clusterFlags == 0);

    CairoTextExtents glyphExtents{};
    cairo_scaled_font_glyph_extents(scaledFont, glyphs, numGlyphs, &glyphExtents);
    assert(glyphExtents.x_advance > 0.0);

    CairoGlyph stackGlyphs[8]{};
    CairoGlyph* reusedPtr = stackGlyphs;
    int reusedCount = 8;
    assert(cairo_scaled_font_text_to_glyphs(scaledFont, 0.0, 10.0, "Hi", 2, &reusedPtr, &reusedCount, nullptr, nullptr,
                                            nullptr) == CairoStatusSuccess);
    assert(reusedPtr == stackGlyphs);
    assert(reusedCount == 2);

    assert(cairo_scaled_font_text_to_glyphs(scaledFont, 0.0, 0.0, "Hi", 2, nullptr, nullptr, nullptr, nullptr,
                                            nullptr) == CairoStatusNullPointer);
    RequireUnsupported([stackGlyphs] {
        cairo_glyph_free(reinterpret_cast<cairo_glyph_t*>(const_cast<CairoGlyph*>(stackGlyphs)));
    });
    cairo_glyph_free(reinterpret_cast<cairo_glyph_t*>(glyphs));

    aps5_cairo_scaled_font_destroy(scaledFont);
    aps5_cairo_font_options_destroy(nativeOptions);
    aps5_cairo_font_face_destroy(toyFace);
    cairo_destroy(cr);
    aps5_cairo_surface_destroy(surface);
    return 0;
}
