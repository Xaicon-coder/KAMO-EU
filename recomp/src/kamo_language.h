#pragma once
// Languages of KAMO's own interface. The Spanish texts sit next to the English ones in the code;
// Italian, French and German have a table each, keyed by the English text.

#include <string>
#include <unordered_map>

namespace kamo {

enum class Language { English, Spanish, Italian, French, German };

// "en", "es", "it", "fr" or "de", as KAMO_LANG and kamo.ini write a language.
const char* language_code(Language language);
// False, and `language` as it was, when `code` is none of them.
bool language_from_code(const std::string& code, Language& language);

// The language to use: KAMO_LANG (`forced`, nullptr when unset) if the player set it, then the one
// chosen in Options (`setting`, "auto" for none), then the system's. KAMO writes KAMO_LANG too, for
// the online banners and the menus it starts later: that value (`by_kamo`) is not a choice.
Language pick_language(const char* forced, bool by_kamo, const std::string& setting, Language system);

// The text for an English UI string, or nullptr when `language` has no table or no such text.
const char* translated_text(Language language, const char* english);

using Texts = std::unordered_map<std::string, const char*>;
const Texts& italian_texts();
const Texts& french_texts();  // kamo_language_fr.cpp
const Texts& german_texts();  // kamo_language_de.cpp

}  // namespace kamo
