#include "prx/libSceHttp/include/Http.hpp"
#include "tests/TemporaryFile.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace {

void Require(bool condition, std::source_location location = std::source_location::current()) {
    if (condition) return;
    std::fprintf(stderr, "HTTP diagnostic check failed at line %u\n", location.line());
    std::abort();
}

void ExpectOutput(void (APS5_VABI *report)(), std::string_view expected) {
    Require(std::fflush(stdout) == 0);
    auto* captured = TemporaryFile::Open();
    Require(captured != nullptr);
#ifdef _WIN32
    const int output = ::_fileno(stdout);
    const int saved = ::_dup(output);
    Require(saved >= 0 && ::_dup2(::_fileno(captured), output) == 0);
#else
    const int output = ::fileno(stdout);
    const int saved = ::dup(output);
    Require(saved >= 0 && ::dup2(::fileno(captured), output) == output);
#endif
    report();
    Require(std::fflush(stdout) == 0);
#ifdef _WIN32
    Require(::_dup2(saved, output) == 0 && ::_close(saved) == 0);
#else
    Require(::dup2(saved, output) == output && ::close(saved) == 0);
#endif
    std::rewind(captured);
    std::array<char, 512> buffer{};
    std::string actual(buffer.data(), std::fread(buffer.data(), 1, buffer.size(), captured));
    Require(std::feof(captured) && !std::ferror(captured));
    Require(std::fclose(captured) == 0);
    std::erase(actual, '\r');
    if (actual != expected) {
        std::fprintf(stderr, "Expected HTTP diagnostic:\n%.*sActual HTTP diagnostic:\n%s",
                     static_cast<int>(expected.size()), expected.data(), actual.c_str());
        std::abort();
    }
}

constexpr std::string_view EmptyPool = "MEMORY POOL\n current      max\n00000000 00000000\n";
constexpr std::string_view EmptyConnections = "num. of active connection = 0\n";
constexpr std::string_view EmptyRequests = "num. of current request = 0\n";

} // namespace

int main() {
    ExpectOutput(sceHttpDbgShowMemoryPoolStat, EmptyPool);
    ExpectOutput(sceHttpDbgShowConnectionStat, EmptyConnections);
    ExpectOutput(sceHttpDbgShowRequestStat, EmptyRequests);
    ExpectOutput(sceHttpDbgShowStat, "**** libhttp debug information ****\n\n"
        "MEMORY POOL\n current      max\n00000000 00000000\n"
        "\nCONNECTION\nnum. of active connection = 0\n"
        "\nREQUEST\nnum. of current request = 0\n");

    const int firstContext = sceHttpInit_nid_postfix(0, 0, 0x1000);
    const int secondContext = sceHttpInit_nid_postfix(0, 0, 0x2000);
    Require(firstContext > 0 && secondContext > 0);
    const int templateId = sceHttpCreateTemplate(firstContext, "AnyPS5", 1, 0);
    Require(templateId > 0);
    ExpectOutput(sceHttpDbgShowConnectionStat, EmptyConnections);
    ExpectOutput(sceHttpDbgShowRequestStat, EmptyRequests);

    const int firstConnection = sceHttpCreateConnection(templateId, "localhost", "http", 80, 0);
    const int secondConnection = sceHttpCreateConnectionWithURL(templateId, "http://localhost", 0);
    Require(firstConnection > 0 && secondConnection > 0);
    const std::array requests = {
        sceHttpCreateRequest(firstConnection, 0, "/", 0),
        sceHttpCreateRequest2(firstConnection, "GET", "/", 0),
        sceHttpCreateRequestWithURL(secondConnection, 0, "http://localhost/", 0),
        sceHttpCreateRequestWithURL2(secondConnection, "GET", "http://localhost/", 0),
    };
    for (const int request : requests) Require(request > 0);

    ExpectOutput(sceHttpDbgShowMemoryPoolStat, "MEMORY POOL\n current      max\n00000000 00003000\n");
    ExpectOutput(sceHttpDbgShowConnectionStat, "num. of active connection = 2\n");
    ExpectOutput(sceHttpDbgShowRequestStat, "num. of current request = 4\n");
    ExpectOutput(sceHttpDbgShowStat, "**** libhttp debug information ****\n\n"
        "MEMORY POOL\n current      max\n00000000 00003000\n"
        "\nCONNECTION\nnum. of active connection = 2\n"
        "\nREQUEST\nnum. of current request = 4\n");

    const int largeContext = sceHttpInit_nid_postfix(0, 0, std::numeric_limits<std::uint64_t>::max());
    Require(largeContext > 0);
    ExpectOutput(sceHttpDbgShowMemoryPoolStat, "MEMORY POOL\n current      max\n00000000 ffffffffffffffff\n");
    Require(sceHttpTerm_nid_postfix(largeContext) == 0);
    Require(sceHttpTerm_nid_postfix(secondContext) == 0);
    ExpectOutput(sceHttpDbgShowMemoryPoolStat, "MEMORY POOL\n current      max\n00000000 00001000\n");

    Require(sceHttpDeleteRequest(requests[0]) == 0);
    Require(sceHttpDeleteRequest(requests[1]) == 0);
    Require(sceHttpDeleteConnection(firstConnection) == 0);
    ExpectOutput(sceHttpDbgShowConnectionStat, "num. of active connection = 1\n");
    ExpectOutput(sceHttpDbgShowRequestStat, "num. of current request = 2\n");

    Require(sceHttpTerm_nid_postfix(firstContext) == 0);
    ExpectOutput(sceHttpDbgShowMemoryPoolStat, EmptyPool);
    ExpectOutput(sceHttpDbgShowConnectionStat, EmptyConnections);
    ExpectOutput(sceHttpDbgShowRequestStat, EmptyRequests);
    return 0;
}
