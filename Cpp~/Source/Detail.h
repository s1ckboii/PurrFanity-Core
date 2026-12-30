#pragma once

#include "Types.h"
#include "Unicode.h"

namespace PurrFanity
{
    namespace Detail
    {
        inline StringView Trim(StringView text)
        {
            size_t start = 0;
            size_t end = text.size();

            while (start < end && Unicode::IsWhiteSpace(text[start]))
                start++;

            while (end > start && Unicode::IsWhiteSpace(text[end - 1]))
                end--;

            return text.substr(start, end - start);
        }

        // One character of checked text, with the letters it could stand for
        struct Glyph
        {
            char16_t letter = 0;

            // Special characters or numbers can be used to evade filters, like "b4stard" or "sh1t"
            const char16_t* alternates = nullptr;

            // Runs of two or more count as stretched letters
            int32_t run = 0;

            // A symbol that may just be stuck in between letters: fu|ck, fu$ck
            bool filler = false;
        };

        struct Token
        {
            // The whole word, with symbols on its ends ($hit, a$$)
            int32_t start = 0;
            int32_t end = 0;

            // Without those symbols (shit!!! -> shit)
            int32_t coreStart = 0;
            int32_t coreEnd = 0;

            // Letter runs, for phrases
            int32_t runStart = 0;
            int32_t runCount = 0;

            bool hasLetter = false;

            // Only punctuation before it: s.h.i.t
            bool glued = false;
            bool single = false;
        };

        // The words of a text and their letter runs
        struct Tokens
        {
            std::vector<Token> tokens;
            std::vector<char16_t> letters;
            std::vector<int32_t> counts;
        };

        // An allowed piece of a word, for roots that show up inside ordinary words (szarvas)
        struct AllowedPiece
        {
            String letters;
            bool start = false;
            bool end = false;
            uint32_t languages = 0;
        };

        // Phrases are stored as letter runs, so "fuuuccck" still matches "fuck"
        struct ProfanityPhrase
        {
            ProfanityEntry* entry = nullptr;
            std::vector<std::vector<char16_t>> letters;
            std::vector<std::vector<int32_t>> counts;
        };

        // Folded words in one flat table, so neither adding nor looking up allocates
        class FoldedWords
        {
        public:
            int32_t Count() const { return _count; }

            void Reserve(int32_t words, int32_t characters);
            void Add(StringView word, uint32_t languages);

            // The languages the word is listed for, 0 when it isn't
            uint32_t Find(StringView word) const;
            void Clear();

        private:
            std::vector<int32_t> _slots;
            std::vector<int32_t> _starts;
            std::vector<int32_t> _lengths;
            std::vector<uint32_t> _hashes;
            std::vector<uint32_t> _languages;
            std::vector<char16_t> _pool;
            int32_t _count = 0;

            int32_t FindSlot(uint32_t hash, StringView word) const;
            void Rehash(int32_t size);
            bool SameWord(int32_t index, StringView word) const;
        };

        // Letters as indexes into flat arrays instead of an object per letter
        class Trie
        {
        public:
            static constexpr int32_t Root = 0;
            static constexpr int32_t None = -1;

            std::vector<char16_t> letters;
            std::vector<int32_t> firstChild;
            std::vector<int32_t> nextSibling;

            // Head of the node's entry chain, None when no word ends here
            std::vector<int32_t> firstEntry;

            Trie();

            int32_t Count() const { return static_cast<int32_t>(letters.size()); }
            bool HasChildren(int32_t node) const { return firstChild[node] != None; }
            bool IsEmpty() const { return firstChild[Root] == None; }

            int32_t Child(int32_t node, char16_t letter) const;

            // New children go in front, the order matches decide in
            int32_t GetOrAdd(int32_t node, char16_t letter);
            void Reserve(int32_t nodes);
            void Clear();
        };
    }
}