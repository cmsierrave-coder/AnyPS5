#include "prx/libc/include/Api.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/general/VabiMacros.hpp"
#include "prx/libSceJxr/Factory.hpp"
#include "prx/libSceJxr/ImageEncode.hpp"
#include "prx/libSceJxr/libSceJxr.hpp"

#include <array>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

constexpr const char* TestJxrPath = "guest_jxr_wmp_test.jxr";
constexpr const char* TestStreamPath = "guest_jxr_stream_test.bin";

struct GuestRect {
    std::int32_t x;
    std::int32_t y;
    std::int32_t width;
    std::int32_t height;
};

struct GuestImageDecode {
    std::int64_t (APS5_VABI* initialize)(GuestImageDecode*, Jxr::Stream*);
    std::int64_t (APS5_VABI* getPixelFormat)(GuestImageDecode*, JxrGuestGuid*);
    std::int64_t (APS5_VABI* getSize)(GuestImageDecode*, std::int32_t*, std::int32_t*);
    std::int64_t (APS5_VABI* getResolution)(GuestImageDecode*, float*, float*);
    std::int64_t (APS5_VABI* getColorContext)(GuestImageDecode*, std::uint8_t*, std::uint32_t*);
    std::int64_t (APS5_VABI* getDescriptiveMetadata)(GuestImageDecode*, void*);
    std::int64_t (APS5_VABI* getRawStream)(GuestImageDecode*, Jxr::Stream**);
    std::int64_t (APS5_VABI* copy)(GuestImageDecode*, const GuestRect*, std::uint8_t*, std::uint32_t);
    std::int64_t (APS5_VABI* getFrameCount)(GuestImageDecode*, std::uint32_t*);
    std::int64_t (APS5_VABI* selectFrame)(GuestImageDecode*, std::uint32_t);
    std::int64_t (APS5_VABI* release)(GuestImageDecode**);
};

struct alignas(8) GuestWmpCodecParam {
    std::int32_t bVerbose;
    std::uint8_t uiDefaultQPIndex;
    std::uint8_t uiDefaultQPIndexYLP;
    std::uint8_t uiDefaultQPIndexYHP;
    std::uint8_t uiDefaultQPIndexU;
    std::uint8_t uiDefaultQPIndexULP;
    std::uint8_t uiDefaultQPIndexUHP;
    std::uint8_t uiDefaultQPIndexV;
    std::uint8_t uiDefaultQPIndexVLP;
    std::uint8_t uiDefaultQPIndexVHP;
    std::uint8_t uiDefaultQPIndexAlpha;
    std::int32_t cfColorFormat;
    std::int32_t bdBitDepth;
    std::int32_t olOverlap;
    std::int32_t bfBitstreamFormat;
    std::size_t cChannel;
    std::uint8_t uAlphaMode;
    std::int32_t sbSubband;
    std::uint8_t uiTrimFlexBits;
    void* pWStream;
    std::size_t cbStream;
    std::uint32_t cNumOfSliceMinus1V;
    std::uint32_t uiTileX[4096];
    std::uint32_t cNumOfSliceMinus1H;
    std::uint32_t uiTileY[4096];
    std::uint8_t nLenMantissaOrShift;
    std::int8_t nExpBias;
    std::int32_t bBlackWhite;
    std::int32_t bUseHardTileBoundaries;
    std::int32_t bProgressiveMode;
    std::int32_t bYUVData;
    std::int32_t bUnscaledArith;
    std::int32_t fMeasurePerf;
};

static_assert(sizeof(GuestWmpCodecParam) == 32880);

