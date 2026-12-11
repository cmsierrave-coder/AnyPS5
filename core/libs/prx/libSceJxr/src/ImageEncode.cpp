#include "prx/libSceJxr/include/Api.hpp"
#include "prx/libc/include/Api.hpp"
#include "prx/libc/include/General.hpp"
#include "prx/libc/include/GuestArena.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" {
std::int64_t JxrWmpEncodeCreate_nid_no_patch(void** pairOut);
std::size_t JxrWmpEncodeParamSize_nid_no_patch();
std::int64_t JxrWmpEncodeInitialize_nid_no_patch(void* guest, void* pairPtr, void* guestStream, void* param, std::size_t paramSize);
std::int64_t JxrWmpEncodeTerminate_nid_no_patch(void* guest, void* pairPtr);
std::int64_t JxrWmpEncodeSetPixelFormat_nid_no_patch(void* guest, void* pairPtr, const void* format);
std::int64_t JxrWmpEncodeSetSize_nid_no_patch(void* guest, void* pairPtr, std::int32_t width, std::int32_t height);
std::int64_t JxrWmpEncodeSetResolution_nid_no_patch(void* guest, void* pairPtr, float x, float y);
std::int64_t JxrWmpEncodeSetColorContext_nid_no_patch(void* guest, void* pairPtr, const std::uint8_t* context, std::uint32_t size);
std::int64_t JxrWmpEncodeSetDescriptiveMetadata_nid_no_patch(void* guest, void* pairPtr, const void* metadata);
std::int64_t JxrWmpEncodeWritePixels_nid_no_patch(void* guest, void* pairPtr, std::uint32_t lines, std::uint8_t* pixels, std::uint32_t stride);
std::int64_t JxrWmpEncodeWritePixelsBandedBegin_nid_no_patch(void* guest, void* pairPtr, void* tempStream);
std::int64_t JxrWmpEncodeWritePixelsBanded_nid_no_patch(void* guest, void* pairPtr, std::uint32_t lines, std::uint8_t* pixels, std::uint32_t stride, std::int32_t lastCall);
std::int64_t JxrWmpEncodeWritePixelsBandedEnd_nid_no_patch(void* guest, void* pairPtr);
std::int64_t JxrWmpEncodeTranscode_nid_no_patch(void* guest, void* pairPtr, void* nativeDecoder, void* param);
std::int64_t JxrWmpEncodeCreateNewFrame_nid_no_patch(void* guest, void* pairPtr, void* param, std::size_t paramSize);
std::int64_t JxrWmpEncodeRelease_nid_no_patch(void* guest, void* pairPtr);
void* JxrWmpLookupNativeDecoder_nid_no_patch(void* guestDecoder);
}

namespace {

constexpr std::int64_t Success = 0;
constexpr std::int64_t NotYetImplemented = -2;
constexpr std::int64_t AbstractMethod = -3;
constexpr std::int64_t OutOfMemory = -101;

Jxr::ImageEncode* Encoder(Jxr::ImageEncode* encoder, const char* function) {
    if (!encoder) throw std::invalid_argument(std::string(function) + " requires an encoder");
    return encoder;
}

std::int64_t APS5_VABI WritePixelsBandedBegin(Jxr::ImageEncode*, Jxr::Stream*) {
    return AbstractMethod;
}

std::int64_t APS5_VABI WritePixelsBanded(Jxr::ImageEncode*, std::uint32_t, std::uint8_t*, std::uint32_t, std::int32_t) {
    return AbstractMethod;
}

std::int64_t APS5_VABI WritePixelsBandedEnd(Jxr::ImageEncode*) {
    return AbstractMethod;
}

std::mutex wmpEncoderMutex;
std::unordered_map<void*, void*> wmpEncoders;

void* FindWmpEncoderPair(Jxr::ImageEncode* encoder, const char* function) {
    if (!encoder) throw std::invalid_argument(std::string(function) + " requires an encoder");
    std::lock_guard lock(wmpEncoderMutex);
    const auto it = wmpEncoders.find(encoder);
    if (it == wmpEncoders.end()) NotImplemented_nid_no_patch(function);
    return it->second;
}

std::int64_t APS5_VABI WmpInitialize(Jxr::ImageEncode* encoder, Jxr::Stream* stream, void* param, std::size_t size) {
    if (!stream || !stream->getPosition) throw std::invalid_argument("PKImageEncode_Initialize requires a stream with GetPos");
    void* pair = FindWmpEncoderPair(encoder, __func__);
    std::vector<std::uint8_t> paramCopy;
    if (size == JxrWmpEncodeParamSize_nid_no_patch()) {
        if (!param) throw std::invalid_argument("PKImageEncode_Initialize requires codec parameters");
        paramCopy.resize(size);
        if (!GuestCopyIn_nid_no_patch(paramCopy.data(), param, size)) throw std::invalid_argument("PKImageEncode_Initialize unreadable parameters");
    }
    return JxrWmpEncodeInitialize_nid_no_patch(encoder, pair, stream, paramCopy.empty() ? nullptr : paramCopy.data(), size);
}

std::int64_t APS5_VABI WmpTerminate(Jxr::ImageEncode* encoder) {
    return JxrWmpEncodeTerminate_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__));
}

