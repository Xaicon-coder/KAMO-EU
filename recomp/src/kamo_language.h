#pragma once
// Language of KAMO's own interface: English, Spanish or Italian, and the Italian texts.

namespace kamo {

enum class Language { English, Spanish, Italian };

// The Italian text for an English UI string, or nullptr when there is none.
const char* italian_text(const char* english);

}  // namespace kamo
