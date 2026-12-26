/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "platform/linux/x11/x11_text.h"

#include <cstddef>

namespace vne::xwin {
namespace {

constexpr unsigned int kAsciiEnd = 0x80U;
constexpr unsigned int kLeadOfTwo = 0xC0U;         // first byte of a two-byte sequence
constexpr unsigned int kContinuation = 0x80U;      // every later byte
constexpr unsigned int kContinuationMask = 0xC0U;  // the bits that mark one
constexpr unsigned int kPayloadMask = 0x3FU;       // the bits that carry the character
constexpr unsigned int kPayloadBits = 6U;
constexpr unsigned int kFirstLatin1Lead = 0xC2U;  // C2 and C3 cover U+0080 to U+00FF
constexpr unsigned int kLastLatin1Lead = 0xC3U;

bool isContinuation(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & kContinuationMask) == kContinuation;
}

}  // namespace

std::string utf8FromLatin1(std::string_view latin1) {
    std::string utf8;
    utf8.reserve(latin1.size());
    for (const char byte : latin1) {
        const unsigned int code = static_cast<unsigned char>(byte);
        if (code < kAsciiEnd) {
            utf8.push_back(byte);
        } else {
            utf8.push_back(static_cast<char>(kLeadOfTwo | (code >> kPayloadBits)));
            utf8.push_back(static_cast<char>(kContinuation | (code & kPayloadMask)));
        }
    }
    return utf8;
}

std::string latin1FromUtf8(std::string_view utf8) {
    std::string latin1;
    latin1.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        const unsigned int lead = static_cast<unsigned char>(utf8[i]);
        if (lead < kAsciiEnd) {
            latin1.push_back(utf8[i]);
            continue;
        }
        const bool is_latin1 = lead >= kFirstLatin1Lead && lead <= kLastLatin1Lead;
        if (is_latin1 && i + 1U < utf8.size() && isContinuation(utf8[i + 1U])) {
            const unsigned int next = static_cast<unsigned char>(utf8[++i]);
            latin1.push_back(static_cast<char>(((lead - kLeadOfTwo) << kPayloadBits) | (next & kPayloadMask)));
            continue;
        }
        latin1.push_back('?');
        while (i + 1U < utf8.size() && isContinuation(utf8[i + 1U])) {
            ++i;
        }
    }
    return latin1;
}

}  // namespace vne::xwin
