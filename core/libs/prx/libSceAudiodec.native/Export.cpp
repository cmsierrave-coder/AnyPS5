#include "prx/libSceAudiodec.native/include/Api.hpp"
#include "prx/libSceAudiodec/include/Api.hpp"
#include "prx/libSceAudiodec/src/Codecs.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include "SceTypes.hpp"
#include "prx/libc/include/General.hpp"

namespace {

constexpr int AudiodecErrorApiFail = static_cast<int>(0x807F0000u);
constexpr int AudiodecErrorInvalidType = static_cast<int>(0x807F0001u);
constexpr int AudiodecErrorArgument = static_cast<int>(0x807F0002u);
constexpr int AudiodecErrorInvalidParamSize = static_cast<int>(0x807F0004u);
constexpr int AudiodecErrorInvalidBsiInfoSize = static_cast<int>(0x807F0005u);
constexpr int AudiodecErrorInvalidAuInfoSize = static_cast<int>(0x807F0006u);
constexpr int AudiodecErrorInvalidPcmItemSize = static_cast<int>(0x807F0007u);
constexpr int AudiodecErrorInvalidCtrlPointer = static_cast<int>(0x807F0008u);
constexpr int AudiodecErrorInvalidParamPointer = static_cast<int>(0x807F0009u);
constexpr int AudiodecErrorInvalidBsiInfoPointer = static_cast<int>(0x807F000Au);
constexpr int AudiodecErrorInvalidAuInfoPointer = static_cast<int>(0x807F000Bu);
constexpr int AudiodecErrorInvalidPcmItemPointer = static_cast<int>(0x807F000Cu);
constexpr int AudiodecErrorInvalidAuPointer = static_cast<int>(0x807F000Du);
constexpr int AudiodecErrorInvalidPcmPointer = static_cast<int>(0x807F000Eu);
constexpr int AudiodecErrorInvalidHandle = static_cast<int>(0x807F000Fu);
constexpr int AudiodecErrorInvalidWordLength = static_cast<int>(0x807F0010u);
constexpr int AudiodecErrorInvalidAuSize = static_cast<int>(0x807F0011u);
constexpr int AudiodecErrorInvalidPcmSize = static_cast<int>(0x807F0012u);
constexpr int AudiodecErrorM4aacInvalidSamplingFreq = static_cast<int>(0x807F0300u);
constexpr int AudiodecErrorM4aacInvalidEnableHeaac = static_cast<int>(0x807F0302u);
constexpr int AudiodecErrorM4aacInvalidConfigNumber = static_cast<int>(0x807F0303u);
constexpr int AudiodecErrorM4aacInvalidMaxChannels = static_cast<int>(0x807F0304u);
constexpr int AudiodecErrorM4aacInvalidEnableNondelayOutput = static_cast<int>(0x807F0305u);
constexpr int AudiodecErrorM4aacInvalidSurroundChannelInterleaveOrder = static_cast<int>(0x807F0306u);
constexpr int AudiodecErrorAt9InvalidConfigData = static_cast<int>(0x807F1000u);
constexpr int AudiodecErrorInvalidPriority = static_cast<int>(0x807FF000u);
constexpr int AudiodecErrorAlreadyRegistered = static_cast<int>(0x80930009u);
constexpr int AudiodecErrorNotRegistered = static_cast<int>(0x8093000Au);

constexpr std::uint32_t TypeAt9 = 1u;
constexpr std::uint32_t TypeMp3 = 2u;
constexpr std::uint32_t TypeM4aac = 3u;
constexpr std::uint32_t M4aacConfigAdts = 1u;
constexpr std::uint32_t M4aacConfigRaw = 2u;
constexpr std::int32_t M4aacResultDecodeError = -4;
constexpr std::int32_t M4aacResultInsufficientData = -5;

struct Instance {
    std::uint32_t codecType = 0;
    std::unique_ptr<Audiodec::Decoder> decoder;
    Audiodec::At9Format at9{};
    std::uint32_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint32_t surroundChannelInterleaveOrder = 0;
};

struct NativeContext {
    std::uint32_t ajmiId = 0;
    std::uint32_t ajmId = 0;
    std::uint32_t registeredMask = 0;
    std::array<Instance, 64> instances{};
};

union ParamBuffer {
    AudiodecParamAt9 at9;
    AudiodecParamMp3 mp3;
    AudiodecParamM4aac m4aac;
    std::byte bytes[32];
};

union InfoBuffer {
    AudiodecAt9Info at9;
    AudiodecMp3Info mp3;
    AudiodecM4aacInfo m4aac;
};

alignas(8) unsigned char g_moduleContext[32]{};
std::mutex g_mutex;
std::uint32_t g_nextContextId = 1u;
std::unordered_map<std::uint64_t, std::unique_ptr<NativeContext>> g_contexts;

std::uint64_t ContextKey(std::uint32_t ajmiId, std::uint32_t ajmId) {
    return (static_cast<std::uint64_t>(ajmiId) << 32) | ajmId;
}

template <typename T>
bool ReadGuest(T& value, const T* source) {
    const int savedErrno = errno;
    const bool copied = GuestCopyIn_nid_no_patch(&value, source, sizeof(T));
    errno = savedErrno;
    return copied;
}

template <typename T>
bool WriteGuest(T* destination, const T& value) {
    const int savedErrno = errno;
    const bool copied = GuestCopyOut_nid_no_patch(destination, &value, sizeof(T));
    errno = savedErrno;
    return copied;
}

bool CopyInBytes(void* destination, const void* source, std::size_t size) {
    if (source == nullptr) return false;
    const int savedErrno = errno;
    const bool copied = GuestCopyIn_nid_no_patch(destination, source, size);
    errno = savedErrno;
    return copied;
}

bool CopyOutBytes(void* destination, const void* source, std::size_t size) {
    if (destination == nullptr) return false;
    const int savedErrno = errno;
    const bool copied = GuestCopyOut_nid_no_patch(destination, source, size);
    errno = savedErrno;
    return copied;
}

bool IsSupportedCodec(std::uint32_t codecType) {
    return codecType == TypeAt9 || codecType == TypeMp3 || codecType == TypeM4aac;
}

bool IsValidCodecType(std::uint32_t codecType) {
    switch (codecType) {
    case 1: case 2: case 3: case 4: case 6: case 10: case 11: case 12: return true;
    default: return false;
    }
}

void EnsureModuleContextLocked() {
    std::uint32_t ids[2]{};
    std::memcpy(ids, g_moduleContext, sizeof(ids));
    if (ids[0] != 0 && ids[1] != 0 && g_contexts.contains(ContextKey(ids[0], ids[1]))) return;
    auto entry = std::make_unique<NativeContext>();
    entry->ajmiId = g_nextContextId++;
    entry->ajmId = g_nextContextId++;
    ids[0] = entry->ajmiId;
    ids[1] = entry->ajmId;
    std::memset(g_moduleContext, 0, sizeof(g_moduleContext));
    std::memcpy(g_moduleContext, ids, sizeof(ids));
    g_contexts.emplace(ContextKey(entry->ajmiId, entry->ajmId), std::move(entry));
}

NativeContext* FindContextLocked(const void* guestContext) {
    if (guestContext == nullptr) return nullptr;
    if (guestContext == g_moduleContext) {
        EnsureModuleContextLocked();
    }
    std::uint32_t ids[2]{};
    if (!CopyInBytes(ids, guestContext, sizeof(ids))) return nullptr;
    if (ids[0] == 0 && ids[1] == 0) return nullptr;
    const auto it = g_contexts.find(ContextKey(ids[0], ids[1]));
    return it == g_contexts.end() ? nullptr : it->second.get();
}

Instance* FindInstance(NativeContext& ctx, std::uint32_t handle) {
    if (handle == 0 || handle > ctx.instances.size()) return nullptr;
    Instance& instance = ctx.instances[static_cast<std::size_t>(handle - 1u)];
    return instance.decoder ? &instance : nullptr;
}

int ValidateWordSize(std::int32_t wordSize, std::uint32_t codecType) {
    if (wordSize == Audiodec::WORD_SIZE_16BIT) return 0;
    if (wordSize == Audiodec::WORD_SIZE_FLOAT && codecType != TypeMp3) return 0;
    return AudiodecErrorInvalidWordLength;
}

void FillAt9Info(AudiodecAt9Info* info, const Audiodec::At9Format& format) {
    const std::uint32_t superframeSamples = format.frameSamples * format.framesInSuperframe;
    info->ui_channel = format.channels;
    info->ui_bitrate = static_cast<std::uint32_t>(static_cast<std::uint64_t>(format.superframeSize) * 8 * format.sampleRate / superframeSamples);
    info->ui_sampling_rate = format.sampleRate;
    info->ui_super_frame_size = format.superframeSize;
    info->ui_frames_in_super_frame = format.framesInSuperframe;
    info->ui_next_frame_size = format.superframeSize;
    info->ui_frame_samples = format.frameSamples;
    info->i_result = 0;
}

void FillMp3Info(AudiodecMp3Info* info, const Audiodec::Mp3Header& header) {
    info->ui_header = header.word;
    info->uc_crc = header.crc;
    info->uc_mode = header.mode;
    info->uc_mode_extension = header.modeExtension;
    info->uc_copyright = header.copyright;
    info->uc_original = header.original;
    info->uc_emphasis = header.emphasis;
    info->uc_reserved[0] = 0;
    info->uc_reserved[1] = 0;
    info->i_result = 0;
}

int CreateAac(const AudiodecParamM4aac* param, AudiodecM4aacInfo* info, Instance& instance) {
    std::uint32_t enableNondelayOutput = 0;
    std::uint32_t surroundChannelInterleaveOrder = 0;
    const auto* bytes = reinterpret_cast<const std::byte*>(param);
    if (param->ui_size >= 28) std::memcpy(&enableNondelayOutput, bytes + 24, sizeof(enableNondelayOutput));
    if (enableNondelayOutput > 1) return AudiodecErrorM4aacInvalidEnableNondelayOutput;
    if (param->ui_size == 32) std::memcpy(&surroundChannelInterleaveOrder, bytes + 28, sizeof(surroundChannelInterleaveOrder));
    if (surroundChannelInterleaveOrder > 2) return AudiodecErrorM4aacInvalidSurroundChannelInterleaveOrder;
    if (param->ui_config_number != M4aacConfigAdts && param->ui_config_number != M4aacConfigRaw) return AudiodecErrorM4aacInvalidConfigNumber;
    const std::uint32_t sampleRate = Audiodec::AacSampleRate(param->ui_sampling_freq_index);
    if (param->ui_config_number == M4aacConfigRaw && sampleRate == 0) return AudiodecErrorM4aacInvalidSamplingFreq;
    if (param->ui_max_channels != 1 && param->ui_max_channels != 2 && param->ui_max_channels != 6 && param->ui_max_channels != 8) return AudiodecErrorM4aacInvalidMaxChannels;
    if (param->ui_enable_heaac > 1 || (param->ui_enable_heaac == 1 && param->ui_max_channels > 2)) return AudiodecErrorM4aacInvalidEnableHeaac;
    const std::uint32_t channels = param->ui_max_channels;
    instance.decoder = Audiodec::CreateAac(param->i_bw_pcm, param->ui_config_number == M4aacConfigAdts, param->ui_sampling_freq_index, channels, param->ui_enable_heaac == 1);
    instance.channels = channels;
    instance.sampleRate = sampleRate;
    instance.surroundChannelInterleaveOrder = surroundChannelInterleaveOrder;
    info->ui_sampling_freq = sampleRate;
    info->ui_number_of_channels = channels;
    info->ui_heaac = 0;
    info->i_result = 0;
    return 0;
}

int LoadDecodeInfo(const AudiodecCtrl& localCtrl, std::uint32_t codecType, InfoBuffer& info) {
    std::uint32_t infoSize = 0;
    if (!CopyInBytes(&infoSize, localCtrl.pBsiInfo, sizeof(infoSize))) return AudiodecErrorInvalidBsiInfoPointer;
    if (codecType == TypeAt9) {
        std::uint32_t paramSize = 0;
        if (!CopyInBytes(&paramSize, localCtrl.pParam, sizeof(paramSize))) return AudiodecErrorInvalidParamPointer;
        if (paramSize != sizeof(AudiodecParamAt9)) return AudiodecErrorInvalidParamSize;
        if (infoSize != sizeof(AudiodecAt9Info)) return AudiodecErrorInvalidBsiInfoSize;
        return CopyInBytes(&info.at9, localCtrl.pBsiInfo, sizeof(info.at9)) ? 0 : AudiodecErrorInvalidBsiInfoPointer;
    }
    const std::size_t expected = codecType == TypeMp3 ? sizeof(AudiodecMp3Info) : sizeof(AudiodecM4aacInfo);
    if (infoSize != expected) return AudiodecErrorInvalidBsiInfoSize;
    return CopyInBytes(&info, localCtrl.pBsiInfo, expected) ? 0 : AudiodecErrorInvalidBsiInfoPointer;
}

int DecodeInternal(void* context, std::uint32_t handle, AudiodecCtrl* ctrl, std::int32_t priority, std::uint32_t decode2) {
    if (context == nullptr) return AudiodecErrorArgument;
    if (ctrl == nullptr) return AudiodecErrorInvalidCtrlPointer;
    AudiodecCtrl localCtrl{};
    if (!ReadGuest(localCtrl, ctrl)) return AudiodecErrorInvalidCtrlPointer;
    if (localCtrl.pParam == nullptr) return AudiodecErrorInvalidParamPointer;
    if (localCtrl.pBsiInfo == nullptr) return AudiodecErrorInvalidBsiInfoPointer;
    if (localCtrl.pAuInfo == nullptr) return AudiodecErrorInvalidAuInfoPointer;
    AudiodecAuInfo auInfo{};
    if (!ReadGuest(auInfo, localCtrl.pAuInfo)) return AudiodecErrorInvalidAuInfoPointer;
    if (auInfo.p_au_addr == nullptr) return AudiodecErrorInvalidAuPointer;
    if (localCtrl.pPcmItem == nullptr) return AudiodecErrorInvalidPcmItemPointer;
    AudiodecPcmItem pcmItem{};
    if (!ReadGuest(pcmItem, localCtrl.pPcmItem)) return AudiodecErrorInvalidPcmItemPointer;
    if (pcmItem.p_pcm_addr == nullptr) return AudiodecErrorInvalidPcmPointer;
    if (auInfo.ui_au_size == 0 || auInfo.ui_au_size == 0xFFFFFFFFu) return AudiodecErrorInvalidAuSize;
    if (pcmItem.ui_pcm_size == 0 || pcmItem.ui_pcm_size == 0xFFFFFFFFu) return AudiodecErrorInvalidPcmSize;
    if (auInfo.ui_size != 0x18) return AudiodecErrorInvalidAuInfoSize;
    if (pcmItem.ui_size != 0x18) return AudiodecErrorInvalidPcmItemSize;
    if (static_cast<std::uint32_t>(priority - 20) > 80u) return AudiodecErrorInvalidPriority;
    static_cast<void>(decode2);

    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    Instance* instance = ctx != nullptr ? FindInstance(*ctx, handle) : nullptr;
    if (instance == nullptr) {
        if (context == g_moduleContext) {
            return sceAudiodecDecode(static_cast<int32_t>(handle), ctrl);
        }
        return AudiodecErrorInvalidHandle;
    }

    InfoBuffer info{};
    if (const int result = LoadDecodeInfo(localCtrl, instance->codecType, info); result != 0) return result;

    constexpr std::size_t MaxCopyStep = 64 * 1024;
    const auto* au = static_cast<const std::uint8_t*>(auInfo.p_au_addr);
    std::vector<std::uint8_t> auData;
    for (std::size_t wanted; (wanted = instance->decoder->InputBytes(auData.data(), auData.size(), auInfo.ui_au_size)) > auData.size();) {
        const std::size_t old = auData.size();
        auData.resize(old + std::min(wanted - old, MaxCopyStep));
        if (!CopyInBytes(auData.data() + old, au + old, auData.size() - old)) return AudiodecErrorInvalidAuPointer;
    }

    std::vector<std::uint8_t> pcmData;
    const Audiodec::DecodeResult decoded = instance->decoder->Decode(auData.data(), static_cast<std::uint32_t>(auData.size()), pcmData, pcmItem.ui_pcm_size);
    if (instance->codecType == TypeM4aac) {
        if (instance->surroundChannelInterleaveOrder != 0 && decoded.channels > 2) {
            throw std::runtime_error("M4AAC surround channel interleave order " + std::to_string(instance->surroundChannelInterleaveOrder) + " is not implemented for " + std::to_string(decoded.channels) + " decoded channels");
        }
        info.m4aac.i_result = decoded.status == Audiodec::DecodeStatus::InvalidData ? M4aacResultDecodeError
            : decoded.status == Audiodec::DecodeStatus::PartialInput ? M4aacResultInsufficientData : 0;
        if (decoded.channels != 0) {
            info.m4aac.ui_sampling_freq = decoded.sampleRate;
            info.m4aac.ui_number_of_channels = decoded.channels;
            info.m4aac.ui_heaac = decoded.highEfficiency;
        }
        if (!CopyOutBytes(localCtrl.pBsiInfo, &info.m4aac, sizeof(info.m4aac))) return AudiodecErrorInvalidBsiInfoPointer;
    }
    if (decoded.status == Audiodec::DecodeStatus::NotEnoughRoom) return AudiodecErrorInvalidPcmSize;
    if (decoded.status != Audiodec::DecodeStatus::Ok) {
        auInfo.ui_au_size = 0;
        pcmItem.ui_pcm_size = 0;
        if (!CopyOutBytes(localCtrl.pAuInfo, &auInfo, sizeof(auInfo))) return AudiodecErrorInvalidAuInfoPointer;
        if (!CopyOutBytes(localCtrl.pPcmItem, &pcmItem, sizeof(pcmItem))) return AudiodecErrorInvalidPcmItemPointer;
        return AudiodecErrorApiFail;
    }
    if (decoded.produced > 0 && !CopyOutBytes(pcmItem.p_pcm_addr, pcmData.data(), decoded.produced)) return AudiodecErrorInvalidPcmPointer;
    if (instance->codecType == TypeMp3) {
        FillMp3Info(&info.mp3, decoded.mp3);
        if (!CopyOutBytes(localCtrl.pBsiInfo, &info.mp3, sizeof(info.mp3))) return AudiodecErrorInvalidBsiInfoPointer;
    }
    if (instance->codecType == TypeAt9) {
        FillAt9Info(&info.at9, instance->at9);
        if (!CopyOutBytes(localCtrl.pBsiInfo, &info.at9, sizeof(info.at9))) return AudiodecErrorInvalidBsiInfoPointer;
    }
    auInfo.ui_au_size = static_cast<std::uint32_t>(decoded.consumed);
    pcmItem.ui_pcm_size = static_cast<std::uint32_t>(decoded.produced);
    if (!CopyOutBytes(localCtrl.pAuInfo, &auInfo, sizeof(auInfo))) return AudiodecErrorInvalidAuInfoPointer;
    if (!CopyOutBytes(localCtrl.pPcmItem, &pcmItem, sizeof(pcmItem))) return AudiodecErrorInvalidPcmItemPointer;
    return 0;
}

} // namespace

