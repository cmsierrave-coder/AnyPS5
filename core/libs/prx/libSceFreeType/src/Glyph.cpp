#include "prx/libSceFreeType/include/Api.hpp"
#include "prx/libSceFreeType/include/GuestObjects.hpp"
#include "prx/libc/include/General.hpp"
#include "prx/libc/include/GuestArena.hpp"

#include FT_GLYPH_H
#include FT_STROKER_H

#include <algorithm>
#include <bit>
#include <limits>
#include <mutex>
#include <unordered_map>
#include <utility>

using namespace FreeType;

namespace {

template <typename TTarget, typename TSource> TTarget Count(TSource value, const char* function) {
    if (!std::in_range<TTarget>(value)) NotImplemented_nid_no_patch(function);
    return static_cast<TTarget>(value);
}

struct Glyph {
    GuestOutlineGlyphRec outline{};
    GuestBitmapGlyphRec bitmap{};
    GuestLibrary* library = nullptr;
    bool isBitmap = false;
    std::unique_ptr<FT_GlyphRec, decltype(&FT_Done_Glyph)> host{nullptr, &FT_Done_Glyph};
    std::vector<GuestVector> points;

    GuestGlyphRec* Root() { return isBitmap ? &bitmap.root : &outline.root; }

    void Publish(const GuestOutline& source, const char* function) {
        *Root() = {library, host->clazz, static_cast<std::uint32_t>(host->format), {host->advance.x, host->advance.y}};
        if (isBitmap) {
            const auto* native = reinterpret_cast<FT_BitmapGlyph>(host.get());
            bitmap.left = native->left;
            bitmap.top = native->top;
            const auto& image = native->bitmap;
            bitmap.bitmap = {image.rows, image.width, image.pitch, image.buffer, image.num_grays, image.pixel_mode, image.palette_mode, image.palette};
        } else {
            const auto& native = reinterpret_cast<FT_OutlineGlyph>(host.get())->outline;
            std::copy_n(source.points, points.size(), points.begin());
            outline.outline = {Count<std::uint16_t>(native.n_contours, function), Count<std::uint16_t>(native.n_points, function),
                               points.empty() ? nullptr : points.data(), reinterpret_cast<unsigned char*>(native.tags),
                               reinterpret_cast<std::uint16_t*>(native.contours), native.flags};
        }
    }
};

std::mutex glyphMutex;
std::unordered_map<GuestGlyphRec*, std::unique_ptr<Glyph>> glyphs;

FT_Vector Advance(const GuestVector& advance) {
    constexpr std::int64_t limit = 0x200000;
    return {static_cast<FT_Pos>(std::clamp(advance.x, -limit, limit)), static_cast<FT_Pos>(std::clamp(advance.y, -limit, limit))};
}

bool ValidAdvance(const GuestVector& advance) {
    return advance.x > -0x200000 && advance.x < 0x200000 && advance.y > -0x200000 && advance.y < 0x200000;
}

FT_Bitmap Bitmap(const GuestBitmap& bitmap) {
    return {bitmap.rows, bitmap.width, bitmap.pitch, bitmap.buffer, bitmap.num_grays, bitmap.pixel_mode, bitmap.palette_mode, bitmap.palette};
}

struct Outline {
    FT_Outline native{};
    std::vector<FT_Vector> points;

