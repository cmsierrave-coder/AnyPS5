#include "prx/libSceJxr/include/Api.hpp"
#include "prx/libc/include/Api.hpp"
#include "prx/libc/include/General.hpp"
#include "prx/libc/include/GuestArena.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace {

constexpr std::int64_t Success = 0;
constexpr std::int64_t FileError = -102;
constexpr std::int64_t OutOfMemory = -101;
constexpr int FromStart = 0;
constexpr std::size_t MaximumGuestText = 65536;

std::string ReadGuestString(const char* address, const char* function) {
    if (!address) throw std::invalid_argument(std::string(function) + " requires a string");
    std::string value;
    for (std::size_t i = 0; i < MaximumGuestText; ++i) {
        char ch = '\0';
        if (!GuestCopyIn_nid_no_patch(&ch, address + i, 1)) {
            throw std::invalid_argument(std::string(function) + " received unreadable string");
        }
        if (ch == '\0') return value;
        value.push_back(ch);
    }
    throw std::invalid_argument(std::string(function) + " string exceeds maximum length");
}

FileStream* File(Jxr::Stream* stream, const char* function) {
    if (!stream) throw std::invalid_argument(std::string(function) + " requires a stream");
    return reinterpret_cast<FileStream*>(stream->state[0]);
}

}

extern "C" {

std::int64_t APS5_VABI WriteWS_File_nid_postfix(Jxr::Stream* stream, const void* data, std::size_t size) {
    auto* file = File(stream, __func__);
    if (size != 0 && fwrite_nid_postfix(data, size, 1, file) != 1) return FileError;
    return Success;
}

std::int64_t APS5_VABI ReadWS_File_nid_postfix(Jxr::Stream* stream, void* data, std::size_t size) {
    return fread_nid_postfix(data, size, 1, File(stream, __func__)) == 1 ? Success : FileError;
}

std::int64_t APS5_VABI SetPosWS_File_nid_postfix(Jxr::Stream* stream, std::size_t position) {
    auto* file = File(stream, __func__);
    if (fseek_nid_postfix(file, static_cast<std::int64_t>(position), FromStart) != 0) return FileError;
    return Success;
}

std::int64_t APS5_VABI GetPosWS_File_nid_postfix(Jxr::Stream* stream, std::size_t* position) {
    const std::int64_t offset = ftell_nid_postfix(File(stream, __func__));
    if (offset == -1) return FileError;
    const auto value = static_cast<std::size_t>(offset);
    if (!position || !GuestCopyOut_nid_no_patch(position, &value, sizeof(value))) throw std::invalid_argument("GetPosWS_File requires an output");
    return Success;
}

int APS5_VABI EOSWS_File_nid_postfix(Jxr::Stream* stream) {
    return feof_nid_postfix(File(stream, __func__));
}

std::int64_t APS5_VABI CloseWS_File_nid_no_patch(Jxr::Stream** stream) {
    if (!stream) throw std::invalid_argument("CloseWS_File requires a stream pointer");
    Jxr::Stream* target = nullptr;
    if (!GuestCopyIn_nid_no_patch(&target, stream, sizeof(target))) {
        throw std::invalid_argument("CloseWS_File requires a readable stream pointer");
    }
    if (!target) return Success;
    if (auto* file = File(target, __func__)) {
        fclose_nid_postfix(file);
        target->state[0] = 0;
    }
    return WMPFree_nid_postfix(reinterpret_cast<void**>(stream));
}

std::int64_t APS5_VABI CreateStreamFromFilename_nid_no_patch(Jxr::Stream** stream, const char* filename, const char* mode) {
    if (!stream || !filename || !mode) {
        throw std::invalid_argument("CreateStreamFromFilename requires stream, filename, and mode");
    }
    GuestArena::HostWrite write(stream, sizeof(*stream));
    if (!write.Open() || !GuestWritable_nid_no_patch(stream, sizeof(*stream))) {
        throw std::invalid_argument("CreateStreamFromFilename requires a writable stream output");
    }
    const std::string path = ReadGuestString(filename, __func__);
    const std::string openMode = ReadGuestString(mode, __func__);

    void* allocated = nullptr;
    const auto allocResult = WMPAlloc_nid_postfix(&allocated, sizeof(Jxr::Stream));
    if (allocResult < 0) return allocResult;
    if (!allocated) return OutOfMemory;

    FileStream* file = fopen_nid_postfix(path.c_str(), openMode.c_str());
    if (!file) {
        WMPFree_nid_postfix(&allocated);
        return FileError;
    }

    auto* created = static_cast<Jxr::Stream*>(allocated);
    created->state = {};
    created->state[0] = reinterpret_cast<std::uintptr_t>(file);
    created->close = &CloseWS_File_nid_no_patch;
    created->end = &EOSWS_File_nid_postfix;
    created->read = &ReadWS_File_nid_postfix;
    created->write = &WriteWS_File_nid_postfix;
    created->setPosition = &SetPosWS_File_nid_postfix;
    created->getPosition = &GetPosWS_File_nid_postfix;

    if (!GuestCopyOut_nid_no_patch(stream, &created, sizeof(created))) {
        fclose_nid_postfix(file);
        WMPFree_nid_postfix(&allocated);
        throw std::invalid_argument("CreateStreamFromFilename failed to write stream output");
    }
    return Success;
}

}