extern "C" {

int APS5_VABI sceAudiodecClearContextEx(void* context, std::uint32_t handle) {
    if (context == nullptr) return AudiodecErrorArgument;
    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    if (ctx == nullptr) return AudiodecErrorInvalidHandle;
    Instance* instance = FindInstance(*ctx, handle);
    if (instance == nullptr) return AudiodecErrorInvalidHandle;
    instance->decoder->Reset();
    return 0;
}

int APS5_VABI sceAudiodecCreateDecoderEx(void* context, AudiodecCtrl* ctrl, std::uint32_t codecType) {
    if (context == nullptr) return AudiodecErrorArgument;
    if (ctrl == nullptr) return AudiodecErrorInvalidCtrlPointer;
    AudiodecCtrl localCtrl{};
    if (!ReadGuest(localCtrl, ctrl)) return AudiodecErrorInvalidCtrlPointer;
    if (localCtrl.pParam == nullptr) return AudiodecErrorInvalidParamPointer;
    if (localCtrl.pBsiInfo == nullptr) return AudiodecErrorInvalidBsiInfoPointer;
    if (!IsValidCodecType(codecType)) {
        return AudiodecErrorInvalidType;
    }
    if (!IsSupportedCodec(codecType)) {
        NotImplemented_nid_no_patch(__func__);
        return 0;
    }

    std::uint32_t paramSize = 0;
    if (!ReadGuest(paramSize, static_cast<const std::uint32_t*>(localCtrl.pParam))) {
        return AudiodecErrorInvalidParamPointer;
    }
    std::uint32_t bsiInfoSize = 0;
    if (!ReadGuest(bsiInfoSize, static_cast<const std::uint32_t*>(localCtrl.pBsiInfo))) {
        return AudiodecErrorInvalidBsiInfoPointer;
    }
    if (codecType == TypeAt9) {
        if (paramSize != sizeof(AudiodecParamAt9)) return AudiodecErrorInvalidParamSize;
        if (bsiInfoSize != sizeof(AudiodecAt9Info)) return AudiodecErrorInvalidBsiInfoSize;
    } else if (codecType == TypeMp3) {
        if (paramSize != sizeof(AudiodecParamMp3)) return AudiodecErrorInvalidParamSize;
        if (bsiInfoSize != sizeof(AudiodecMp3Info)) return AudiodecErrorInvalidBsiInfoSize;
    } else {
        if (paramSize != sizeof(AudiodecParamM4aac) && paramSize != 28u && paramSize != 32u) return AudiodecErrorInvalidParamSize;
        if (bsiInfoSize != sizeof(AudiodecM4aacInfo)) return AudiodecErrorInvalidBsiInfoSize;
    }

    ParamBuffer param{};
    InfoBuffer info{};
    if (!CopyInBytes(&param, localCtrl.pParam, paramSize)) return AudiodecErrorInvalidParamPointer;
    if (!CopyInBytes(&info, localCtrl.pBsiInfo, bsiInfoSize)) return AudiodecErrorInvalidBsiInfoPointer;
    if (const int wordError = ValidateWordSize(param.mp3.i_bw_pcm, codecType); wordError != 0) return wordError;

    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    if (ctx == nullptr) return AudiodecErrorArgument;
    if ((ctx->registeredMask & (1u << codecType)) == 0u) return AudiodecErrorArgument;

    for (std::size_t i = 0; i < ctx->instances.size(); ++i) {
        Instance& instance = ctx->instances[i];
        if (instance.decoder) continue;
        instance = {};
        instance.codecType = codecType;
        if (codecType == TypeAt9) {
            instance.decoder = Audiodec::CreateAt9(param.at9.i_bw_pcm, param.at9.ui_config_data, instance.at9);
            if (!instance.decoder) return AudiodecErrorAt9InvalidConfigData;
            FillAt9Info(&info.at9, instance.at9);
            if (!CopyOutBytes(localCtrl.pBsiInfo, &info.at9, bsiInfoSize)) {
                instance = {};
                return AudiodecErrorInvalidBsiInfoPointer;
            }
        } else if (codecType == TypeMp3) {
            instance.decoder = Audiodec::CreateMp3(param.mp3.i_bw_pcm);
        } else {
            if (const int result = CreateAac(&param.m4aac, &info.m4aac, instance); result != 0) {
                instance = {};
                return result;
            }
            if (!CopyOutBytes(localCtrl.pBsiInfo, &info.m4aac, bsiInfoSize)) {
                instance = {};
                return AudiodecErrorInvalidBsiInfoPointer;
            }
        }
        return static_cast<int>(i + 1u);
    }
    return AudiodecErrorApiFail;
}

int APS5_VABI sceAudiodecDecode2(std::uint32_t handle, AudiodecCtrl* ctrl) {
    return DecodeInternal(g_moduleContext, handle, ctrl, 40, 1);
}

int APS5_VABI sceAudiodecDecode2Ex(void* context, std::uint32_t handle, AudiodecCtrl* ctrl) {
    return DecodeInternal(context, handle, ctrl, 40, 1);
}

int APS5_VABI sceAudiodecDecode2WithPriority(std::uint32_t handle, AudiodecCtrl* ctrl, std::int32_t priority) {
    return DecodeInternal(g_moduleContext, handle, ctrl, priority, 1);
}

int APS5_VABI sceAudiodecDecode2WithPriorityEx(void* context, std::uint32_t handle, AudiodecCtrl* ctrl, std::int32_t priority) {
    return DecodeInternal(context, handle, ctrl, priority, 1);
}

int APS5_VABI sceAudiodecDecodeEx(void* context, std::uint32_t handle, AudiodecCtrl* ctrl) {
    return DecodeInternal(context, handle, ctrl, 40, 0);
}

int APS5_VABI sceAudiodecDecodeWithPriority(std::uint32_t handle, AudiodecCtrl* ctrl, std::int32_t priority) {
    return DecodeInternal(g_moduleContext, handle, ctrl, priority, 0);
}

int APS5_VABI sceAudiodecDecodeWithPriorityEx(void* context, std::uint32_t handle, AudiodecCtrl* ctrl, std::int32_t priority) {
    return DecodeInternal(context, handle, ctrl, priority, 0);
}

int APS5_VABI sceAudiodecDeleteDecoderEx(void* context, std::uint32_t handle) {
    if (context == nullptr) return AudiodecErrorArgument;
    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    if (ctx == nullptr) return AudiodecErrorInvalidHandle;
    Instance* instance = FindInstance(*ctx, handle);
    if (instance == nullptr) return AudiodecErrorInvalidHandle;
    *instance = {};
    return 0;
}

int APS5_VABI sceAudiodecGetAjmContext(const void* context, std::uint32_t* ajmiContext, std::uint32_t* ajmContext) {
    if (context == nullptr) return AudiodecErrorArgument;
    std::uint32_t ids[2];
    if (!CopyInBytes(ids, context, sizeof(ids))) return AudiodecErrorArgument;
    if (ajmiContext != nullptr && !WriteGuest(ajmiContext, ids[0])) {
        return AudiodecErrorArgument;
    }
    if (ajmContext != nullptr && !WriteGuest(ajmContext, ids[1])) {
        return AudiodecErrorArgument;
    }
    return 0;
}

int APS5_VABI sceAudiodecGetContext(void* out) {
    if (out == nullptr) return AudiodecErrorArgument;
    std::lock_guard lock(g_mutex);
    EnsureModuleContextLocked();
    if (!CopyOutBytes(out, g_moduleContext, sizeof(g_moduleContext))) return AudiodecErrorArgument;
    return 0;
}

int APS5_VABI sceAudiodecInitialize(void* context) {
    if (context == nullptr) return AudiodecErrorArgument;
    std::lock_guard lock(g_mutex);
    auto entry = std::make_unique<NativeContext>();
    entry->ajmiId = g_nextContextId++;
    entry->ajmId = g_nextContextId++;
    unsigned char raw[32]{};
    const std::uint32_t ids[2]{entry->ajmiId, entry->ajmId};
    std::memcpy(raw, ids, sizeof(ids));
    if (!CopyOutBytes(context, raw, sizeof(raw))) return AudiodecErrorArgument;
    g_contexts.emplace(ContextKey(entry->ajmiId, entry->ajmId), std::move(entry));
    return 0;
}

int APS5_VABI sceAudiodecRegisterCodec(void* context, std::uint32_t codecType) {
    if (context == nullptr) return AudiodecErrorArgument;
    if (!IsValidCodecType(codecType)) return AudiodecErrorInvalidType;
    if (codecType >= 11u) {
        const auto address = reinterpret_cast<std::uintptr_t>(context);
        if (address > UINTPTR_MAX - 0x1Fu) return AudiodecErrorArgument;
        const auto lock = (address + 0xFu) & ~static_cast<std::uintptr_t>(7u);
        auto* const selfAddress = reinterpret_cast<std::uint32_t*>(lock + (codecType == 11u ? 8u : 0xCu));
        const auto* const otherAddress = reinterpret_cast<const std::uint32_t*>(lock + (codecType == 11u ? 0xCu : 8u));
        std::uint32_t selfFlag = 0;
        std::uint32_t otherFlag = 0;
        if (!ReadGuest(selfFlag, selfAddress) || !ReadGuest(otherFlag, otherAddress)) {
            return AudiodecErrorArgument;
        }
        if (selfFlag != 0) return AudiodecErrorAlreadyRegistered;
        if (otherFlag != 0) {
            selfFlag = 1;
            if (!WriteGuest(selfAddress, selfFlag)) {
                return AudiodecErrorArgument;
            }
            return 0;
        }
    }
    if (!IsSupportedCodec(codecType)) {
        NotImplemented_nid_no_patch(__func__);
        return 0;
    }
    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    if (ctx == nullptr) return AudiodecErrorArgument;
    const std::uint32_t bit = 1u << codecType;
    if ((ctx->registeredMask & bit) != 0u) return AudiodecErrorAlreadyRegistered;
    ctx->registeredMask |= bit;
    return 0;
}

int APS5_VABI sceAudiodecTerminate(void* context) {
    if (context == nullptr) return AudiodecErrorArgument;
    std::uint32_t ids[2]{};
    if (!CopyInBytes(ids, context, sizeof(ids))) return AudiodecErrorArgument;
    std::lock_guard lock(g_mutex);
    const auto it = g_contexts.find(ContextKey(ids[0], ids[1]));
    if (it == g_contexts.end()) return AudiodecErrorArgument;
    g_contexts.erase(it);
    const std::uint32_t zero[2]{0u, 0u};
    if (!CopyOutBytes(context, zero, sizeof(zero))) return AudiodecErrorArgument;
    return 0;
}

int APS5_VABI sceAudiodecUnregisterCodec(const void* context, std::uint32_t codecType) {
    if (context == nullptr) return AudiodecErrorArgument;
    if (!IsValidCodecType(codecType)) return AudiodecErrorInvalidType;
    if (codecType >= 11u) {
        const auto address = reinterpret_cast<std::uintptr_t>(context);
        if (address > UINTPTR_MAX - 0x1Fu) return AudiodecErrorArgument;
        const auto lock = (address + 0xFu) & ~static_cast<std::uintptr_t>(7u);
        const auto* const flagAddress = reinterpret_cast<const std::uint32_t*>(lock + (codecType == 11u ? 8u : 0xCu));
        std::uint32_t flag = 0;
        if (!ReadGuest(flag, flagAddress)) return AudiodecErrorArgument;
        if (flag == 0) return AudiodecErrorNotRegistered;
    }
    if (!IsSupportedCodec(codecType)) {
        throw std::runtime_error("sceAudiodecUnregisterCodec: the Ajm service call for the accepted codec type");
    }
    std::lock_guard lock(g_mutex);
    NativeContext* ctx = FindContextLocked(context);
    if (ctx == nullptr) return AudiodecErrorArgument;
    const std::uint32_t bit = 1u << codecType;
    if ((ctx->registeredMask & bit) == 0u) return AudiodecErrorNotRegistered;
    ctx->registeredMask &= ~bit;
    return 0;
}

} // extern "C"
