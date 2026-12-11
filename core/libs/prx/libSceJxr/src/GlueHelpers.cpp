#include "prx/libSceJxr/libSceJxr.hpp"
#include "prx/libc/include/Api.hpp"
#include "ConverterCallbacks.h"
#include "DecodeCallbacks.h"
#include "prx/libc/include/General.hpp"
#include "prx/libc/include/GuestArena.hpp"
#include "prx/libSceJxr/include/GuidExports.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>

extern "C" {
const void* JxrHashLookup_nid_no_patch(std::uint8_t hash);
std::int64_t JxrEncodeIid_nid_no_patch(const char* extension, std::uint32_t* value);
std::int64_t JxrDecodeIid_nid_no_patch(const char* extension, std::uint32_t* value);
std::int64_t JxrAllocAligned_nid_no_patch(void** memory, std::size_t size, std::size_t alignment);
std::int64_t JxrFreeAligned_nid_no_patch(void** memory);
std::int32_t JxrIdpEmpty_nid_no_patch(void* codec);
std::int64_t JxrInitializeConvertNative_nid_no_patch(void* converter, const void* sourceFormat, const char* extension,
                                                     const void* targetFormat, std::int32_t* callbackId);
std::int64_t JxrConvertNative_nid_no_patch(void* converter, const void* rectangle, std::uint8_t* pixels,
                                          std::uint32_t stride, std::int32_t callbackId);
std::int64_t JxrFormatConverterInitialize_nid_no_patch(void* converter, void* decoder, const void* sourceFormat,
                                                        const char* extension, const void* targetFormat,
                                                        std::int32_t* callbackId);
std::int32_t JxrAllocateTileInfo_nid_no_patch(void* codec);
std::int32_t JxrFreeTileInfo_nid_no_patch(void* codec);
std::int32_t JxrAllocateBitIOInfo_nid_no_patch(void* codec);
std::int32_t JxrSetBitIOPointers_nid_no_patch(void* codec);
std::int32_t JxrDecodeStreamHasGetPos_nid_no_patch(void* stream);
std::int32_t JxrDecodeHasClose_nid_no_patch(void* decoder);
std::int64_t JxrDecodeInitialize_nid_no_patch(void* decoder, void* stream);
std::int64_t JxrDecodeGetPixelFormat_nid_no_patch(void* decoder, void* format);
std::int64_t JxrDecodeGetSize_nid_no_patch(void* decoder, std::int32_t* width, std::int32_t* height);
std::int64_t JxrDecodeGetResolution_nid_no_patch(void* decoder, float* x, float* y);
std::int64_t JxrDecodeGetFrameCount_nid_no_patch(void* decoder, std::uint32_t* count);
std::int64_t JxrDecodeGetColorContext_nid_no_patch(void* decoder, std::uint8_t* buffer, std::uint32_t* size);
std::int64_t JxrDecodeGetDescriptiveMetadata_nid_no_patch(void* decoder, void* metadata);
std::int64_t JxrDecodeRelease_nid_no_patch(void** decoder);
std::int64_t JxrDecodeCreateGuest_nid_no_patch(void** decoder, const JxrDecodeCallbacks* callbacks);
std::int64_t JxrDecodeCopy_nid_no_patch(void* decoder, const void* rectangle, std::uint8_t* buffer, std::uint32_t stride);
std::int64_t JxrDecodeSelectFrame_nid_no_patch(void* decoder, std::uint32_t frame);
std::int64_t JxrWmpDecodeCreate_nid_no_patch(void** guestOut, void** nativeOut, const JxrDecodeCallbacks* callbacks, void* getRawStream);
std::int64_t JxrWmpDecodeInitialize_nid_no_patch(void* guest, void* pairPtr, void* guestStream);
std::int64_t JxrWmpDecodeGetPixelFormat_nid_no_patch(void* guest, void* pairPtr, void* format);
std::int64_t JxrWmpDecodeGetSize_nid_no_patch(void* guest, void* pairPtr, std::int32_t* width, std::int32_t* height);
std::int64_t JxrWmpDecodeGetResolution_nid_no_patch(void* guest, void* pairPtr, float* x, float* y);
std::int64_t JxrWmpDecodeGetColorContext_nid_no_patch(void* guest, void* pairPtr, std::uint8_t* buffer, std::uint32_t* size);
std::int64_t JxrWmpDecodeGetDescriptiveMetadata_nid_no_patch(void* guest, void* pairPtr, void* metadata);
std::int64_t JxrWmpDecodeGetRawStream_nid_no_patch(void* guest, void* pairPtr, void** streamOut);
std::int64_t JxrWmpDecodeCopy_nid_no_patch(void* guest, void* pairPtr, const void* rect, std::uint8_t* buffer, std::uint32_t stride);
std::int64_t JxrWmpDecodeGetFrameCount_nid_no_patch(void* guest, void* pairPtr, std::uint32_t* count);
std::int64_t JxrWmpDecodeSelectFrame_nid_no_patch(void* guest, void* pairPtr, std::uint32_t frame);
std::int64_t JxrWmpDecodeRelease_nid_no_patch(void** guestPtr, void* pairPtr);
void* JxrWmpDecodeNativeHandle_nid_no_patch(void* pairPtr);

void* JxrGuestCalloc_nid_no_patch(std::size_t count, std::size_t size) {
    return calloc_nid_postfix(count, size);
}

void* JxrGuestMalloc_nid_no_patch(std::size_t size) {
    return malloc_nid_postfix(size);
}

void JxrGuestFree_nid_no_patch(void* memory) {
    free_nid_postfix(memory);
}
}

