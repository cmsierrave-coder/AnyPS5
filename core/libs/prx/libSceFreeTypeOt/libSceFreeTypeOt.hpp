#pragma once

#include "prx/libSceFreeTypeOt/include/Stream.hpp"
#include "prx/libSceFreeType/include/Api.hpp"
#include "prx/libSceFreeTypeOt/include/Bitmap.hpp"
#include "prx/libSceFreeTypeOt/include/Calc.hpp"
#include "prx/libSceFreeTypeOt/include/GlyphSlot.hpp"
#include "prx/libSceFreeTypeOt/include/Memory.hpp"
#include "prx/libSceFreeTypeOt/include/Outline.hpp"
#include "prx/libSceFreeTypeOt/include/OutlineTransform.hpp"
#include "prx/libSceFreeTypeOt/include/Polar.hpp"
#include "prx/libSceFreeTypeOt/include/Raccess.hpp"
#include "prx/libSceFreeTypeOt/include/SizeMetrics.hpp"
#include "prx/libSceFreeTypeOt/include/System.hpp"

extern "C" {
void APS5_VABI sceFreeTypeOtGlyphSlotEmbolden_nid_no_patch(FreeType::GuestGlyphSlotRec* slot);
void APS5_VABI sceFreeTypeOtGlyphSlotOblique_nid_no_patch(FreeType::GuestGlyphSlotRec* slot);
void APS5_VABI sceFreeTypeOtGlyphGetCBox_nid_no_patch(FreeType::GuestGlyphRec* glyph, std::uint32_t mode, FreeType::GuestBBox* box);
int APS5_VABI FT_Glyph_Stroke_nid_postfix(FreeType::GuestGlyphRec** pglyph, void* stroker, std::uint8_t destroy);
int APS5_VABI sceFreeTypeOtGlyphStrokeBorder_nid_no_patch(FreeType::GuestGlyphRec** pglyph, void* stroker, std::uint8_t inside, std::uint8_t destroy);
int APS5_VABI sceFreeTypeOtGlyphToBitmap_nid_no_patch(FreeType::GuestGlyphRec** theGlyph, std::int32_t renderMode, const FreeType::GuestVector* origin, std::uint8_t destroy);
int APS5_VABI sceFreeTypeOtGlyphTransform_nid_no_patch(FreeType::GuestGlyphRec* glyph, const FreeType::GuestMatrix* matrix, const FreeType::GuestVector* delta);
int APS5_VABI sceFreeTypeOtNewLibrary_nid_no_patch(FreeType::GuestMemoryRec* memory, FreeType::GuestLibrary** alibrary);
int APS5_VABI sceFreeTypeOtOpenFace_nid_no_patch(FreeType::GuestLibrary* library, const FreeType::GuestOpenArgs* args, std::int64_t faceIndex, FreeType::GuestFaceRec** aface);
int APS5_VABI FT_Set_Debug_Hook_nid_postfix();
int APS5_VABI FT_Trace_Get_Count_nid_no_patch();
const char* APS5_VABI FT_Trace_Get_Name_nid_no_patch(int idx);
void APS5_VABI FT_Stroker_ExportForward_nid_no_patch(void* stroker, FreeType::GuestOutline* outline);
}
