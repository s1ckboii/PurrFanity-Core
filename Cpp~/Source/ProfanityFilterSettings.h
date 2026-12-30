#pragma once

#include "Types.h"

#include <unordered_map>

namespace PurrFanity
{
    class ProfanityFilterSettings
    {
    public:
        static const std::vector<String>& DefaultSillyWords();
        static const char16_t* const DefaultMaskSymbols;

        ProfanityAction action = ProfanityAction::Mask;
        bool enabled = true;
        char16_t maskCharacter = u'*';
        MaskStyle maskStyle = MaskStyle::All;
        String maskSymbols = DefaultMaskSymbols;

        // Used when a match has none of its own, empty for the built-in ones
        std::vector<String> sillyWords;
        bool detectEvasion = true;

        // Language a word goes to when nothing else tells
        String fallbackLanguage;

        // Empty language sets the ones for every language
        void SetSillyWords(StringView language, std::vector<String> words);
        const std::vector<String>* GetSillyWords(StringView language) const;
        void ClearSillyWords();

        void SetCategoryAction(ProfanityCategory category, ProfanityAction categoryAction);
        void ClearCategoryActions();
        ProfanityAction GetAction(ProfanityCategory category) const;

        // Code already normalized by the dictionary
        const std::vector<String>* SillyWordsOf(const String& code) const;

    private:
        std::unordered_map<uint32_t, ProfanityAction> _categoryActions;
        std::unordered_map<String, std::vector<String>> _sillyByLanguage;
    };

    // en-US is en, empty when there's no code
    String LanguageCode(StringView language);
}