    Outline(const GuestOutline& outline, const char* function) {
        native = {Count<decltype(native.n_contours)>(outline.n_contours, function), Count<decltype(native.n_points)>(outline.n_points, function), nullptr,
                  reinterpret_cast<decltype(native.tags)>(outline.tags), reinterpret_cast<decltype(native.contours)>(outline.contours), outline.flags};
        if (outline.n_contours > outline.n_points) return;
        points.resize(outline.n_points);
        native.points = points.empty() ? nullptr : points.data();
    }
};

Glyph& Find(GuestGlyphRec* glyph, const char* function, bool requireLibrary = true) {
    const auto found = glyphs.find(glyph);
    if (found == glyphs.end()) NotImplemented_nid_no_patch(function);
    auto& owner = *found->second;
    if ((requireLibrary && glyph->library != owner.library) || glyph->clazz != owner.host->clazz) NotImplemented_nid_no_patch(function);
    return owner;
}

Glyph& Register(GuestLibrary* library, bool isBitmap, std::size_t pointCount) {
    auto owner = std::make_unique<Glyph>();
    owner->library = library;
    owner->isBitmap = isBitmap;
    owner->points.resize(pointCount);
    auto* address = owner->Root();
    return *glyphs.emplace(address, std::move(owner)).first->second;
}

template <typename THost> THost HostFixedOrPos(std::int64_t value, const char* function) {
    if (!std::in_range<THost>(value)) NotImplemented_nid_no_patch(function);
    return static_cast<THost>(value);
}

void PublishFromHost(Glyph& target, const char* function) {
    *target.Root() = {target.library, target.host->clazz, static_cast<std::uint32_t>(target.host->format),
                      {target.host->advance.x, target.host->advance.y}};
    if (target.isBitmap) {
        const auto* native = reinterpret_cast<FT_BitmapGlyph>(target.host.get());
        target.bitmap.left = native->left;
        target.bitmap.top = native->top;
        const auto& image = native->bitmap;
        target.bitmap.bitmap = {image.rows, image.width, image.pitch, image.buffer, image.num_grays,
                                image.pixel_mode, image.palette_mode, image.palette};
    } else {
        const auto& native = reinterpret_cast<FT_OutlineGlyph>(target.host.get())->outline;
        target.points.resize(static_cast<std::size_t>(native.n_points));
        for (std::size_t i = 0; i < target.points.size(); ++i) {
            target.points[i] = {native.points[i].x, native.points[i].y};
        }
        target.outline.outline = {Count<std::uint16_t>(native.n_contours, function),
                                  Count<std::uint16_t>(native.n_points, function),
                                  target.points.empty() ? nullptr : target.points.data(),
                                  reinterpret_cast<unsigned char*>(native.tags),
                                  reinterpret_cast<std::uint16_t*>(native.contours),
                                  native.flags};
    }
}

void SyncHostFromGuest(Glyph& owner, const char* function) {
    const GuestVector advance = owner.Root()->advance;
    owner.host->advance = {HostFixedOrPos<FT_Pos>(advance.x, function), HostFixedOrPos<FT_Pos>(advance.y, function)};
    if (owner.isBitmap) return;
    auto& native = reinterpret_cast<FT_OutlineGlyph>(owner.host.get())->outline;
    const auto& outline = owner.outline.outline;
    const auto nPoints = static_cast<std::size_t>(native.n_points);
    if (nPoints != outline.n_points) NotImplemented_nid_no_patch(function);
    if (nPoints != 0) {
        if (!outline.points) NotImplemented_nid_no_patch(function);
        std::vector<GuestVector> guestPoints(nPoints);
        if (!GuestCopyIn_nid_no_patch(guestPoints.data(), outline.points, guestPoints.size() * sizeof(GuestVector))) {
            NotImplemented_nid_no_patch(function);
        }
        for (std::size_t i = 0; i < nPoints; ++i) {
            native.points[i] = {HostFixedOrPos<FT_Pos>(guestPoints[i].x, function),
                                HostFixedOrPos<FT_Pos>(guestPoints[i].y, function)};
        }
    }
}

template <typename TStroke>
int StrokeGlyph(GuestGlyphRec** pglyph, const char* function, TStroke stroke) {
    if (!pglyph) return FT_Err_Invalid_Argument;
    GuestGlyphRec* source = nullptr;
    if (!GuestCopyIn_nid_no_patch(&source, pglyph, sizeof(source))) return FT_Err_Invalid_Argument;
    if (!source || !source->clazz) {
        FT_Glyph working = nullptr;
        return stroke(&working);
    }
    GuestArena::HostWrite write(pglyph, sizeof(*pglyph));
    if (!write.Open() || !GuestWritable_nid_no_patch(pglyph, sizeof(*pglyph))) return FT_Err_Invalid_Argument;

    std::lock_guard lock(glyphMutex);
    auto& owner = Find(source, function);
    SyncHostFromGuest(owner, function);
    FT_Glyph working = owner.host.get();
    const FT_Error error = stroke(&working);
    if (error != 0) return error;
    if (working == owner.host.get()) return 0;

    auto& stroked = Register(owner.library, working->format == FT_GLYPH_FORMAT_BITMAP, 0);
    auto* targetAddress = stroked.Root();
    stroked.host.reset(working);
    PublishFromHost(stroked, function);
    if (!GuestCopyOut_nid_no_patch(pglyph, &targetAddress, sizeof(targetAddress))) {
        glyphs.erase(targetAddress);
        return FT_Err_Invalid_Argument;
    }
    return 1;
}

}