namespace {

constexpr std::uint32_t ImageUnsupported = 100;

#define JXR_DEFINE_CONVERTER_TRAMPOLINE(name) \
    std::int64_t APS5_VABI Convert_##name(JxrGuestFormatConverter* converter, const void* rectangle, \
                                           std::uint8_t* pixels, std::uint32_t stride) { \
        if (!rectangle) throw std::invalid_argument("PKFormatConverter Convert requires a rectangle"); \
        if constexpr (JXR_CONVERT_##name == JXR_CONVERT_BlackWhite_Gray8) { \
            if (!converter || !converter->decoder) \
                throw std::invalid_argument("PKFormatConverter BlackWhite conversion requires a decoder"); \
        } \
        return JxrConvertNative_nid_no_patch(converter, rectangle, pixels, stride, JXR_CONVERT_##name); \
    }
JXR_CONVERTER_CALLBACKS(JXR_DEFINE_CONVERTER_TRAMPOLINE)
#undef JXR_DEFINE_CONVERTER_TRAMPOLINE

void SetConverterCallback(JxrGuestFormatConverter* converter, JxrGuestFormatConvert callback) {
    auto* bytes = static_cast<std::byte*>(static_cast<void*>(converter));
    std::memcpy(bytes + 7 * sizeof(void*), &callback, sizeof(callback));
}

std::int64_t PKFormatConverterInitialize_nid_no_patch(JxrGuestFormatConverter* converter, void* decoder,
                                                       JxrGuestGuid sourceFormat, char* extension,
                                                       JxrGuestGuid targetFormat) {
    std::int32_t callbackId = -1;
    const auto result = JxrFormatConverterInitialize_nid_no_patch(converter, decoder, &sourceFormat, extension,
                                                                   &targetFormat, &callbackId);
    if (callbackId == -2)
        throw std::logic_error("PKFormatConverter_Initialize selected an unmapped converter");
    if (callbackId >= 0) {
        switch (callbackId) {
#define JXR_ASSIGN_CONVERTER_TRAMPOLINE(name) case JXR_CONVERT_##name: SetConverterCallback(converter, Convert_##name); break;
            JXR_CONVERTER_CALLBACKS(JXR_ASSIGN_CONVERTER_TRAMPOLINE)
#undef JXR_ASSIGN_CONVERTER_TRAMPOLINE
        default:
            throw std::logic_error("PKFormatConverter_Initialize selected an invalid converter");
        }
    }
    return result;
}

std::int64_t InitializeConverter(JxrGuestFormatConverter* converter, void* decoder, char* extension,
                                 JxrGuestGuid targetFormat) {
    if (!decoder) throw std::invalid_argument("PKFormatConverter_Initialize requires a decoder");
    using GetPixelFormat = std::int64_t(APS5_VABI*)(void*, JxrGuestGuid*);
    constexpr std::uintptr_t getPixelFormatOffset = sizeof(void*);
    const auto address = reinterpret_cast<std::uintptr_t>(decoder);
    if (address > std::numeric_limits<std::uintptr_t>::max() - getPixelFormatOffset)
        throw std::invalid_argument("PKFormatConverter_Initialize decoder callback address overflows");
    GetPixelFormat getPixelFormat = nullptr;
    if (!GuestCopyIn_nid_no_patch(&getPixelFormat, reinterpret_cast<const void*>(address + getPixelFormatOffset),
                                  sizeof(getPixelFormat)) || !getPixelFormat)
        throw std::invalid_argument("PKFormatConverter_Initialize requires a readable GetPixelFormat callback");

    JxrGuestGuid sourceFormat{};
    const auto formatResult = getPixelFormat(decoder, &sourceFormat);
    if (formatResult < 0) return formatResult;
    if (!converter) throw std::invalid_argument("PKFormatConverter_Initialize requires a converter");
    return PKFormatConverterInitialize_nid_no_patch(converter, decoder, sourceFormat, extension, targetFormat);
}

std::int64_t StoreIid(std::int64_t (*lookup)(const char*, std::uint32_t*), const char* extension,
                      const std::uint32_t** iid, const char* function) {
    if (!extension) throw std::invalid_argument(std::string(function) + " requires an extension");
    std::uint32_t value = 0;
    const auto result = lookup(extension, &value);
    if (result < 0) return result;
    if (!iid) throw std::invalid_argument(std::string(function) + " requires an output for a known extension");
    switch (value) {
    case 101: *iid = &JxrGuest_IID_PKImageWmpEncode_nid_no_patch; break;
    case 201: *iid = &JxrGuest_IID_PKImageWmpDecode_nid_no_patch; break;
    case ImageUnsupported: *iid = &ImageUnsupported; break;
    default: throw std::logic_error(std::string(function) + ": jxrlib returned an unknown IID " + std::to_string(value) + " for " + extension);
    }
    return result;
}

std::int64_t InitializeConvert(JxrGuestFormatConverter* converter, JxrGuestGuid sourceFormat, char* extension,
                               JxrGuestGuid targetFormat) {
    if (!converter) throw std::invalid_argument("PKFormatConverter_InitializeConvert requires a converter");
    std::int32_t callbackId = -1;
    const auto result = JxrInitializeConvertNative_nid_no_patch(converter, &sourceFormat, extension, &targetFormat,
                                                                 &callbackId);
    if (callbackId == -2) throw std::logic_error("PKFormatConverter_InitializeConvert selected an unmapped converter");
    if (callbackId >= 0) {
        switch (callbackId) {
#define JXR_ASSIGN_CONVERTER_TRAMPOLINE(name) case JXR_CONVERT_##name: SetConverterCallback(converter, Convert_##name); break;
            JXR_CONVERTER_CALLBACKS(JXR_ASSIGN_CONVERTER_TRAMPOLINE)
#undef JXR_ASSIGN_CONVERTER_TRAMPOLINE
        default:
            throw std::logic_error("PKFormatConverter_InitializeConvert selected an invalid converter");
        }
    }
    return result;
}

std::int64_t APS5_VABI DecodeInitializeGuest(void* decoder, void* stream) {
    return PKImageDecode_Initialize_nid_postfix(decoder, static_cast<Jxr::Stream*>(stream));
}

std::int64_t APS5_VABI DecodeGetPixelFormatGuest(void* decoder, void* format) {
    return PKImageDecode_GetPixelFormat_nid_postfix(decoder, static_cast<JxrGuestGuid*>(format));
}

std::int64_t APS5_VABI DecodeCopyGuest(void* decoder, const void* rectangle, std::uint8_t* buffer, std::uint32_t stride) {
    return JxrDecodeCopy_nid_no_patch(decoder, rectangle, buffer, stride);
}

std::int64_t APS5_VABI DecodeSelectFrameGuest(void* decoder, std::uint32_t frame) {
    return JxrDecodeSelectFrame_nid_no_patch(decoder, frame);
}

std::mutex wmpDecoderMutex;
std::unordered_map<void*, void*> wmpDecoders;

void* FindWmpDecoderPair(void* decoder, const char* function) {
    if (!decoder) throw std::invalid_argument(std::string(function) + " requires a decoder");
    std::lock_guard lock(wmpDecoderMutex);
    const auto it = wmpDecoders.find(decoder);
    if (it == wmpDecoders.end()) NotImplemented_nid_no_patch(function);
    return it->second;
}

std::int64_t APS5_VABI WmpDecodeInitializeGuest(void* decoder, void* streamPtr) {
    auto* stream = static_cast<Jxr::Stream*>(streamPtr);
    if (!decoder || !stream) throw std::invalid_argument("PKImageDecode_Initialize requires a decoder and a stream");
    if (!JxrDecodeStreamHasGetPos_nid_no_patch(stream)) throw std::invalid_argument("PKImageDecode_Initialize requires a stream GetPos callback");
    return JxrWmpDecodeInitialize_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), stream);
}

