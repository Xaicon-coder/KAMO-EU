// Checks how KAMO chooses its language and finds its texts. Needs nothing but a C++20 compiler:
//   g++ -std=c++20 -Irecomp/src recomp/tests/language_test.cpp recomp/src/kamo_language*.cpp -o language_test
#include <cstdio>
#include <cstring>

#include "kamo_language.h"

using namespace kamo;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n", what);
}

static bool says(Language language, const char* english, const char* expected) {
    const char* text = translated_text(language, english);
    return expected ? text && std::strcmp(text, expected) == 0 : text == nullptr;
}

int main() {
    const auto system = Language::Italian;
    check(pick_language(nullptr, false, "auto", system) == Language::Italian, "auto follows the system");
    check(pick_language(nullptr, false, "de", system) == Language::German, "Options wins over the system");
    check(pick_language("fr", false, "de", system) == Language::French, "the player's KAMO_LANG wins over Options");
    check(pick_language("fr", true, "de", system) == Language::German, "KAMO's own KAMO_LANG does not");
    check(pick_language("fr", true, "auto", system) == Language::Italian, "nor over going back to auto");
    check(pick_language("xx", false, "es", system) == Language::Spanish, "an unknown KAMO_LANG is ignored");
    check(pick_language("", false, "nonsense", system) == Language::Italian, "an unknown setting is ignored");

    for (const auto l : {Language::English, Language::Spanish, Language::Italian, Language::French, Language::German}) {
        Language back = Language::English;
        check(language_from_code(language_code(l), back) && back == l, "every code reads back");
    }
    Language kept = Language::German;
    check(!language_from_code("fr-FR", kept) && kept == Language::German, "an unknown code changes nothing");

    check(says(Language::Italian, "Options", "Opzioni"), "Italian text");
    check(says(Language::French, "Options", "Options"), "French text");
    check(says(Language::German, "Options", "Optionen"), "German text");
    check(says(Language::English, "Options", nullptr), "English has no table");
    check(says(Language::Spanish, "Options", nullptr), "Spanish has no table");
    check(says(Language::German, "no such text", nullptr), "an unknown text");
    check(says(Language::German, "", nullptr) && says(Language::German, nullptr, nullptr), "an empty text");

    if (!failures) std::puts("language_test: all passed");
    return failures ? 1 : 0;
}
