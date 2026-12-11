# libcairo

## change [Glyph.cpp](../../../core/libs/prx/libcairo/Glyph.cpp)

- [Glyph.cpp](../../../core/libs/prx/libcairo/Glyph.cpp) and [GlyphDrawing.cpp](../../../core/libs/prx/libcairo/GlyphDrawing.cpp) implement `cairo_scaled_font_text_to_glyphs` (throwing on non-null `clusters` because `cairo_text_cluster_free` is absent) and `cairo_glyph_free` against an internal allocation registry; foreign non-null glyph arrays still throw through `NotImplemented_nid_no_patch`. Unverified on a console.

## add Functional

- [Context.cpp](../../../core/libs/prx/libcairo/Context.cpp), [SurfacePattern.cpp](../../../core/libs/prx/libcairo/SurfacePattern.cpp), [ScaledFont.cpp](../../../core/libs/prx/libcairo/ScaledFont.cpp), [ContextFontOptions.cpp](../../../core/libs/prx/libcairo/ContextFontOptions.cpp) and [FontOptions.cpp](../../../core/libs/prx/libcairo/FontOptions.cpp) - `cairo_arc`, `cairo_arc_negative`, `cairo_in_fill`, `cairo_device_destroy`, `cairo_set_scaled_font`, linear and radial pattern functions (`cairo_pattern_create_linear`, `cairo_pattern_create_radial`, `cairo_pattern_add_color_stop_rgba`, `cairo_pattern_reference`, `cairo_pattern_destroy`, `cairo_pattern_set_extend`, `cairo_pattern_set_matrix`, `cairo_pattern_set_filter`), `cairo_scaled_font_get_font_options` and `cairo_scaled_font_glyph_extents` forward to bundled Cairo 1.18.0 with guest pointer validation; console behavior is unmeasured.

# libSceFreeTypeOt

## change AVEEb57HhUw

- [Export.cpp](../../../core/libs/prx/libSceFreeTypeOt/Export.cpp) implements `FT_Glyph_Stroke`, forwards `73vg+nRH68g` (`FT_GlyphSlot_Embolden`), `wBKAYO7yEXw` (`FT_GlyphSlot_Oblique`), `avLzN0tTxLI` (`FT_Glyph_Get_CBox`), `OeNH41MA2Vs` (`FT_Open_Face`), and delegates `AVEEb57HhUw` (`FT_Glyph_Transform`), `BBRhYfYBDgU` (`FT_Glyph_StrokeBorder`), `c1nbr8oSWlg` (`FT_Glyph_To_Bitmap`) and `yrtsLmTfa48` (`FT_New_Library`, bridging guest `GuestMemoryRec` allocators) to [libSceFreeType](../../../core/libs/prx/libSceFreeType/Export.cpp) on bundled FreeType 2.15.0; console equivalence and the remaining unknown-signature stubs remain unverified.

# libSceJxr

## change [Factories](../../../core/libs/prx/libSceJxr/Export.cpp)

- [Factories](../../../core/libs/prx/libSceJxr/Export.cpp) (libSceJxr) follow [JXRGlue.c](https://github.com/4creators/jxrlib/blob/f7521879862b9085318e814c6157490dd9dbbdb4/jxrgluelib/JXRGlue.c#L334-L480) with LP64 layouts of `PKFactory`, `PKCodecFactory` and `PKFormatConverter`; console layouts, slot order and the ignored `uVersion` are unverified except that `PKCodecFactory` is 40 bytes with `Release` at offset 0x20, as reported by BunnyFl from the firmware 13.42 disassembly of `PKCreateCodecFactory`. `PKFactory::CreateStreamFromFilename`, `PKCodecFactory_CreateDecoderFromFile`, `PKFormatConverter_EnumConversions`, `PKImageDecode_Create_WMP` ([GlueHelpers.cpp](../../../core/libs/prx/libSceJxr/src/GlueHelpers.cpp)) and `PKImageEncode_Create_WMP` ([ImageEncode.cpp](../../../core/libs/prx/libSceJxr/src/ImageEncode.cpp)) bridge guest SysV ABI calls and `Jxr::Stream` callbacks to bundled `jxrlib`. Null or unreadable arguments throw `std::invalid_argument`. Closes when: the console's factory structures are disassembled or measured on a PS5

## change [WriteWS_File, ReadWS_File, SetPosWS_File, GetPosWS_File and EOSWS_File](../../../core/libs/prx/libSceJxr/src/FileStream.cpp)

- [WriteWS_File, ReadWS_File, SetPosWS_File, GetPosWS_File and EOSWS_File](../../../core/libs/prx/libSceJxr/src/FileStream.cpp) (libSceJxr) together with private helpers `CreateStreamFromFilename_nid_no_patch` and `CloseWS_File_nid_no_patch` follow the `FILE*` `WMPStream` in [jxrlib strcodec.c](https://github.com/4creators/jxrlib/blob/f7521879862b9085318e814c6157490dd9dbbdb4/image/sys/strcodec.c#L266-L352) on the LP64 layout in `Stream.hpp` through guest libc `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell` and `feof`; null stream or output pointers throw `std::invalid_argument`. Console equivalence is unverified. Closes when: compared with the console's libSceJxr.