std::int64_t APS5_VABI WmpDecodeGetPixelFormatGuest(void* decoder, void* pixelFormat) {
    if (!decoder || !pixelFormat) throw std::invalid_argument("PKImageDecode_GetPixelFormat requires a decoder and an output");
    GuestArena::HostWrite write(pixelFormat, sizeof(JxrGuestGuid));
    if (!write.Open() || !GuestWritable_nid_no_patch(pixelFormat, sizeof(JxrGuestGuid))) {
        throw std::invalid_argument("PKImageDecode_GetPixelFormat requires a writable output");
    }
    JxrGuestGuid format{};
    const auto err = JxrWmpDecodeGetPixelFormat_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), &format);
    if (err >= 0 && !GuestCopyOut_nid_no_patch(pixelFormat, &format, sizeof(format))) {
        throw std::invalid_argument("PKImageDecode_GetPixelFormat failed to write output");
    }
    return err;
}

std::int64_t APS5_VABI WmpDecodeGetSizeGuest(void* decoder, std::int32_t* width, std::int32_t* height) {
    if (!decoder || !width || !height) throw std::invalid_argument("PKImageDecode_GetSize requires a decoder and outputs");
    GuestArena::HostWrite writeWidth(width, sizeof(*width));
    GuestArena::HostWrite writeHeight(height, sizeof(*height));
    if (!writeWidth.Open() || !writeHeight.Open() ||
        !GuestWritable_nid_no_patch(width, sizeof(*width)) || !GuestWritable_nid_no_patch(height, sizeof(*height))) {
        throw std::invalid_argument("PKImageDecode_GetSize requires writable outputs");
    }
    std::int32_t w = 0;
    std::int32_t h = 0;
    const auto err = JxrWmpDecodeGetSize_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), &w, &h);
    if (err >= 0 && (!GuestCopyOut_nid_no_patch(width, &w, sizeof(w)) || !GuestCopyOut_nid_no_patch(height, &h, sizeof(h)))) {
        throw std::invalid_argument("PKImageDecode_GetSize failed to write outputs");
    }
    return err;
}

