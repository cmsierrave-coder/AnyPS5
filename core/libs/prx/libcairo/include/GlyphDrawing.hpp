#pragma once

#include "SceTypes.hpp"
#include "prx/libcairo/include/Context.hpp"

#include <cstdint>

struct CairoScaledFont;

struct CairoGlyph {
    std::uint64_t index;
    double x;
    double y;
};

bool FreeCairoGlyphAllocation(void* glyphs);

extern "C" {

void APS5_VABI cairo_show_glyphs(CairoContext* context, const CairoGlyph* glyphs, int numGlyphs);
void APS5_VABI cairo_glyph_path(CairoContext* context, const CairoGlyph* glyphs, int numGlyphs);
int APS5_VABI cairo_scaled_font_text_to_glyphs(CairoScaledFont* scaledFont, double x, double y, const char* utf8,
                                               int utf8Len, CairoGlyph** glyphs, int* numGlyphs, void* clusters,
                                               int* numClusters, int* clusterFlags);

}