std::int64_t APS5_VABI WmpSetPixelFormat(Jxr::ImageEncode* encoder, JxrGuestGuid format) {
    return JxrWmpEncodeSetPixelFormat_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), &format);
}

std::int64_t APS5_VABI WmpSetSize(Jxr::ImageEncode* encoder, std::int32_t width, std::int32_t height) {
    return JxrWmpEncodeSetSize_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), width, height);
}

std::int64_t APS5_VABI WmpSetResolution(Jxr::ImageEncode* encoder, float horizontal, float vertical) {
    return JxrWmpEncodeSetResolution_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), horizontal, vertical);
}

std::int64_t APS5_VABI WmpSetColorContext(Jxr::ImageEncode* encoder, const std::uint8_t* context, std::uint32_t size) {
    return JxrWmpEncodeSetColorContext_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), context, size);
}

std::int64_t APS5_VABI WmpSetDescriptiveMetadata(Jxr::ImageEncode* encoder, const void* metadata) {
    return JxrWmpEncodeSetDescriptiveMetadata_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), metadata);
}

std::int64_t APS5_VABI WmpWritePixels(Jxr::ImageEncode* encoder, std::uint32_t lines, std::uint8_t* pixels, std::uint32_t stride) {
    return JxrWmpEncodeWritePixels_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), lines, pixels, stride);
}

std::int64_t APS5_VABI WmpWriteSource(Jxr::ImageEncode* encoder, void* converter, void* rectangle) {
    return PKImageEncode_WriteSource_nid_postfix(encoder, converter, rectangle);
}

std::int64_t APS5_VABI WmpWritePixelsBandedBegin(Jxr::ImageEncode* encoder, Jxr::Stream* tempStream) {
    return JxrWmpEncodeWritePixelsBandedBegin_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), tempStream);
}

std::int64_t APS5_VABI WmpWritePixelsBanded(Jxr::ImageEncode* encoder, std::uint32_t lines, std::uint8_t* pixels, std::uint32_t stride, std::int32_t lastCall) {
    return JxrWmpEncodeWritePixelsBanded_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__), lines, pixels, stride, lastCall);
}

std::int64_t APS5_VABI WmpWritePixelsBandedEnd(Jxr::ImageEncode* encoder) {
    return JxrWmpEncodeWritePixelsBandedEnd_nid_no_patch(encoder, FindWmpEncoderPair(encoder, __func__));
}

std::int64_t APS5_VABI WmpTranscode(Jxr::ImageEncode* encoder, void* decoder, void* param) {
    void* pair = FindWmpEncoderPair(encoder, __func__);
    void* nativeDecoder = JxrWmpLookupNativeDecoder_nid_no_patch(decoder);
    if (!nativeDecoder) NotImplemented_nid_no_patch(__func__);
    std::array<std::uint8_t, 56> paramCopy{};
    if (param && !GuestCopyIn_nid_no_patch(paramCopy.data(), param, paramCopy.size())) {
        throw std::invalid_argument("PKImageEncode_Transcode unreadable parameters");
    }
    return JxrWmpEncodeTranscode_nid_no_patch(encoder, pair, nativeDecoder, param ? paramCopy.data() : nullptr);
}