std::int64_t APS5_VABI WmpDecodeGetResolutionGuest(void* decoder, float* resolutionX, float* resolutionY) {
    if (!decoder || !resolutionX || !resolutionY) throw std::invalid_argument("PKImageDecode_GetResolution requires a decoder and outputs");
    GuestArena::HostWrite writeX(resolutionX, sizeof(*resolutionX));
    GuestArena::HostWrite writeY(resolutionY, sizeof(*resolutionY));
    if (!writeX.Open() || !writeY.Open() ||
        !GuestWritable_nid_no_patch(resolutionX, sizeof(*resolutionX)) || !GuestWritable_nid_no_patch(resolutionY, sizeof(*resolutionY))) {
        throw std::invalid_argument("PKImageDecode_GetResolution requires writable outputs");
    }
    float x = 0.0f;
    float y = 0.0f;
    const auto err = JxrWmpDecodeGetResolution_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), &x, &y);
    if (err >= 0 && (!GuestCopyOut_nid_no_patch(resolutionX, &x, sizeof(x)) || !GuestCopyOut_nid_no_patch(resolutionY, &y, sizeof(y)))) {
        throw std::invalid_argument("PKImageDecode_GetResolution failed to write outputs");
    }
    return err;
}

std::int64_t APS5_VABI WmpDecodeGetColorContextGuest(void* decoder, std::uint8_t* buffer, std::uint32_t* size) {
    return JxrWmpDecodeGetColorContext_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), buffer, size);
}