int FreeType::FreeTypeNewGlyph_nid_no_patch(GuestLibrary* library, std::uint32_t format, GuestGlyphRec** target) {
    if (!library || !library->host || !target) return FT_Err_Invalid_Argument;
    const auto nativeFormat = static_cast<FT_Glyph_Format>(format);
    if (nativeFormat != FT_GLYPH_FORMAT_BITMAP && nativeFormat != FT_GLYPH_FORMAT_OUTLINE) {
        FT_Glyph probe = nullptr;
        const FT_Error error = FT_New_Glyph(library->host, nativeFormat, &probe);
        if (error == FT_Err_Invalid_Glyph_Format || error == FT_Err_Invalid_Argument) return error;
        if (probe) FT_Done_Glyph(probe);
        NotImplemented_nid_no_patch(__func__);
    }
    GuestArena::HostWrite write(target, sizeof(*target));
    if (!write.Open()) return FT_Err_Invalid_Argument;
    *target = nullptr;
    std::lock_guard lock(glyphMutex);
    auto& owner = Register(library, nativeFormat == FT_GLYPH_FORMAT_BITMAP, 0);
    auto* address = owner.Root();
    FT_Glyph result = nullptr;
    const FT_Error error = FT_New_Glyph(library->host, nativeFormat, &result);
    if (error) {
        glyphs.erase(address);
        return error;
    }
    owner.host.reset(result);
    owner.Publish({}, __func__);
    *target = address;
    return 0;
}

