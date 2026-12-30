#pragma once

#include <string_view>

// Texts of the interface in the languages of the game. The English text is the key.

// Accepts codes such as "de" or "en-GB". Unknown languages show English.
void SelectLanguage(std::string_view code);

// Returns the text itself when it has no translation.
const char* Translate(const char* english);

namespace texts
{
    enum Language { kEnglish, kFrench, kRussian, kGerman, kPortuguese, kJapanese, kChinese, kSpanish, kKorean, kPolish, kLanguageCount };
    extern const char* const kLanguageCodes[kLanguageCount];

    using Entry = const char* const[kLanguageCount];
    const Entry* Entries(size_t& count);
}
