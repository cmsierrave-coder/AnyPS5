#include "prx/libSceLibreSsl/include/Api.hpp"
#include <array>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace {

void Require(bool condition, const char* what) {
    if (condition) return;
    std::fprintf(stderr, "SSL_use_certificate_ASN1 test failed: %s\n", what);
    std::abort();
}

std::vector<std::uint64_t> DrainErrors() {
    std::vector<std::uint64_t> errors;
    while (const auto code = ERR_get_error_nid_postfix()) errors.push_back(code);
    return errors;
}

template <typename Fn>
bool Throws(Fn&& fn) {
    try {
        fn();
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

}

int main() {
    ERR_clear_error_nid_postfix();

    const std::array<unsigned char, 4> notSequence{0x31, 0x02, 0x05, 0x00};
    Require(SSL_use_certificate_ASN1_nid_postfix(nullptr, notSequence.data(), static_cast<int>(notSequence.size())) == 0,
            "non-sequence input did not fail");
    const auto nonSeqErrors = DrainErrors();
    Require(!nonSeqErrors.empty(), "non-sequence input pushed no errors");
    Require((nonSeqErrors.back() >> 24) == 20 && (nonSeqErrors.back() & 0xfff) == 13,
            "non-sequence input did not push SSL/ASN1 library error");

    const std::array<unsigned char, 1> negativeByte{0x30};
    Require(SSL_use_certificate_ASN1_nid_postfix(nullptr, negativeByte.data(), -1) == 0,
            "negative length did not fail");
    const auto negErrors = DrainErrors();
    Require(negErrors.size() == 4, "negative length did not push 4 errors");
    Require((negErrors.back() >> 24) == 20 && (negErrors.back() & 0xfff) == 13,
            "negative length did not end with SSL/ASN1 library error");

    Require(SSL_use_certificate_ASN1_nid_postfix(nullptr, nullptr, 0) == 0,
            "zero length did not fail");
    Require(!DrainErrors().empty(), "zero length pushed no errors");

    Require(Throws([&] { SSL_use_certificate_ASN1_nid_postfix(nullptr, nullptr, 4); }),
            "positive length with null data did not throw");
    Require(Throws([&] { SSL_use_certificate_ASN1_nid_postfix(nullptr, negativeByte.data(), INT_MIN); }),
            "INT_MIN length did not throw");

    const std::array<unsigned char, 4> validOuterSequence{0x30, 0x02, 0x05, 0x00};
    Require(Throws([&] {
                SSL_use_certificate_ASN1_nid_postfix(nullptr, validOuterSequence.data(), static_cast<int>(validOuterSequence.size()));
            }),
            "valid outer DER sequence did not throw for unimplemented X509 decode");

    std::puts("SSL_use_certificate_ASN1 tests passed");
    return 0;
}