extern "C" {

int APS5_VABI FT_Get_Glyph_nid_postfix(GuestGlyphSlotRec* slot, GuestGlyphRec** target) {
    if (!slot) return FT_Err_Invalid_Slot_Handle;
    if (!target) return FT_Err_Invalid_Argument;
    auto* library = static_cast<GuestLibrary*>(slot->library);
    FT_GlyphSlotRec native{};
    native.library = library ? library->host : nullptr;
    native.format = static_cast<FT_Glyph_Format>(slot->format);
    native.advance = Advance(slot->advance);
    if (!library || !ValidAdvance(slot->advance)) {
        FT_Glyph result = reinterpret_cast<FT_Glyph>(&native);
        const FT_Error error = FT_Get_Glyph(&native, &result);
        if (!result) *target = nullptr;
        return error;
    }
    if (native.format != FT_GLYPH_FORMAT_BITMAP && native.format != FT_GLYPH_FORMAT_OUTLINE) {
        FT_Glyph probe = nullptr;
        const FT_Error error = FT_New_Glyph(native.library, native.format, &probe);
        if (error) return error;
        FT_Done_Glyph(probe);
        NotImplemented_nid_no_patch(__func__);
    }
    Outline outline(native.format == FT_GLYPH_FORMAT_OUTLINE ? slot->outline : GuestOutline{}, __func__);
    native.outline = outline.native;
    native.bitmap = Bitmap(slot->bitmap);
    native.bitmap_left = slot->bitmap_left;
    native.bitmap_top = slot->bitmap_top;
    if (native.format == FT_GLYPH_FORMAT_BITMAP) {
        const auto* face = FaceOf(slot);
        if (!face || slot != &face->slot || slot->library != face->library) NotImplemented_nid_no_patch(__func__);
        const auto host = face->host->glyph;
        if (slot->bitmap.buffer != host->bitmap.buffer) NotImplemented_nid_no_patch(__func__);
        native.internal = host->internal;
    }
    std::lock_guard lock(glyphMutex);
    auto& owner = Register(library, native.format == FT_GLYPH_FORMAT_BITMAP, native.outline.n_points);
    auto* address = owner.Root();
    FT_Glyph result = reinterpret_cast<FT_Glyph>(&native);
    const FT_Error error = FT_Get_Glyph(&native, &result);
    if (error) {
        glyphs.erase(address);
        if (!result) *target = nullptr;
        return error;
    }
    owner.host.reset(result);
    owner.Publish(slot->outline, __func__);
    *target = address;
    return 0;
}

int APS5_VABI FT_Glyph_Copy_nid_postfix(GuestGlyphRec* source, GuestGlyphRec** target) {
    if (!target || !source || !source->clazz) return FT_Err_Invalid_Argument;
    std::lock_guard lock(glyphMutex);
    auto& original = Find(source, __func__);
    *target = nullptr;
    if (!source->clazz) return FT_Err_Invalid_Argument;
    if (source->library != original.library || source->clazz != original.host->clazz) NotImplemented_nid_no_patch(__func__);
    const GuestVector advance = source->advance;
    FT_OutlineGlyphRec nativeOutline{};
    FT_BitmapGlyphRec nativeBitmap{};
    FT_Glyph native = original.isBitmap ? &nativeBitmap.root : &nativeOutline.root;
    *native = *original.host;
    native->format = static_cast<FT_Glyph_Format>(source->format);
    Outline outline(original.isBitmap ? GuestOutline{} : original.outline.outline, __func__);
    nativeOutline.outline = outline.native;
    nativeBitmap.bitmap = Bitmap(original.bitmap.bitmap);
    nativeBitmap.left = original.bitmap.left;
    nativeBitmap.top = original.bitmap.top;
    auto& copy = Register(original.library, original.isBitmap, outline.native.n_points);
    auto* address = copy.Root();
    FT_Glyph result = nullptr;
    const FT_Error error = FT_Glyph_Copy(native, &result);
    if (error) {
        glyphs.erase(address);
        return error;
    }
    copy.host.reset(result);
    copy.Publish(original.outline.outline, __func__);
    address->advance = advance;
    *target = address;
    return 0;
}

void APS5_VABI FT_Glyph_Get_CBox_nid_postfix(GuestGlyphRec* glyph, std::uint32_t mode, GuestBBox* box) {
    if (!box) return;
    *box = {};
    if (!glyph || !glyph->clazz) return;
    std::lock_guard lock(glyphMutex);
    auto& owner = Find(glyph, __func__, false);
    if (owner.isBitmap) {
        const auto& image = owner.bitmap;
        const auto fits = [](std::int32_t bearing) {
            return bearing >= std::numeric_limits<std::int32_t>::min() / 64 && bearing <= std::numeric_limits<std::int32_t>::max() / 64;
        };
        if (!fits(image.left) || !fits(image.top)) NotImplemented_nid_no_patch(__func__);
        box->xMin = static_cast<std::int64_t>(image.left) * 64;
        box->xMax = box->xMin + static_cast<std::int64_t>(image.bitmap.width * std::uint32_t{64});
        box->yMax = static_cast<std::int64_t>(image.top) * 64;
        box->yMin = box->yMax - static_cast<std::int64_t>(image.bitmap.rows * std::uint32_t{64});
    } else {
        FT_Outline_Get_CBox_nid_postfix(&owner.outline.outline, box);
    }
    if (mode == FT_GLYPH_BBOX_GRIDFIT || mode == FT_GLYPH_BBOX_PIXELS) {
        const auto ceiling = [](std::int64_t value) {
            return std::bit_cast<std::int64_t>((std::bit_cast<std::uint64_t>(value) + 63) & ~std::uint64_t{63});
        };
        box->xMin &= ~std::int64_t{63};
        box->yMin &= ~std::int64_t{63};
        box->xMax = ceiling(box->xMax);
        box->yMax = ceiling(box->yMax);
    }
    if (mode == FT_GLYPH_BBOX_TRUNCATE || mode == FT_GLYPH_BBOX_PIXELS) {
        box->xMin >>= 6;
        box->yMin >>= 6;
        box->xMax >>= 6;
        box->yMax >>= 6;
    }
}

void APS5_VABI FT_Done_Glyph_nid_postfix(GuestGlyphRec* glyph) {
    if (!glyph) return;
    std::lock_guard lock(glyphMutex);
    auto& owner = Find(glyph, __func__);
    if (owner.isBitmap) {
        if (owner.bitmap.bitmap.buffer != reinterpret_cast<FT_BitmapGlyph>(owner.host.get())->bitmap.buffer) NotImplemented_nid_no_patch(__func__);
    } else {
        const auto& outline = owner.outline.outline;
        const auto& native = reinterpret_cast<FT_OutlineGlyph>(owner.host.get())->outline;
        if (outline.points != (owner.points.empty() ? nullptr : owner.points.data()) ||
            static_cast<const void*>(outline.tags) != static_cast<const void*>(native.tags) ||
            static_cast<const void*>(outline.contours) != static_cast<const void*>(native.contours) ||
            (outline.flags & FT_OUTLINE_OWNER) != (native.flags & FT_OUTLINE_OWNER)) NotImplemented_nid_no_patch(__func__);
    }
    glyphs.erase(glyph);
}

int APS5_VABI FreeTypeGlyphTransform_nid_no_patch(GuestGlyphRec* glyph, const GuestMatrix* matrix, const GuestVector* delta) {
    if (!glyph) return FT_Err_Invalid_Argument;
    GuestGlyphRec glyphHeader{};
    if (!GuestCopyIn_nid_no_patch(&glyphHeader, glyph, sizeof(glyphHeader)) || !glyphHeader.clazz) return FT_Err_Invalid_Argument;
    FT_Matrix nativeMatrix{};
    FT_Vector nativeDelta{};
    if (matrix) {
        GuestMatrix guestMatrix{};
        if (!GuestCopyIn_nid_no_patch(&guestMatrix, matrix, sizeof(guestMatrix))) return FT_Err_Invalid_Argument;
        nativeMatrix = {HostFixedOrPos<FT_Fixed>(guestMatrix.xx, __func__), HostFixedOrPos<FT_Fixed>(guestMatrix.xy, __func__),
                        HostFixedOrPos<FT_Fixed>(guestMatrix.yx, __func__), HostFixedOrPos<FT_Fixed>(guestMatrix.yy, __func__)};
    }
    if (delta) {
        GuestVector guestDelta{};
        if (!GuestCopyIn_nid_no_patch(&guestDelta, delta, sizeof(guestDelta))) return FT_Err_Invalid_Argument;
        nativeDelta = {HostFixedOrPos<FT_Pos>(guestDelta.x, __func__), HostFixedOrPos<FT_Pos>(guestDelta.y, __func__)};
    }
    std::lock_guard lock(glyphMutex);
    auto& owner = Find(glyph, __func__);
    SyncHostFromGuest(owner, __func__);
    const FT_Error error = FT_Glyph_Transform(owner.host.get(), matrix ? &nativeMatrix : nullptr, delta ? &nativeDelta : nullptr);
    if (error == 0) PublishFromHost(owner, __func__);
    return error;
}

int APS5_VABI FreeTypeGlyphStroke_nid_no_patch(GuestGlyphRec** pglyph, void* stroker, std::uint8_t destroy) {
    GuestGlyphRec* source = nullptr;
    if (pglyph) GuestCopyIn_nid_no_patch(&source, pglyph, sizeof(source));
    const int status = StrokeGlyph(pglyph, __func__, [stroker, destroy](FT_Glyph* working) {
        return FT_Glyph_Stroke(working, static_cast<FT_Stroker>(stroker), *working ? 0 : destroy);
    });
    if (status <= 0) return status;
    if (destroy != 0 && source) {
        std::lock_guard lock(glyphMutex);
        glyphs.erase(source);
    }
    return 0;
}

int APS5_VABI FreeTypeGlyphStrokeBorder_nid_no_patch(GuestGlyphRec** pglyph, void* stroker, std::uint8_t inside, std::uint8_t destroy) {
    GuestGlyphRec* source = nullptr;
    if (pglyph) GuestCopyIn_nid_no_patch(&source, pglyph, sizeof(source));
    const int status = StrokeGlyph(pglyph, __func__, [stroker, inside, destroy](FT_Glyph* working) {
        return FT_Glyph_StrokeBorder(working, static_cast<FT_Stroker>(stroker), inside, *working ? 0 : destroy);
    });
    if (status <= 0) return status;
    if (destroy != 0 && source) {
        std::lock_guard lock(glyphMutex);
        glyphs.erase(source);
    }
    return 0;
}

int APS5_VABI FreeTypeGlyphToBitmap_nid_no_patch(GuestGlyphRec** theGlyph, std::int32_t renderMode, const GuestVector* origin, std::uint8_t destroy) {
    if (!theGlyph) return FT_Err_Invalid_Argument;
    GuestGlyphRec* source = nullptr;
    if (!GuestCopyIn_nid_no_patch(&source, theGlyph, sizeof(source))) return FT_Err_Invalid_Argument;
    if (!source || !source->clazz) return FT_Err_Invalid_Argument;
    FT_Vector nativeOrigin{};
    if (origin) {
        GuestVector guestOrigin{};
        if (!GuestCopyIn_nid_no_patch(&guestOrigin, origin, sizeof(guestOrigin))) return FT_Err_Invalid_Argument;
        nativeOrigin = {HostFixedOrPos<FT_Pos>(guestOrigin.x, __func__), HostFixedOrPos<FT_Pos>(guestOrigin.y, __func__)};
    }
    GuestArena::HostWrite write(theGlyph, sizeof(*theGlyph));
    if (!write.Open() || !GuestWritable_nid_no_patch(theGlyph, sizeof(*theGlyph))) return FT_Err_Invalid_Argument;

    std::lock_guard lock(glyphMutex);
    auto& owner = Find(source, __func__);
    if (owner.isBitmap) return 0;
    SyncHostFromGuest(owner, __func__);
    FT_Glyph working = owner.host.get();
    const FT_Error error = FT_Glyph_To_Bitmap(&working, static_cast<FT_Render_Mode>(renderMode), origin ? &nativeOrigin : nullptr, 0);
    if (error != 0) return error;
    if (working == owner.host.get()) return 0;

    auto& bitmapGlyph = Register(owner.library, working->format == FT_GLYPH_FORMAT_BITMAP, 0);
    auto* targetAddress = bitmapGlyph.Root();
    bitmapGlyph.host.reset(working);
    PublishFromHost(bitmapGlyph, __func__);
    if (!GuestCopyOut_nid_no_patch(theGlyph, &targetAddress, sizeof(targetAddress))) {
        glyphs.erase(targetAddress);
        return FT_Err_Invalid_Argument;
    }
    if (destroy != 0) glyphs.erase(source);
    return 0;
}

}