std::int64_t APS5_VABI WmpCreateNewFrame(Jxr::ImageEncode* encoder, void* param, std::size_t size) {
    void* pair = FindWmpEncoderPair(encoder, __func__);
    std::vector<std::uint8_t> paramCopy;
    if (size == JxrWmpEncodeParamSize_nid_no_patch()) {
        if (!param) throw std::invalid_argument("PKImageEncode_CreateNewFrame requires codec parameters");
        paramCopy.resize(size);
        if (!GuestCopyIn_nid_no_patch(paramCopy.data(), param, size)) throw std::invalid_argument("PKImageEncode_CreateNewFrame unreadable parameters");
    }
    return JxrWmpEncodeCreateNewFrame_nid_no_patch(encoder, pair, paramCopy.empty() ? nullptr : paramCopy.data(), size);
}

std::int64_t APS5_VABI WmpRelease(Jxr::ImageEncode** encoder) {
    if (!encoder || !*encoder || !(*encoder)->stream || !(*encoder)->stream->close) {
        throw std::invalid_argument("PKImageEncode_Release requires an encoder with a stream");
    }
    auto* guest = *encoder;
    void* pair = nullptr;
    {
        std::lock_guard lock(wmpEncoderMutex);
        const auto it = wmpEncoders.find(guest);
        if (it == wmpEncoders.end()) NotImplemented_nid_no_patch(__func__);
        pair = it->second;
        wmpEncoders.erase(it);
    }
    const auto result = JxrWmpEncodeRelease_nid_no_patch(guest, pair);
    PKFree_nid_postfix(reinterpret_cast<void**>(encoder));
    return result;
}

}

