#include "prx/libcairo/include/GlyphDrawing.hpp"
#include "prx/libc/include/General.hpp"

#include <CairoBackend.h>

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

static_assert(sizeof(CairoGlyph) == 24);
static_assert(offsetof(CairoGlyph, x) == 8);
static_assert(offsetof(CairoGlyph, y) == 16);

namespace {

constexpr std::size_t MaximumGuestUtf8 = 1024 * 1024;
std::mutex glyphAllocationMutex;
std::unordered_set<void*> allocatedGlyphArrays;

cairo_t* Backend(CairoContext* context) {
    return reinterpret_cast<cairo_t*>(context);
}

template<typename Draw>
void WithGlyphs(const CairoGlyph* glyphs, int numGlyphs, const char* function, Draw draw) {
    if constexpr (sizeof(unsigned long) == sizeof(std::uint64_t)) {
        static_assert(sizeof(cairo_glyph_t) == sizeof(CairoGlyph));
        static_assert(offsetof(cairo_glyph_t, x) == offsetof(CairoGlyph, x));
        static_assert(offsetof(cairo_glyph_t, y) == offsetof(CairoGlyph, y));
        draw(reinterpret_cast<const cairo_glyph_t*>(glyphs), numGlyphs);
    } else {
        if (!glyphs || numGlyphs <= 0) {
            draw(nullptr, numGlyphs);
            return;
        }
        std::vector<cairo_glyph_t> host(static_cast<std::size_t>(numGlyphs));
        for (std::size_t i = 0; i < host.size(); ++i) {
            if (glyphs[i].index > std::numeric_limits<unsigned long>::max()) NotImplemented_nid_no_patch(function);
            host[i] = {static_cast<unsigned long>(glyphs[i].index), glyphs[i].x, glyphs[i].y};
        }
        draw(host.data(), numGlyphs);
    }
}

const char* ReadGuestUtf8(const char* utf8, int utf8Len, std::string& storage, const char* function) {
    if (!utf8) return nullptr;
    if (utf8Len == 0) return "";
    if (utf8Len < -1) return "";
    if (utf8Len > 0) {
        storage.resize(static_cast<std::size_t>(utf8Len));
        if (!GuestCopyIn_nid_no_patch(storage.data(), utf8, storage.size())) NotImplemented_nid_no_patch(function);
        return storage.data();
    }
    storage.clear();
    for (std::size_t i = 0; i < MaximumGuestUtf8; ++i) {
        char ch = '\0';
        if (!GuestCopyIn_nid_no_patch(&ch, utf8 + i, 1)) NotImplemented_nid_no_patch(function);
        if (ch == '\0') return storage.c_str();
        storage.push_back(ch);
    }
    NotImplemented_nid_no_patch(function);
}

}

bool FreeCairoGlyphAllocation(void* glyphs) {
    if (!glyphs) return true;
    {
        std::lock_guard lock(glyphAllocationMutex);
        auto it = allocatedGlyphArrays.find(glyphs);
        if (it == allocatedGlyphArrays.end()) return false;
        allocatedGlyphArrays.erase(it);
    }
    std::free(glyphs);
    return true;
}

