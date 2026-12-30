#pragma once

#include "Detail.h"

#include <memory>
#include <unordered_map>

namespace PurrFanity
{
    class ProfanityFilter;

    // Every listed word, allowed word and phrase. Matches point into it, so keep it alive and unchanged while using them.
    class ProfanityDictionary
    {
    public:
        // Words allowed or added without a language count for all of them
        static constexpr uint32_t AnyLanguage = 0xFFFFFFFFu;

        ProfanityDictionary() = default;
        ProfanityDictionary(const ProfanityDictionary&) = delete;
        ProfanityDictionary& operator=(const ProfanityDictionary&) = delete;

        int32_t Count() const { return _count; }
        int32_t AllowedCount() const { return _allowed.Count() + _allowedPhraseCount; }
        const std::vector<String>& Languages() const { return _languages; }

        // Sizes the tables up front from the list lengths
        void Reserve(int32_t wordCharacters, int32_t commonCharacters = 0, int32_t allowedCharacters = 0);

        // *word, word* and *word* match as suffix, prefix and anywhere. Empty language for words without one.
        bool Add(StringView pattern, ProfanityCategory category, StringView language = {}, std::vector<String> replacements = {});

        // word, a phrase, or piece* / *piece / *piece* for words with it inside
        void Allow(StringView word, StringView language = {});

        // Ordinary words, so pieces like "pen is" aren't joined into one
        void AddCommon(StringView word, StringView language = {});

        void AddSilly(StringView word, StringView language);
        const std::vector<String>* GetSillyWords(StringView language) const;

        void Clear();

    private:
        friend class ProfanityFilter;

        struct Search;
        struct Step;

        Detail::Trie _anchored;
        Detail::Trie _floating;

        // Every word, the tries point in with chains through _entryNext
        std::vector<std::unique_ptr<ProfanityEntry>> _owned;
        std::vector<ProfanityEntry*> _entries;
        std::vector<int32_t> _entryNext;

        std::unordered_map<char16_t, std::vector<Detail::ProfanityPhrase>> _phrases;
        Detail::FoldedWords _allowed;
        Detail::FoldedWords _common;
        std::unordered_map<char16_t, std::vector<std::vector<String>>> _allowedPhrases;
        int32_t _allowedPhraseCount = 0;
        std::vector<Detail::AllowedPiece> _allowedPieces;
        std::vector<String> _languages;

        // Letters past ASCII and the languages whose words use them (o with double acute: hu)
        std::unordered_map<char16_t, uint32_t> _letters;

        // Each language's silly.txt, by language index
        std::vector<std::vector<String>> _silly;

        // Reused while adding
        std::vector<char16_t> _buildLetters;
        std::vector<int32_t> _buildParts;

        int32_t _count = 0;

        bool HasPhrases() const { return !_phrases.empty(); }
        bool HasAllowedPhrases() const { return _allowedPhraseCount > 0; }
        bool HasCommon() const { return _common.Count() > 0; }

        // Telling languages apart only matters with two or more
        bool HasLanguages() const { return _languages.size() > 1; }

        const std::vector<String>* SillyWords(uint32_t language) const;
        const String* LanguageCode(uint32_t language) const;

        // 0 when no words were added for it, en-US reads as en
        uint32_t FindLanguage(StringView code) const;
        uint32_t LanguageBit(StringView code);

        void Insert(Detail::Trie& trie, ProfanityEntry* entry);
        void AllowPiece(StringView text, uint32_t bit);
        void NoteLetters(StringView text, uint32_t bit);

        bool IsCommon(StringView word) const;

        // Languages the word is allowed in, 0 when it isn't
        uint32_t AllowedLanguages(StringView word) const;

        // False when its the listed word with other accents: szar with an accented a isn't szar, but szar and sz4r are
        bool SameAccents(StringView word, const ProfanityEntry& entry) const;
        bool AccentsAgree(StringView text, const String& word, uint32_t language) const;

        // Languages where the word is ordinary
        uint32_t WordLanguages(StringView word) const;

        // Languages that use every special letter in it, 0 when it has none of them
        uint32_t LetterLanguages(StringView word) const;

        const ProfanityEntry* Match(const std::vector<Detail::Glyph>& glyphs, int32_t count, bool tolerant, bool whole) const;
        const ProfanityEntry* Walk(Step step, Search& search) const;
        const ProfanityEntry* Descend(Step step, Search& search) const;

        // How many words from here are covered by an allowed phrase
        int32_t MatchAllowedPhrase(StringView text, const std::vector<Detail::Token>& tokens, int32_t tokenIndex) const;
        const ProfanityEntry* MatchPhrase(const Detail::Tokens& words, int32_t tokenIndex, bool tolerant, int32_t& lastToken) const;

        static bool HasSpecialLetter(StringView text);
    };
}