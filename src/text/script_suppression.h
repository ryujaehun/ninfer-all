#pragma once

// Script suppression (--suppress-scripts): Qwen4 drifts into Han, kana and Cyrillic letters in
// answers that should be Korean or English. The Engine keeps one bit per vocabulary token, clear
// for every token that spells one of those scripts, and a request that opts in samples under it
// (ops::SamplingConfig::token_mask, one row for every column).
//
// A token is judged by its bytes. Complete code points are looked up in the ranges below. A token
// that ends inside a UTF-8 sequence is judged by the part it has: the lead byte of a Han letter
// (E4..E9) or of a Cyrillic one (D0..D3) cannot lead anywhere else, so such a fragment is cleared
// too and a banned letter cannot be put together from pieces. Hangul (U+AC00..), Hangul
// compatibility jamo (U+3130..), CJK punctuation (U+3000..U+303F) and the fullwidth forms stay.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ninfer::text {

[[nodiscard]] constexpr bool suppressed_script_codepoint(char32_t c) noexcept {
    return (c >= 0x0400 && c <= 0x052F) ||   // Cyrillic, Cyrillic Supplement
           (c >= 0x1C80 && c <= 0x1C8F) ||   // Cyrillic Extended-C
           (c >= 0x2DE0 && c <= 0x2DFF) ||   // Cyrillic Extended-A
           (c >= 0x2E80 && c <= 0x2FDF) ||   // CJK and Kangxi radicals
           (c >= 0x3040 && c <= 0x30FF) ||   // Hiragana, Katakana
           (c >= 0x31F0 && c <= 0x31FF) ||   // Katakana phonetic extensions
           (c >= 0x3400 && c <= 0x4DBF) ||   // CJK Extension A
           (c >= 0x4E00 && c <= 0x9FFF) ||   // CJK Unified Ideographs
           (c >= 0xA640 && c <= 0xA69F) ||   // Cyrillic Extended-B
           (c >= 0xF900 && c <= 0xFAFF) ||   // CJK Compatibility Ideographs
           (c >= 0xFF66 && c <= 0xFF9F) ||   // Halfwidth Katakana
           (c >= 0x20000 && c <= 0x323AF);   // CJK Extensions B..H
}

// Whether the token spelled by `bytes` contains a suppressed letter, or the start of one.
[[nodiscard]] inline bool suppressed_script_token(std::string_view bytes) noexcept {
    const auto at = [&](std::size_t i) { return static_cast<unsigned char>(bytes[i]); };
    const auto continuation = [&](std::size_t i) {
        return i < bytes.size() && (at(i) & 0xC0U) == 0x80U;
    };
    std::size_t i = 0;
    while (i < bytes.size()) {
        const unsigned lead = at(i);
        if (lead < 0xC2U || lead > 0xF4U) {
            ++i; // ASCII, a stray continuation byte or an invalid byte
            continue;
        }
        const std::size_t length = lead < 0xE0U ? 2U : lead < 0xF0U ? 3U : 4U;
        std::size_t have         = 1;
        while (have < length && continuation(i + have)) { ++have; }
        if (have == length) {
            char32_t c = lead & (0xFFU >> (length + 1U));
            for (std::size_t k = 1; k < length; ++k) { c = (c << 6U) | (at(i + k) & 0x3FU); }
            if (suppressed_script_codepoint(c)) { return true; }
            i += length;
            continue;
        }
        // A sequence the token ends in the middle of (or breaks off): judged by what is there.
        const unsigned second = have > 1 ? at(i + 1) : 0U;
        if (lead >= 0xD0U && lead <= 0xD3U) { return true; }
        if (lead >= 0xE4U && lead <= 0xE9U) { return true; }
        if (lead == 0xE3U && have > 1 && ((second >= 0x81U && second <= 0x83U) || second >= 0x90U)) {
            return true;
        }
        if (lead == 0xF0U && have > 1 && second >= 0xA0U && second <= 0xB1U) { return true; }
        i += have;
    }
    return false;
}

struct ScriptMask {
    std::vector<std::uint32_t> allowed; // bit v set: token v may be sampled
    std::size_t suppressed = 0;
};

// `bytes_of(token)` returns a token's bytes; ids past the vocabulary it knows return nothing.
template <class BytesOf>
[[nodiscard]] ScriptMask build_script_mask(std::size_t domain, BytesOf&& bytes_of) {
    ScriptMask mask;
    mask.allowed.assign((domain + 31U) / 32U, ~std::uint32_t{0});
    for (std::size_t token = 0; token < domain; ++token) {
        const std::string bytes = bytes_of(static_cast<int>(token));
        if (!bytes.empty() && suppressed_script_token(bytes)) {
            mask.allowed[token / 32U] &= ~(std::uint32_t{1} << (token % 32U));
            ++mask.suppressed;
        }
    }
    return mask;
}

// Whether a request's own words ask for these languages: it contains one of the suppressed
// letters, or names the language. Such a request is answered without the suppression.
[[nodiscard]] inline bool text_asks_for_suppressed_scripts(std::string_view text) {
    if (suppressed_script_token(text)) { return true; }
    static constexpr std::string_view kNames[] = {
        "한자",     "한문",    "중국어",   "일본어",   "러시아어", "키릴",
        "히라가나", "가타카나", "chinese", "japanese", "russian",  "cyrillic",
        "hanzi",    "kanji",   "hanja",    "kana",     "mandarin", "cantonese",
    };
    std::string lowered(text);
    for (char& c : lowered) {
        if (c >= 'A' && c <= 'Z') { c = static_cast<char>(c - 'A' + 'a'); }
    }
    for (const std::string_view name : kNames) {
        if (lowered.find(name) != std::string::npos) { return true; }
    }
    return false;
}

} // namespace ninfer::text