extern "C" {

std::int64_t APS5_VABI PKImageEncode_SetPixelFormat_nid_postfix(Jxr::ImageEncode* encoder, JxrGuestGuid format) {
    Encoder(encoder, __func__)->pixelFormat = format;
    return Success;
}

std::int64_t APS5_VABI PKImageEncode_SetSize_nid_postfix(Jxr::ImageEncode* encoder, std::int32_t width, std::int32_t height) {
    Encoder(encoder, __func__)->width = static_cast<std::uint32_t>(width);
    encoder->height = static_cast<std::uint32_t>(height);
    return Success;
}

std::int64_t APS5_VABI PKImageEncode_SetResolution_nid_postfix(Jxr::ImageEncode* encoder, float horizontal, float vertical) {
    Encoder(encoder, __func__)->resolutionX = horizontal;
    encoder->resolutionY = vertical;
    return Success;
}

std::int64_t APS5_VABI PKImageEncode_SetColorContext_nid_postfix(Jxr::ImageEncode*, const std::uint8_t*, std::uint32_t) {
    return NotYetImplemented;
}

std::int64_t APS5_VABI PKImageEncode_SetDescriptiveMetadata_nid_postfix(Jxr::ImageEncode*, const void*) {
    return NotYetImplemented;
}

std::int64_t APS5_VABI PKImageEncode_WritePixels_nid_postfix(Jxr::ImageEncode*, std::uint32_t, std::uint8_t*, std::uint32_t) {
    return AbstractMethod;
}

std::int64_t APS5_VABI PKImageEncode_Initialize_nid_postfix(Jxr::ImageEncode* encoder, Jxr::Stream* stream, void*, std::size_t) {
    Encoder(encoder, __func__)->stream = stream;
    encoder->pixelFormat = JxrGuest_GUID_PKPixelFormatDontCare_nid_no_patch;
    encoder->resolutionX = 96;
    encoder->resolutionY = 96;
    encoder->frames = 1;
    if (!stream || !stream->getPosition) throw std::invalid_argument("PKImageEncode_Initialize requires a stream with GetPos");
    return stream->getPosition(stream, &encoder->start);
}

std::int64_t APS5_VABI PKImageEncode_Release_nid_postfix(Jxr::ImageEncode** encoder) {
    if (!encoder || !*encoder || !(*encoder)->stream || !(*encoder)->stream->close)
        throw std::invalid_argument("PKImageEncode_Release requires an encoder with a stream");
    (*encoder)->stream->close(&(*encoder)->stream);
    return PKFree_nid_postfix(reinterpret_cast<void**>(encoder));
}

std::int64_t APS5_VABI PKImageEncode_Create_nid_postfix(Jxr::ImageEncode** encoder) {
    if (!encoder) throw std::invalid_argument("PKImageEncode_Create requires an output");
    *encoder = static_cast<Jxr::ImageEncode*>(calloc_nid_postfix(1, sizeof(Jxr::ImageEncode)));
    if (!*encoder) return OutOfMemory;
    auto* created = *encoder;
    created->initialize = &PKImageEncode_Initialize_nid_postfix;
    created->terminate = reinterpret_cast<decltype(created->terminate)>(&PKImageEncode_Terminate_nid_postfix);
    created->setPixelFormat = &PKImageEncode_SetPixelFormat_nid_postfix;
    created->setSize = &PKImageEncode_SetSize_nid_postfix;
    created->setResolution = &PKImageEncode_SetResolution_nid_postfix;
    created->setColorContext = &PKImageEncode_SetColorContext_nid_postfix;
    created->setDescriptiveMetadata = &PKImageEncode_SetDescriptiveMetadata_nid_postfix;
    created->writePixels = &PKImageEncode_WritePixels_nid_postfix;
    created->writePixelsBandedBegin = &WritePixelsBandedBegin;
    created->writePixelsBanded = &WritePixelsBanded;
    created->writePixelsBandedEnd = &WritePixelsBandedEnd;
    created->createNewFrame = reinterpret_cast<decltype(created->createNewFrame)>(&PKImageEncode_CreateNewFrame_nid_postfix);
    created->release = &PKImageEncode_Release_nid_postfix;
    created->wmp = 0;
    return Success;
}

std::int64_t APS5_VABI PKImageEncode_Create_WMP_nid_postfix(Jxr::ImageEncode** encoder) {
    if (!encoder) throw std::invalid_argument("PKImageEncode_Create_WMP requires an output");
    GuestArena::HostWrite write(encoder, sizeof(*encoder));
    if (!write.Open() || !GuestWritable_nid_no_patch(encoder, sizeof(*encoder))) {
        throw std::invalid_argument("PKImageEncode_Create_WMP requires a writable output");
    }
    auto* created = static_cast<Jxr::ImageEncode*>(calloc_nid_postfix(1, sizeof(Jxr::ImageEncode)));
    if (!created) return OutOfMemory;
    void* pair = nullptr;
    const auto pairResult = JxrWmpEncodeCreate_nid_no_patch(&pair);
    if (pairResult < 0) {
        free_nid_postfix(created);
        return pairResult;
    }
    created->initialize = &WmpInitialize;
    created->terminate = &WmpTerminate;
    created->setPixelFormat = &WmpSetPixelFormat;
    created->setSize = &WmpSetSize;
    created->setResolution = &WmpSetResolution;
    created->setColorContext = &WmpSetColorContext;
    created->setDescriptiveMetadata = &WmpSetDescriptiveMetadata;
    created->writePixels = &WmpWritePixels;
    created->writeSource = &WmpWriteSource;
    created->writePixelsBandedBegin = &WmpWritePixelsBandedBegin;
    created->writePixelsBanded = &WmpWritePixelsBanded;
    created->writePixelsBandedEnd = &WmpWritePixelsBandedEnd;
    created->transcode = &WmpTranscode;
    created->createNewFrame = &WmpCreateNewFrame;
    created->release = &WmpRelease;
    created->wmp = 1;
    if (!GuestCopyOut_nid_no_patch(encoder, &created, sizeof(created))) {
        JxrWmpEncodeRelease_nid_no_patch(created, pair);
        PKFree_nid_postfix(reinterpret_cast<void**>(&created));
        throw std::invalid_argument("PKImageEncode_Create_WMP failed to write output");
    }
    {
        std::lock_guard lock(wmpEncoderMutex);
        wmpEncoders.emplace(created, pair);
    }
    return Success;
}

}