extern "C" {

void APS5_VABI cairo_show_glyphs(CairoContext* context, const CairoGlyph* glyphs, int numGlyphs) {
    WithGlyphs(glyphs, numGlyphs, __func__, [context](const cairo_glyph_t* host, int count) {
        aps5_cairo_show_glyphs(Backend(context), host, count);
    });
}

void APS5_VABI cairo_glyph_path(CairoContext* context, const CairoGlyph* glyphs, int numGlyphs) {
    WithGlyphs(glyphs, numGlyphs, __func__, [context](const cairo_glyph_t* host, int count) {
        aps5_cairo_glyph_path(Backend(context), host, count);
    });
}

int APS5_VABI cairo_scaled_font_text_to_glyphs(CairoScaledFont* scaledFont, double x, double y, const char* utf8,
                                               int utf8Len, CairoGlyph** glyphs, int* numGlyphs, void* clusters,
                                               int* numClusters, int* clusterFlags) {
    if (!scaledFont) NotImplemented_nid_no_patch(__func__);
    if (clusters != nullptr) NotImplemented_nid_no_patch(__func__);
    auto* nativeFont = reinterpret_cast<cairo_scaled_font_t*>(scaledFont);
    if (!glyphs || !numGlyphs) {
        return aps5_cairo_scaled_font_text_to_glyphs(nativeFont, x, y, utf8, utf8Len, nullptr, nullptr, nullptr,
                                                      nullptr, nullptr);
    }

    CairoGlyph* callerGlyphs = nullptr;
    int callerCount = 0;
    if (!GuestCopyIn_nid_no_patch(&callerGlyphs, glyphs, sizeof(callerGlyphs))) NotImplemented_nid_no_patch(__func__);
    if (!GuestCopyIn_nid_no_patch(&callerCount, numGlyphs, sizeof(callerCount))) NotImplemented_nid_no_patch(__func__);

    if (callerGlyphs != nullptr && callerCount < 0) {
        cairo_glyph_t dummyGlyph{};
        cairo_glyph_t* dummyPtr = &dummyGlyph;
        int negativeCount = callerCount;
        cairo_text_cluster_flags_t dummyFlags{};
        if (clusterFlags) {
            const int cleared = 0;
            if (!GuestCopyOut_nid_no_patch(clusterFlags, &cleared, sizeof(cleared))) NotImplemented_nid_no_patch(__func__);
        }
        return aps5_cairo_scaled_font_text_to_glyphs(nativeFont, x, y, utf8, utf8Len, &dummyPtr, &negativeCount,
                                                      nullptr, nullptr, clusterFlags ? &dummyFlags : nullptr);
    }

    std::string textStorage;
    const char* checkedUtf8 = ReadGuestUtf8(utf8, utf8Len, textStorage, __func__);
    cairo_glyph_t* hostGlyphs = nullptr;
    int hostCount = 0;
    cairo_text_cluster_flags_t hostFlags{};
    const cairo_status_t status = aps5_cairo_scaled_font_text_to_glyphs(
        nativeFont, x, y, checkedUtf8, utf8Len, &hostGlyphs, &hostCount, nullptr, nullptr,
        clusterFlags ? &hostFlags : nullptr);
    if (clusterFlags) {
        const int flagValue = static_cast<int>(hostFlags);
        if (!GuestCopyOut_nid_no_patch(clusterFlags, &flagValue, sizeof(flagValue))) {
            aps5_cairo_glyph_free(hostGlyphs);
            NotImplemented_nid_no_patch(__func__);
        }
    }
    if (status != CAIRO_STATUS_SUCCESS) {
        aps5_cairo_glyph_free(hostGlyphs);
        return status;
    }

    if (hostCount == 0) {
        aps5_cairo_glyph_free(hostGlyphs);
        if (!GuestCopyOut_nid_no_patch(numGlyphs, &hostCount, sizeof(hostCount))) NotImplemented_nid_no_patch(__func__);
        return status;
    }

    std::vector<CairoGlyph> converted(static_cast<std::size_t>(hostCount));
    for (std::size_t i = 0; i < converted.size(); ++i) {
        converted[i] = {static_cast<std::uint64_t>(hostGlyphs[i].index), hostGlyphs[i].x, hostGlyphs[i].y};
    }
    aps5_cairo_glyph_free(hostGlyphs);

    if (callerGlyphs != nullptr && callerCount >= hostCount) {
        if (!GuestCopyOut_nid_no_patch(callerGlyphs, converted.data(), converted.size() * sizeof(CairoGlyph)) ||
            !GuestCopyOut_nid_no_patch(numGlyphs, &hostCount, sizeof(hostCount))) {
            NotImplemented_nid_no_patch(__func__);
        }
        return status;
    }

    auto* result = static_cast<CairoGlyph*>(std::calloc(converted.size(), sizeof(CairoGlyph)));
    if (!result) return CAIRO_STATUS_NO_MEMORY;
    std::memcpy(result, converted.data(), converted.size() * sizeof(CairoGlyph));
    {
        std::lock_guard lock(glyphAllocationMutex);
        allocatedGlyphArrays.insert(result);
    }
    if (!GuestCopyOut_nid_no_patch(glyphs, &result, sizeof(result)) ||
        !GuestCopyOut_nid_no_patch(numGlyphs, &hostCount, sizeof(hostCount))) {
        FreeCairoGlyphAllocation(result);
        NotImplemented_nid_no_patch(__func__);
    }
    return status;
}

}