void* APS5_VABI Allocate(std::size_t size) { return std::malloc(size); }
void APS5_VABI Free(void* pointer) { std::free(pointer); }
void* APS5_VABI Calloc(std::size_t count, std::size_t size) { return std::calloc(count, size); }
void* APS5_VABI Reallocate(void* pointer, std::size_t size) { return std::realloc(pointer, size); }
void* APS5_VABI Align(std::size_t, std::size_t size) { return std::malloc(size); }
void* APS5_VABI Realign(void* pointer, std::size_t size, std::size_t) { return std::realloc(pointer, size); }
int APS5_VABI PosixAlign(void** pointer, std::size_t, std::size_t size) {
    *pointer = std::malloc(size);
    return *pointer ? 0 : 12;
}

void InitializeHeap() {
    alignas(16) static std::array<std::byte, 0x40> process{};
    alignas(16) static std::array<std::byte, 0x38> libc{};
    alignas(16) static std::array<std::byte, 0x78> replacement{};
    const auto write = [](auto& data, std::size_t offset, auto value) {
        std::memcpy(data.data() + offset, &value, sizeof(value));
    };
    write(process, 0, std::uint64_t{0x40});
    write(process, 8, std::uint32_t{0x4942524f});
    write(process, 0x38, libc.data());
    write(libc, 0, std::uint64_t{0x38});
    write(libc, 0x30, replacement.data());
    write(replacement, 0, std::uint64_t{0x78});
    write(replacement, 8, std::uint64_t{2});
    write(replacement, 0x20, reinterpret_cast<void*>(&Allocate));
    write(replacement, 0x28, reinterpret_cast<void*>(&Free));
    write(replacement, 0x30, reinterpret_cast<void*>(&Calloc));
    write(replacement, 0x38, reinterpret_cast<void*>(&Reallocate));
    write(replacement, 0x40, reinterpret_cast<void*>(&Align));
    write(replacement, 0x48, reinterpret_cast<void*>(&Realign));
    write(replacement, 0x50, reinterpret_cast<void*>(&PosixAlign));
    ApplicationHeapInitialize_nid_no_patch(process.data());
}

void TestEnumConversions() {
    const JxrGuestGuid* target = nullptr;
    assert(PKFormatConverter_EnumConversions_nid_postfix(&JxrGuest_GUID_PKPixelFormat24bppRGB_nid_no_patch, 0,
                                                         &target) == 0);
    assert(target != nullptr);
    assert(std::memcmp(target, &JxrGuest_GUID_PKPixelFormatDontCare_nid_no_patch, sizeof(*target)) != 0);

    const JxrGuestGuid* missing = nullptr;
    assert(PKFormatConverter_EnumConversions_nid_postfix(&JxrGuest_GUID_PKPixelFormat24bppRGB_nid_no_patch, 10000,
                                                         &missing) < 0);
    assert(missing != nullptr);
    assert(std::memcmp(missing, &JxrGuest_GUID_PKPixelFormatDontCare_nid_no_patch, sizeof(*missing)) == 0);
}

void TestFileStreamRoundTrip() {
    void* rawFactory = nullptr;
    assert(PKCreateFactory_nid_postfix(&rawFactory, 0x0101) == 0);
    auto* factory = static_cast<Jxr::Factory*>(rawFactory);

    Jxr::Stream* writeStream = nullptr;
    assert(factory->createStreamFromFilename(&writeStream, TestStreamPath, "w+b") == 0);
    const std::array<std::uint8_t, 4> payload{0x12, 0x34, 0x56, 0x78};
    assert(writeStream->write(writeStream, payload.data(), payload.size()) == 0);
    std::size_t pos = 0;
    assert(writeStream->getPosition(writeStream, &pos) == 0 && pos == 4);
    assert(writeStream->close(&writeStream) == 0 && writeStream == nullptr);

    Jxr::Stream* readStream = nullptr;
    assert(factory->createStreamFromFilename(&readStream, TestStreamPath, "rb") == 0);
    std::array<std::uint8_t, 4> readBack{};
    assert(readStream->read(readStream, readBack.data(), readBack.size()) == 0);
    assert(readBack == payload);
    assert(readStream->close(&readStream) == 0 && readStream == nullptr);

    assert(factory->release(&factory) == 0 && factory == nullptr);
    std::remove(TestStreamPath);
}

