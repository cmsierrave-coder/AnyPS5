#include "prx/libSceHttp/src/AuthCache.hpp"
#include "prx/libc/include/General.hpp"
#include "prx/libSceHttp/src/HttpErrors.hpp"
#include "prx/libSceHttp/src/Options.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

constexpr std::array<std::uint8_t, 8> AuthExportMagic{'A', 'P', 'S', '5', 'A', 'U', '1', 0};
constexpr std::size_t MaxAuthBlobSize = 1u << 20;
constexpr std::uint32_t MaxAuthEntries = 1024;
constexpr std::size_t MinEncodedEntrySize = 5 * sizeof(std::uint32_t) + sizeof(std::uint16_t);

struct AuthCacheEntry {
    std::string host;
    std::uint16_t port = 0;
    std::string realm;
    std::string scheme;
    std::string username;
    std::string password;
};

std::mutex g_authCacheMutex;
std::unordered_map<int, std::vector<AuthCacheEntry>> g_authCaches;

void AppendU16(std::vector<std::uint8_t>& output, std::uint16_t value) {
    output.push_back(static_cast<std::uint8_t>(value & 0xffu));
    output.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
}

void AppendU32(std::vector<std::uint8_t>& output, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        output.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffu));
    }
}

void AppendString(std::vector<std::uint8_t>& output, const std::string& text) {
    AppendU32(output, static_cast<std::uint32_t>(text.size()));
    output.insert(output.end(), text.begin(), text.end());
}

bool TakeBytes(std::vector<std::uint8_t>::const_iterator& cursor, std::vector<std::uint8_t>::const_iterator end, void* destination, std::size_t bytes) {
    if (static_cast<std::size_t>(end - cursor) < bytes) return false;
    std::memcpy(destination, &*cursor, bytes);
    cursor += bytes;
    return true;
}

bool TakeU16(std::vector<std::uint8_t>::const_iterator& cursor, std::vector<std::uint8_t>::const_iterator end, std::uint16_t& value) {
    std::uint8_t bytes[2]{};
    if (!TakeBytes(cursor, end, bytes, sizeof(bytes))) return false;
    value = static_cast<std::uint16_t>(bytes[0] | (static_cast<std::uint16_t>(bytes[1]) << 8));
    return true;
}

bool TakeU32(std::vector<std::uint8_t>::const_iterator& cursor, std::vector<std::uint8_t>::const_iterator end, std::uint32_t& value) {
    value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        std::uint8_t byte = 0;
        if (!TakeBytes(cursor, end, &byte, 1)) return false;
        value |= static_cast<std::uint32_t>(byte) << shift;
    }
    return true;
}

bool TakeString(std::vector<std::uint8_t>::const_iterator& cursor, std::vector<std::uint8_t>::const_iterator end, std::string& text) {
    std::uint32_t length = 0;
    if (!TakeU32(cursor, end, length)) return false;
    if (static_cast<std::size_t>(end - cursor) < length) return false;
    if (length == 0) {
        text.clear();
        return true;
    }
    text.assign(reinterpret_cast<const char*>(&*cursor), length);
    cursor += length;
    return true;
}

std::vector<std::uint8_t> SerializeEntries(const std::vector<AuthCacheEntry>& entries) {
    std::vector<std::uint8_t> output(AuthExportMagic.begin(), AuthExportMagic.end());
    AppendU32(output, static_cast<std::uint32_t>(entries.size()));
    for (const AuthCacheEntry& entry : entries) {
        AppendString(output, entry.host);
        AppendU16(output, entry.port);
        AppendString(output, entry.realm);
        AppendString(output, entry.scheme);
        AppendString(output, entry.username);
        AppendString(output, entry.password);
    }
    return output;
}

bool ParseEntries(const std::vector<std::uint8_t>& input, std::vector<AuthCacheEntry>& entries) {
    auto cursor = input.begin();
    const auto end = input.end();
    if (static_cast<std::size_t>(end - cursor) < AuthExportMagic.size()) return false;
    if (!std::equal(AuthExportMagic.begin(), AuthExportMagic.end(), cursor)) return false;
    cursor += AuthExportMagic.size();
    std::uint32_t count = 0;
    if (!TakeU32(cursor, end, count)) return false;
    if (count > MaxAuthEntries) return false;
    if (count > static_cast<std::size_t>(end - cursor) / MinEncodedEntrySize) return false;
    entries.clear();
    entries.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        AuthCacheEntry entry;
        if (!TakeString(cursor, end, entry.host) || !TakeU16(cursor, end, entry.port) ||
            !TakeString(cursor, end, entry.realm) || !TakeString(cursor, end, entry.scheme) ||
            !TakeString(cursor, end, entry.username) || !TakeString(cursor, end, entry.password)) {
            return false;
        }
        if (entry.host.empty()) return false;
        entries.push_back(std::move(entry));
    }
    return cursor == end;
}

}

void ClearHttpAuthCache(int contextId) {
    std::lock_guard lock(g_authCacheMutex);
    if (const auto found = g_authCaches.find(contextId); found != g_authCaches.end()) {
        found->second.clear();
    }
}

void RemoveHttpAuthCache(int contextId) {
    std::lock_guard lock(g_authCacheMutex);
    g_authCaches.erase(contextId);
}

int ExportHttpAuthCache(int contextId, void* buffer, std::size_t size, std::size_t* requiredSize) {
    if (!HttpInitialised()) return ERROR_BEFORE_INIT;
    if (!IsHttpContext(contextId)) return ERROR_INVALID_ID;
    if (!requiredSize) return ERROR_INVALID_VALUE;
    std::vector<std::uint8_t> blob;
    {
        std::lock_guard lock(g_authCacheMutex);
        const auto found = g_authCaches.find(contextId);
        const std::vector<AuthCacheEntry> empty;
        try {
            blob = SerializeEntries(found != g_authCaches.end() ? found->second : empty);
        } catch (const std::bad_alloc&) {
            return ERROR_OUT_OF_MEMORY;
        }
    }
    const std::size_t required = blob.size();
    if (!GuestCopyOut_nid_no_patch(requiredSize, &required, sizeof(required))) return ERROR_INVALID_VALUE;
    if (!buffer) return 0;
    if (size < required) return ERROR_OUT_OF_SIZE;
    return GuestCopyOut_nid_no_patch(buffer, blob.data(), required) ? 0 : ERROR_INVALID_VALUE;
}

int ImportHttpAuthCache(int contextId, const void* buffer, std::size_t size) {
    if (!HttpInitialised()) return ERROR_BEFORE_INIT;
    if (!IsHttpContext(contextId)) return ERROR_INVALID_ID;
    if (!buffer || size < AuthExportMagic.size()) return ERROR_INVALID_VALUE;
    if (size > MaxAuthBlobSize) return ERROR_OUT_OF_SIZE;
    std::vector<std::uint8_t> input;
    std::vector<AuthCacheEntry> entries;
    try {
        input.resize(size);
    } catch (const std::bad_alloc&) {
        return ERROR_OUT_OF_MEMORY;
    }
    if (!GuestCopyIn_nid_no_patch(input.data(), buffer, size)) return ERROR_INVALID_VALUE;
    try {
        if (!ParseEntries(input, entries)) return ERROR_INVALID_VALUE;
    } catch (const std::bad_alloc&) {
        return ERROR_OUT_OF_MEMORY;
    }
    if (!IsHttpContext(contextId)) return ERROR_INVALID_ID;
    std::lock_guard lock(g_authCacheMutex);
    g_authCaches[contextId] = std::move(entries);
    return 0;
}
