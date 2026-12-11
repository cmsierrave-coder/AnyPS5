#include "prx/libSceFreeTypeOt/libSceFreeTypeOt.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

constexpr std::uint32_t OutlineFormat = 0x6f75746cu;
constexpr std::uint32_t BitmapFormat = 0x62697473u;
constexpr int OutlineOwnerFlag = 1;

struct MemoryStats {
    int allocs = 0;
    int frees = 0;
    int reallocs = 0;
};

void* APS5_VABI TestAlloc(FreeType::GuestMemoryRec* mem, std::int64_t size) {
    ++static_cast<MemoryStats*>(mem->user)->allocs;
    return std::malloc(static_cast<std::size_t>(size > 0 ? size : 1));
}

void APS5_VABI TestFree(FreeType::GuestMemoryRec* mem, void* block) {
    if (block) ++static_cast<MemoryStats*>(mem->user)->frees;
    std::free(block);
}

void* APS5_VABI TestRealloc(FreeType::GuestMemoryRec* mem, std::int64_t, std::int64_t newSize, void* block) {
    ++static_cast<MemoryStats*>(mem->user)->reallocs;
    return std::realloc(block, static_cast<std::size_t>(newSize > 0 ? newSize : 1));
}

}

int main() {
    MemoryStats stats{};
    FreeType::GuestMemoryRec memory{&stats, &TestAlloc, &TestFree, &TestRealloc};
    FreeType::GuestLibrary* library = nullptr;
    assert(sceFreeTypeOtNewLibrary_nid_no_patch(nullptr, &library) != 0);
    assert(sceFreeTypeOtNewLibrary_nid_no_patch(&memory, &library) == 0);
    assert(library != nullptr);
    assert(stats.allocs >= 1);

    FT_Add_Default_Modules_nid_postfix(library);
    FreeType::GuestFaceRec* face = nullptr;
    assert(sceFreeTypeOtOpenFace_nid_no_patch(library, nullptr, 0, &face) != 0);

    sceFreeTypeOtGlyphSlotEmbolden_nid_no_patch(nullptr);
    sceFreeTypeOtGlyphSlotOblique_nid_no_patch(nullptr);

    FreeType::GuestOutline triangle{};
    assert(FT_Outline_New_nid_postfix(library, 4, 1, &triangle) == 0);
    triangle.points[0] = {0, 0};
    triangle.points[1] = {640, 0};
    triangle.points[2] = {640, 640};
    triangle.points[3] = {0, 640};
    std::memset(triangle.tags, 1, 4);
    triangle.contours[0] = 3;
    triangle.flags = OutlineOwnerFlag;

    FreeType::GuestGlyphSlotRec slot{};
    slot.library = library;
    slot.format = OutlineFormat;
    slot.advance = {768, 0};
    slot.outline = triangle;

    FreeType::GuestGlyphRec* glyph = nullptr;
    assert(FT_Get_Glyph_nid_postfix(&slot, &glyph) == 0);
    assert(glyph != nullptr);
    assert(glyph->format == OutlineFormat);
    assert(glyph->advance.x == 768 * 1024);
    assert(FT_Outline_Done_nid_postfix(library, &triangle) == 0);

    FreeType::GuestMatrix scale{2 * 65536, 0, 0, 2 * 65536};
    FreeType::GuestVector delta{128, 64};
    assert(sceFreeTypeOtGlyphTransform_nid_no_patch(glyph, &scale, &delta) == 0);
    assert(glyph->advance.x == 1536 * 1024);

    FreeType::GuestBBox cbox{};
    sceFreeTypeOtGlyphGetCBox_nid_no_patch(glyph, 0, &cbox);
    assert(cbox.xMin == 128 && cbox.yMin == 64);
    assert(cbox.xMax == 1408 && cbox.yMax == 1344);

    void* stroker = nullptr;
    assert(FT_Stroker_New_nid_postfix(library, &stroker) == 0);
    FT_Stroker_Set_nid_postfix(stroker, 64, 0, 0, 131072);

    FreeType::GuestGlyphRec* kept = glyph;
    assert(FT_Glyph_Stroke_nid_postfix(&kept, stroker, 0) == 0);
    assert(kept != nullptr && kept != glyph);
    FreeType::GuestBBox strokedBox{};
    sceFreeTypeOtGlyphGetCBox_nid_no_patch(kept, 0, &strokedBox);
    assert(strokedBox.xMin < cbox.xMin && strokedBox.xMax > cbox.xMax);

    assert(sceFreeTypeOtGlyphStrokeBorder_nid_no_patch(&kept, stroker, 1, 1) == 0);
    assert(kept != nullptr);

    FreeType::GuestGlyphRec* bitmapGlyph = kept;
    assert(sceFreeTypeOtGlyphToBitmap_nid_no_patch(&bitmapGlyph, 0, nullptr, 1) == 0);
    assert(bitmapGlyph != nullptr);
    assert(bitmapGlyph->format == BitmapFormat);
    const auto* asBitmap = reinterpret_cast<const FreeType::GuestBitmapGlyphRec*>(bitmapGlyph);
    assert(asBitmap->bitmap.width > 0 && asBitmap->bitmap.rows > 0);

    FreeType::GuestGlyphRec* sameBitmap = bitmapGlyph;
    assert(sceFreeTypeOtGlyphToBitmap_nid_no_patch(&sameBitmap, 0, nullptr, 1) == 0);
    assert(sameBitmap == bitmapGlyph);

    FT_Done_Glyph_nid_postfix(bitmapGlyph);
    FT_Done_Glyph_nid_postfix(glyph);
    FT_Stroker_Done_nid_postfix(stroker);
    assert(FT_Done_FreeType_nid_postfix(library) == 0);
    assert(stats.frees >= stats.allocs);
    return 0;
}