void TestWmpEncodeDecodeRoundTrip() {
    void* rawFactory = nullptr;
    assert(PKCreateFactory_nid_postfix(&rawFactory, 0x0101) == 0);
    auto* factory = static_cast<Jxr::Factory*>(rawFactory);

    void* rawCodecFactory = nullptr;
    assert(PKCreateCodecFactory_nid_postfix(&rawCodecFactory, 0x0101) == 0);
    auto* codecFactory = static_cast<Jxr::CodecFactory*>(rawCodecFactory);

    Jxr::Stream* encodeStream = nullptr;
    assert(factory->createStreamFromFilename(&encodeStream, TestJxrPath, "w+b") == 0);

    void* rawEncoder = nullptr;
    assert(codecFactory->createCodec(&JxrGuest_IID_PKImageWmpEncode_nid_no_patch, &rawEncoder) == 0);
    auto* encoder = static_cast<Jxr::ImageEncode*>(rawEncoder);
    assert(encoder->wmp == 1);

    GuestWmpCodecParam param{};
    param.cfColorFormat = 3;
    param.bdBitDepth = 1;
    param.olOverlap = 1;
    param.bfBitstreamFormat = 1;
    param.bProgressiveMode = 1;
    param.uiDefaultQPIndex = 1;
    param.uiDefaultQPIndexAlpha = 1;

    assert(encoder->initialize(encoder, encodeStream, &param, sizeof(param)) == 0);
    assert(encoder->setPixelFormat(encoder, JxrGuest_GUID_PKPixelFormat24bppRGB_nid_no_patch) == 0);
    assert(encoder->setSize(encoder, 16, 16) == 0);
    assert(encoder->setResolution(encoder, 72.0f, 72.0f) == 0);

    std::vector<std::uint8_t> sourcePixels(16 * 16 * 3);
    for (std::size_t i = 0; i < sourcePixels.size(); ++i) {
        sourcePixels[i] = static_cast<std::uint8_t>((i * 37) & 0xffu);
    }
    assert(encoder->writePixels(encoder, 16, sourcePixels.data(), 16 * 3) == 0);
    assert(encoder->terminate(encoder) == 0);
    assert(encoder->release(&encoder) == 0 && encoder == nullptr);

    void* rawDecoder = nullptr;
    assert(codecFactory->createDecoderFromFile(TestJxrPath, &rawDecoder) == 0);
    auto* decoder = static_cast<GuestImageDecode*>(rawDecoder);

    std::int32_t width = 0;
    std::int32_t height = 0;
    assert(decoder->getSize(decoder, &width, &height) == 0 && width == 16 && height == 16);

    JxrGuestGuid format{};
    assert(decoder->getPixelFormat(decoder, &format) == 0);
    assert(std::memcmp(&format, &JxrGuest_GUID_PKPixelFormat24bppRGB_nid_no_patch, sizeof(format)) == 0);

    Jxr::Stream* rawStream = nullptr;
    assert(decoder->getRawStream(decoder, &rawStream) == 0 && rawStream != nullptr);

    std::vector<std::uint8_t> decoded(16 * 16 * 3);
    const GuestRect rect{0, 0, 16, 16};
    assert(decoder->copy(decoder, &rect, decoded.data(), 16 * 3) == 0);
    assert(decoded == sourcePixels);

    assert(decoder->release(&decoder) == 0 && decoder == nullptr);
    assert(codecFactory->release(&codecFactory) == 0 && codecFactory == nullptr);
    assert(factory->release(&factory) == 0 && factory == nullptr);
    std::remove(TestJxrPath);
}

}

int main() {
    InitializeHeap();
    TestEnumConversions();
    TestFileStreamRoundTrip();
    TestWmpEncodeDecodeRoundTrip();
    return 0;
}
