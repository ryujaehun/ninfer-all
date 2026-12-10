#include "text/script_suppression.h"

#include <iostream>
#include <string>

namespace {

using ninfer::text::build_script_mask;
using ninfer::text::suppressed_script_token;
using ninfer::text::text_asks_for_suppressed_scripts;

int check(bool condition, const std::string& message) {
    if (condition) { return 0; }
    std::cerr << "FAIL: " << message << '\n';
    return 1;
}

} // namespace

int main() {
    int failures = 0;
    // Han, kana and Cyrillic letters, whole.
    failures += check(suppressed_script_token("\xE6\xBC\xA2"), "Han letter (U+6F22)");
    failures += check(suppressed_script_token("a\xE3\x81\x82"), "hiragana after ASCII");
    failures += check(suppressed_script_token("\xE3\x82\xAB"), "katakana");
    failures += check(suppressed_script_token("\xD0\x9F\xD1\x80"), "Cyrillic word");
    failures += check(suppressed_script_token("\xF0\xA0\x80\x80"), "CJK Extension B");
    // Korean, English, punctuation and jamo stay.
    failures += check(!suppressed_script_token("\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4"), "Hangul");
    failures += check(!suppressed_script_token("hello, world 123"), "ASCII");
    failures += check(!suppressed_script_token("\xE3\x85\x8B\xE3\x85\x8B"), "Hangul jamo");
    failures += check(!suppressed_script_token("\xE3\x80\x82"), "ideographic full stop");
    failures += check(!suppressed_script_token("\xEF\xBC\x81"), "fullwidth exclamation");
    failures += check(!suppressed_script_token("\xF0\x9F\x98\x80"), "emoji");
    failures += check(!suppressed_script_token("\xE2\x80\x94 \xC3\xA9"), "dash and e-acute");
    // Fragments that can only begin a suppressed letter.
    failures += check(suppressed_script_token("\xE6"), "lone Han lead byte");
    failures += check(suppressed_script_token("ab\xE6\xBC"), "Han lead with one continuation");
    failures += check(suppressed_script_token("\xD0"), "lone Cyrillic lead byte");
    failures += check(suppressed_script_token("\xE3\x81"), "kana prefix");
    failures += check(suppressed_script_token("\xE3\x90"), "Extension A prefix");
    failures += check(suppressed_script_token("\xF0\xA0"), "Extension B prefix");
    // Fragments of what stays.
    failures += check(!suppressed_script_token("\xEC\x96"), "Hangul prefix");
    failures += check(!suppressed_script_token("\xE3"), "lone E3");
    failures += check(!suppressed_script_token("\xE3\x85"), "jamo prefix");
    failures += check(!suppressed_script_token("\x9C\xEA"), "continuation then Hangul lead");
    failures += check(!suppressed_script_token(""), "empty");

    // The mask: one bit per token, clear for the suppressed ones.
    const std::string vocab[] = {"a", "\xE6\xBC\xA2", "\xED\x95\x9C", "\xD0\x96", "b"};
    const auto mask = build_script_mask(5, [&](int token) { return vocab[token]; });
    failures += check(mask.allowed.size() == 1, "one word for five tokens");
    failures += check(mask.suppressed == 2, "two tokens suppressed");
    failures += check(mask.allowed[0] == 0xFFFFFFFFU - 2U - 8U, "bits 1 and 3 clear");
    const auto wide = build_script_mask(40, [&](int token) {
        return token == 33 ? std::string("\xE6\xBC\xA2") : std::string("x");
    });
    failures += check(wide.allowed.size() == 2 && (wide.allowed[1] & 2U) == 0U &&
                          wide.suppressed == 1,
                      "a token in the second word");

    // A request that writes or names those languages is answered without the suppression.
    failures += check(!text_asks_for_suppressed_scripts("파이썬 리스트를 정렬하는 방법 알려줘"),
                      "plain Korean question");
    failures += check(!text_asks_for_suppressed_scripts("가나다순으로 일어나서 정렬해줘"),
                      "Korean words that contain language names' syllables");
    failures += check(text_asks_for_suppressed_scripts("이 문장을 일본어로 번역해줘"),
                      "names Japanese");
    failures += check(text_asks_for_suppressed_scripts("Translate to Chinese"),
                      "names Chinese in English");
    failures += check(text_asks_for_suppressed_scripts("이 한자 뜻이 뭐야"), "names Hanja");
    failures += check(text_asks_for_suppressed_scripts("今日は"), "writes Japanese");
    failures += check(text_asks_for_suppressed_scripts("что это"), "writes Russian");

    if (failures == 0) { std::cout << "script suppression: ok\n"; }
    return failures == 0 ? 0 : 1;
}
