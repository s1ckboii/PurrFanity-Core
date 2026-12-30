#include "ProfanityFilterSettings.h"
#include "Unicode.h"

namespace PurrFanity
{
    const char16_t* const ProfanityFilterSettings::DefaultMaskSymbols = u"@#$%&!";

    const std::vector<String>& ProfanityFilterSettings::DefaultSillyWords()
    {
        static const std::vector<String> words =
        {
            u"meow", u"purr", u"pebbles", u"hiss", u"nya", u"floof", u"whiskers", u"paws", u"maomao"
        };

        return words;
    }

    String LanguageCode(StringView language)
    {
        size_t start = 0;
        size_t end = language.size();

        while (start < end && Unicode::IsWhiteSpace(language[start]))
            start++;

        while (end > start && Unicode::IsWhiteSpace(language[end - 1]))
            end--;

        if (start == end)
            return String();

        size_t cut = end;

        for (size_t i = start; i < end; i++)
        {
            if (language[i] == u'-' || language[i] == u'_' || language[i] == u' ')
            {
                cut = i;
                break;
            }
        }

        // A separator in front keeps the whole code, like C#'s IndexOfAny check
        if (cut == start)
            cut = end;

        String code;
        code.reserve(cut - start);

        for (size_t i = start; i < cut; i++)
            code.push_back(Unicode::ToLower(language[i]));

        return code;
    }

    void ProfanityFilterSettings::SetSillyWords(StringView language, std::vector<String> words)
    {
        String code = LanguageCode(language);

        if (code.empty())
            sillyWords = std::move(words);
        else if (words.empty())
            _sillyByLanguage.erase(code);
        else
            _sillyByLanguage[code] = std::move(words);
    }

    const std::vector<String>* ProfanityFilterSettings::GetSillyWords(StringView language) const
    {
        String code = LanguageCode(language);

        if (code.empty())
            return &sillyWords;

        return SillyWordsOf(code);
    }

    const std::vector<String>* ProfanityFilterSettings::SillyWordsOf(const String& code) const
    {
        if (code.empty() || _sillyByLanguage.empty())
            return nullptr;

        auto found = _sillyByLanguage.find(code);
        return found != _sillyByLanguage.end() ? &found->second : nullptr;
    }

    void ProfanityFilterSettings::ClearSillyWords()
    {
        sillyWords.clear();
        _sillyByLanguage.clear();
    }

    void ProfanityFilterSettings::SetCategoryAction(ProfanityCategory category, ProfanityAction categoryAction)
    {
        _categoryActions[static_cast<uint32_t>(category)] = categoryAction;
    }

    void ProfanityFilterSettings::ClearCategoryActions()
    {
        _categoryActions.clear();
    }

    ProfanityAction ProfanityFilterSettings::GetAction(ProfanityCategory category) const
    {
        auto found = _categoryActions.find(static_cast<uint32_t>(category));
        return found != _categoryActions.end() ? found->second : action;
    }
}