#include "prx/libcairo/libcairo.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace {

constexpr int CairoFormatArgb32 = 0;
constexpr int CairoStatusNullPointer = 7;
constexpr int CairoExtendPad = 3;
constexpr int CairoFilterBilinear = 4;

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

std::uint32_t PixelAt(CairoSurface* surface, int x, int y) {
    cairo_surface_flush(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    std::uint32_t pixel = 0;
    std::memcpy(&pixel, data + y * stride + x * 4, sizeof(pixel));
    return pixel;
}

void TestArcAndInFill() {
    CairoSurface* surface = cairo_image_surface_create(CairoFormatArgb32, 32, 32);
    CairoContext* cr = cairo_create(surface);

    cairo_arc(cr, 16.0, 16.0, 10.0, 0.0, 6.283185307179586);
    assert(cairo_in_fill(cr, 16.0, 16.0) != 0);
    assert(cairo_in_fill(cr, 1.0, 1.0) == 0);
    assert(cairo_in_fill(nullptr, 16.0, 16.0) == 0);

    cairo_new_path(cr);
    cairo_arc_negative(cr, 16.0, 16.0, 8.0, 6.283185307179586, 0.0);
    assert(cairo_in_fill(cr, 16.0, 16.0) != 0);
    assert(cairo_in_fill(cr, 2.0, 2.0) == 0);

    cairo_destroy(cr);
    cairo_surface_destroy(surface);
}

void TestGradientPatterns() {
    CairoSurface* surface = cairo_image_surface_create(CairoFormatArgb32, 16, 16);
    CairoContext* cr = cairo_create(surface);

    CairoPattern* linear = cairo_pattern_create_linear(0.0, 0.0, 16.0, 0.0);
    assert(linear != nullptr);
    assert(cairo_pattern_reference(linear) == linear);
    cairo_pattern_add_color_stop_rgba(linear, 0.0, 1.0, 0.0, 0.0, 1.0);
    cairo_pattern_add_color_stop_rgba(linear, 1.0, 0.0, 0.0, 1.0, 1.0);
    cairo_pattern_set_extend(linear, CairoExtendPad);
    cairo_pattern_set_filter(linear, CairoFilterBilinear);
    CairoMatrix matrix{1.0, 0.0, 0.0, 1.0, 0.0, 0.0};
    cairo_pattern_set_matrix(linear, &matrix);

    cairo_set_source(cr, linear);
    cairo_paint(cr);
    assert(PixelAt(surface, 0, 8) != PixelAt(surface, 15, 8));
    cairo_pattern_destroy(linear);
    cairo_pattern_destroy(linear);

    CairoPattern* radial = cairo_pattern_create_radial(8.0, 8.0, 0.0, 8.0, 8.0, 8.0);
    assert(radial != nullptr);
    cairo_pattern_add_color_stop_rgba(radial, 0.0, 0.0, 1.0, 0.0, 1.0);
    cairo_pattern_add_color_stop_rgba(radial, 1.0, 0.0, 0.0, 0.0, 1.0);
    cairo_set_source(cr, radial);
    cairo_paint(cr);
    const std::uint32_t center = PixelAt(surface, 8, 8);
    assert(((center >> 8) & 0xffu) > 200u);
    cairo_pattern_destroy(radial);

    assert(cairo_pattern_reference(nullptr) == nullptr);
    cairo_pattern_destroy(nullptr);
    cairo_device_destroy(nullptr);
    cairo_glyph_free(nullptr);
    RequireUnsupported([] { cairo_pattern_set_extend(nullptr, CairoExtendPad); });
    RequireUnsupported([] { cairo_pattern_set_matrix(nullptr, nullptr); });
    RequireUnsupported([] {
        CairoGlyph g{0, 0.0, 0.0};
        int count = 0;
        CairoGlyph* out = nullptr;
        cairo_scaled_font_text_to_glyphs(nullptr, 0.0, 0.0, "a", 1, &out, &count, nullptr, nullptr, nullptr);
        cairo_scaled_font_glyph_extents(nullptr, &g, 1, nullptr);
    });
    RequireUnsupported([] { cairo_scaled_font_get_font_options(nullptr, nullptr); });
    assert(CairoStatusNullPointer == 7);

    cairo_destroy(cr);
    cairo_surface_destroy(surface);
}

}

int main() {
    TestArcAndInFill();
    TestGradientPatterns();
    return 0;
}