std::int64_t APS5_VABI WmpDecodeGetDescriptiveMetadataGuest(void* decoder, void* metadata) {
    return JxrWmpDecodeGetDescriptiveMetadata_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), metadata);
}

std::int64_t APS5_VABI WmpDecodeGetRawStreamGuest(void* decoder, void** streamOut) {
    if (!decoder || !streamOut) throw std::invalid_argument("PKImageDecode_GetRawStream requires a decoder and an output");
    GuestArena::HostWrite write(streamOut, sizeof(*streamOut));
    if (!write.Open() || !GuestWritable_nid_no_patch(streamOut, sizeof(*streamOut))) {
        throw std::invalid_argument("PKImageDecode_GetRawStream requires a writable output");
    }
    void* raw = nullptr;
    const auto err = JxrWmpDecodeGetRawStream_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), &raw);
    if (err >= 0 && !GuestCopyOut_nid_no_patch(streamOut, &raw, sizeof(raw))) {
        throw std::invalid_argument("PKImageDecode_GetRawStream failed to write output");
    }
    return err;
}

std::int64_t APS5_VABI WmpDecodeCopyGuest(void* decoder, const void* rectangle, std::uint8_t* buffer, std::uint32_t stride) {
    if (!decoder || !rectangle || !buffer) throw std::invalid_argument("PKImageDecode_Copy requires decoder, rectangle, and buffer");
    std::int32_t rectCopy[4]{};
    if (!GuestCopyIn_nid_no_patch(rectCopy, rectangle, sizeof(rectCopy))) {
        throw std::invalid_argument("PKImageDecode_Copy requires a readable rectangle");
    }
    return JxrWmpDecodeCopy_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), rectCopy, buffer, stride);
}

std::int64_t APS5_VABI WmpDecodeGetFrameCountGuest(void* decoder, std::uint32_t* count) {
    if (!decoder || !count) throw std::invalid_argument("PKImageDecode_GetFrameCount requires a decoder and an output");
    GuestArena::HostWrite write(count, sizeof(*count));
    if (!write.Open() || !GuestWritable_nid_no_patch(count, sizeof(*count))) {
        throw std::invalid_argument("PKImageDecode_GetFrameCount requires a writable output");
    }
    std::uint32_t value = 0;
    const auto err = JxrWmpDecodeGetFrameCount_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), &value);
    if (err >= 0 && !GuestCopyOut_nid_no_patch(count, &value, sizeof(value))) {
        throw std::invalid_argument("PKImageDecode_GetFrameCount failed to write output");
    }
    return err;
}

std::int64_t APS5_VABI WmpDecodeSelectFrameGuest(void* decoder, std::uint32_t frame) {
    return JxrWmpDecodeSelectFrame_nid_no_patch(decoder, FindWmpDecoderPair(decoder, __func__), frame);
}

std::int64_t APS5_VABI WmpDecodeReleaseGuest(void** decoder) {
    if (!decoder || !*decoder) throw std::invalid_argument("PKImageDecode_Release requires a decoder");
    void* guest = *decoder;
    void* pair = nullptr;
    {
        std::lock_guard lock(wmpDecoderMutex);
        const auto it = wmpDecoders.find(guest);
        if (it == wmpDecoders.end()) NotImplemented_nid_no_patch(__func__);
        pair = it->second;
        wmpDecoders.erase(it);
    }
    return JxrWmpDecodeRelease_nid_no_patch(decoder, pair);
}

} // namespace

extern "C" {

std::int64_t APS5_VABI PKFormatConverter_InitializeConvert_nid_postfix(JxrGuestFormatConverter* converter,
                                                                       JxrGuestGuid sourceFormat,
                                                                       char* extension,
                                                                       JxrGuestGuid targetFormat) {
    return InitializeConvert(converter, sourceFormat, extension, targetFormat);
}

const void* APS5_VABI GetPixelFormatFromHash_nid_postfix(std::uint8_t hash) {
    return JxrHashLookup_nid_no_patch(hash);
}

std::int64_t APS5_VABI GetImageEncodeIID_nid_postfix(const char* extension, const std::uint32_t** iid) {
    return StoreIid(JxrEncodeIid_nid_no_patch, extension, iid, "GetImageEncodeIID");
}

std::int64_t APS5_VABI GetImageDecodeIID_nid_postfix(const char* extension, const std::uint32_t** iid) {
    return StoreIid(JxrDecodeIid_nid_no_patch, extension, iid, "GetImageDecodeIID");
}

std::int64_t APS5_VABI PKFormatConverter_Initialize_nid_postfix(JxrGuestFormatConverter* converter, void* decoder,
                                                                 char* extension, JxrGuestGuid targetFormat) {
    return InitializeConverter(converter, decoder, extension, targetFormat);
}

std::int64_t APS5_VABI PKAllocAligned_nid_postfix(void** memory, std::size_t size, std::size_t alignment) {
    if (!memory) throw std::invalid_argument("PKAllocAligned requires an output pointer");
    *memory = nullptr;
    if (alignment < sizeof(void*))
        throw std::invalid_argument("PKAllocAligned: alignments below 8 can leave no room for the original pointer");
    constexpr auto maximum = std::numeric_limits<std::size_t>::max();
    if (size > maximum - sizeof(void*) || alignment - 1 > maximum - sizeof(void*) - size)
        throw std::length_error("PKAllocAligned: block size overflows size_t");
    return JxrAllocAligned_nid_no_patch(memory, size, alignment);
}

std::int64_t APS5_VABI PKFreeAligned_nid_postfix(void** memory) {
    return JxrFreeAligned_nid_no_patch(memory);
}

std::int32_t APS5_VABI IDPEmpty_nid_postfix(void* codec) {
    return JxrIdpEmpty_nid_no_patch(codec);
}

std::int32_t APS5_VABI allocateTileInfo_nid_postfix(void* codec) {
    if (!codec) throw std::invalid_argument("allocateTileInfo requires a codec");
    return JxrAllocateTileInfo_nid_no_patch(codec);
}

void APS5_VABI freeTileInfo_nid_postfix(void* codec) {
    if (!codec) throw std::invalid_argument("freeTileInfo requires a codec");
    if (!JxrFreeTileInfo_nid_no_patch(codec))
        throw std::invalid_argument("freeTileInfo: the codec has no tile table");
}

std::int32_t APS5_VABI allocateBitIOInfo_nid_postfix(void* codec) {
    if (!codec) throw std::invalid_argument("allocateBitIOInfo requires a codec");
    return JxrAllocateBitIOInfo_nid_no_patch(codec);
}

std::int32_t APS5_VABI setBitIOPointers_nid_postfix(void* codec) {
    if (!codec) throw std::invalid_argument("setBitIOPointers requires a codec");
    return JxrSetBitIOPointers_nid_no_patch(codec);
}

std::int64_t APS5_VABI PKImageDecode_Initialize_nid_postfix(void* decoder, Jxr::Stream* stream) {
    if (!decoder || !stream) throw std::invalid_argument("PKImageDecode_Initialize requires a decoder and a stream");
    if (!JxrDecodeStreamHasGetPos_nid_no_patch(stream)) throw std::invalid_argument("PKImageDecode_Initialize requires a stream GetPos callback");
    return JxrDecodeInitialize_nid_no_patch(decoder, stream);
}

std::int64_t APS5_VABI PKImageDecode_GetPixelFormat_nid_postfix(void* decoder, JxrGuestGuid* pixelFormat) {
    if (!decoder || !pixelFormat) throw std::invalid_argument("PKImageDecode_GetPixelFormat requires a decoder and an output");
    return JxrDecodeGetPixelFormat_nid_no_patch(decoder, pixelFormat);
}

std::int64_t APS5_VABI PKImageDecode_GetSize_nid_postfix(void* decoder, std::int32_t* width, std::int32_t* height) {
    if (!decoder || !width || !height) throw std::invalid_argument("PKImageDecode_GetSize requires a decoder and outputs");
    return JxrDecodeGetSize_nid_no_patch(decoder, width, height);
}

std::int64_t APS5_VABI PKImageDecode_GetResolution_nid_postfix(void* decoder, float* resolutionX, float* resolutionY) {
    if (!decoder || !resolutionX || !resolutionY) throw std::invalid_argument("PKImageDecode_GetResolution requires a decoder and outputs");
    return JxrDecodeGetResolution_nid_no_patch(decoder, resolutionX, resolutionY);
}

std::int64_t APS5_VABI PKImageDecode_GetFrameCount_nid_postfix(void* decoder, std::uint32_t* count) {
    if (!decoder || !count) throw std::invalid_argument("PKImageDecode_GetFrameCount requires a decoder and an output");
    return JxrDecodeGetFrameCount_nid_no_patch(decoder, count);
}

std::int64_t APS5_VABI PKImageDecode_GetColorContext_nid_postfix(void* decoder, std::uint8_t* buffer, std::uint32_t* size) {
    return JxrDecodeGetColorContext_nid_no_patch(decoder, buffer, size);
}

std::int64_t APS5_VABI PKImageDecode_GetDescriptiveMetadata_nid_postfix(void* decoder, void* metadata) {
    return JxrDecodeGetDescriptiveMetadata_nid_no_patch(decoder, metadata);
}

std::int64_t APS5_VABI PKImageDecode_Release_nid_postfix(void** decoder) {
    if (!decoder || !*decoder) throw std::invalid_argument("PKImageDecode_Release requires a decoder");
    if (!JxrDecodeHasClose_nid_no_patch(*decoder)) throw std::invalid_argument("PKImageDecode_Release requires a stream Close callback when the decoder owns its stream");
    return JxrDecodeRelease_nid_no_patch(decoder);
}

std::int64_t APS5_VABI PKImageDecode_Create_nid_postfix(void** decoder) {
    static const JxrDecodeCallbacks callbacks{
        DecodeInitializeGuest,
        DecodeGetPixelFormatGuest,
        PKImageDecode_GetSize_nid_postfix,
        PKImageDecode_GetResolution_nid_postfix,
        PKImageDecode_GetColorContext_nid_postfix,
        PKImageDecode_GetDescriptiveMetadata_nid_postfix,
        DecodeCopyGuest,
        PKImageDecode_GetFrameCount_nid_postfix,
        DecodeSelectFrameGuest,
        PKImageDecode_Release_nid_postfix};
    if (!decoder) throw std::invalid_argument("PKImageDecode_Create requires an output");
    return JxrDecodeCreateGuest_nid_no_patch(decoder, &callbacks);
}

void* JxrWmpLookupNativeDecoder_nid_no_patch(void* guestDecoder) {
    std::lock_guard lock(wmpDecoderMutex);
    const auto it = wmpDecoders.find(guestDecoder);
    return it == wmpDecoders.end() ? nullptr : JxrWmpDecodeNativeHandle_nid_no_patch(it->second);
}

std::int64_t APS5_VABI PKImageDecode_Create_WMP_nid_postfix(void** decoder) {
    static const JxrDecodeCallbacks callbacks{
        WmpDecodeInitializeGuest,
        WmpDecodeGetPixelFormatGuest,
        WmpDecodeGetSizeGuest,
        WmpDecodeGetResolutionGuest,
        WmpDecodeGetColorContextGuest,
        WmpDecodeGetDescriptiveMetadataGuest,
        WmpDecodeCopyGuest,
        WmpDecodeGetFrameCountGuest,
        WmpDecodeSelectFrameGuest,
        WmpDecodeReleaseGuest};
    if (!decoder) throw std::invalid_argument("PKImageDecode_Create_WMP requires an output");
    GuestArena::HostWrite write(decoder, sizeof(*decoder));
    if (!write.Open() || !GuestWritable_nid_no_patch(decoder, sizeof(*decoder))) {
        throw std::invalid_argument("PKImageDecode_Create_WMP requires a writable output");
    }
    void* pair = nullptr;
    void* guest = nullptr;
    const auto result = JxrWmpDecodeCreate_nid_no_patch(&guest, &pair, &callbacks,
                                                        reinterpret_cast<void*>(&WmpDecodeGetRawStreamGuest));
    if (result < 0) return result;
    if (!GuestCopyOut_nid_no_patch(decoder, &guest, sizeof(guest))) {
        JxrWmpDecodeRelease_nid_no_patch(&guest, pair);
        throw std::invalid_argument("PKImageDecode_Create_WMP failed to write output");
    }
    {
        std::lock_guard lock(wmpDecoderMutex);
        wmpDecoders.emplace(guest, pair);
    }
    return result;
}

}
