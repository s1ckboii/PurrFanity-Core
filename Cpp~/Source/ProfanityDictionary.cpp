#include "ProfanityDictionary.h"
#include "ProfanityFilterSettings.h"
#include "TextNormalizer.h"
#include "Unicode.h"

namespace PurrFanity
{
    using namespace Detail;

    namespace
    {
        // Cap on steps per match, so no text can make it slow
        const int32_t MaxSteps = 1024;

        // Left out vowels (btch) only count on longer words with enough letters typed
        const int32_t SkipMinWord = 5;
        const int32_t SkipMinTyped = 4;

        // One bit each, the last one would read as AnyLanguage
        const size_t MaxLanguages = 31;

        const char16_t Vowels[] = u"aeiou";

        bool IsVowel(char16_t letter)
        {
            for (int32_t v = 0; v < 5; v++)
            {
                if (Vowels[v] == letter)
                    return true;
            }

            return false;
        }

        bool IsBlank(StringView text)
        {
            return Trim(text).empty();
        }

        int32_t BitIndex(uint32_t bit)
        {
            int32_t index = 0;

            while (bit > 1)
            {
                bit >>= 1;
                index++;
            }

            return index;
        }

        bool SameCode(const String& code, StringView other)
        {
            size_t start = 0;
            size_t end = other.size();

            while (start < end && Unicode::IsWhiteSpace(other[start]))
                start++;

            for (size_t i = start; i < end; i++)
            {
                if (other[i] == u'-' || other[i] == u'_' || Unicode::IsWhiteSpace(other[i]))
                {
                    end = i;
                    break;
                }
            }

            if (end - start != code.size())
                return false;

            for (size_t i = 0; i < code.size(); i++)
            {
                if (Unicode::ToLower(other[start + i]) != code[i])
                    return false;
            }

            return true;
        }

        bool FoldedAt(StringView text, size_t at, const String& letters)
        {
            for (size_t i = 0; i < letters.size(); i++)
            {
                if (TextNormalizer::Fold(text[at + i]) != TextNormalizer::Fold(letters[i]))
                    return false;
            }

            return true;
        }

        bool HasPiece(StringView text, const AllowedPiece& piece)
        {
            size_t length = piece.letters.size();
            size_t size = text.size();

            if (length > size || (piece.start && piece.end && length != size))
                return false;

            size_t last = piece.start ? 0 : size - length;

            for (size_t at = piece.end ? size - length : 0; at <= last; at++)
            {
                if (FoldedAt(text, at, piece.letters))
                    return true;
            }

            return false;
        }

        String Lowercase(StringView text)
        {
            String word(text.size(), u'\0');

            for (size_t i = 0; i < text.size(); i++)
                word[i] = Unicode::ToLower(text[i]);

            return word;
        }

        String FoldToString(StringView text)
        {
            String word(text.size(), u'\0');

            for (size_t i = 0; i < text.size(); i++)
                word[i] = TextNormalizer::Fold(text[i]);

            return word;
        }

        bool Contains(const char16_t* letters, char16_t letter)
        {
            for (; *letters != 0; letters++)
            {
                if (*letters == letter)
                    return true;
            }

            return false;
        }

        bool Reads(const Glyph& glyph, char16_t letter)
        {
            if (glyph.letter == letter)
                return true;

            return glyph.alternates != nullptr && !Unicode::IsLetter(glyph.letter) && Contains(glyph.alternates, letter);
        }
    }

    struct ProfanityDictionary::Search
    {
        const Trie* trie;
        const std::vector<Glyph>* glyphs;
        int32_t count;
        bool tolerant;
        int32_t budget;
    };

    struct ProfanityDictionary::Step
    {
        int32_t node = Trie::Root;
        int32_t position = 0;
        int32_t depth = 0;
        int32_t skipped = 0;
        bool justSkipped = false;
        bool typedVowel = false;
    };

    namespace
    {
        // A typed vowel means a real word (batch, morn), except a last one (ngga)
        template <typename TStep>
        bool AcceptsSkips(const TStep& step)
        {
            return step.skipped == 0 || (!step.typedVowel && step.depth >= SkipMinWord && step.depth - step.skipped >= SkipMinTyped);
        }

        template <typename TStep>
        TStep Advance(TStep step, int32_t node, char16_t reading, const Glyph& glyph, int32_t count)
        {
            // A digit standing in for a vowel is still evasion: b4strd
            if (step.position + 1 < count && Unicode::IsLetter(glyph.letter) && IsVowel(reading))
                step.typedVowel = true;

            step.node = node;
            step.position++;
            step.depth++;
            step.justSkipped = false;
            return step;
        }
    }

    void ProfanityDictionary::AddSilly(StringView word, StringView language)
    {
        word = Trim(word);
        uint32_t bit = LanguageBit(language);

        if (word.empty() || bit == 0)
            return;

        size_t index = BitIndex(bit);

        if (_silly.size() <= index)
            _silly.resize(index + 1);

        _silly[index].emplace_back(word);
    }

    const std::vector<String>* ProfanityDictionary::GetSillyWords(StringView language) const
    {
        return SillyWords(FindLanguage(language));
    }

    const std::vector<String>* ProfanityDictionary::SillyWords(uint32_t language) const
    {
        if (language == 0 || language == AnyLanguage)
            return nullptr;

        size_t index = BitIndex(language);

        if (index >= _silly.size() || _silly[index].empty())
            return nullptr;

        return &_silly[index];
    }

    const String* ProfanityDictionary::LanguageCode(uint32_t language) const
    {
        if (language == 0 || language == AnyLanguage)
            return nullptr;

        size_t index = BitIndex(language);
        return index < _languages.size() ? &_languages[index] : nullptr;
    }

    void ProfanityDictionary::Reserve(int32_t wordCharacters, int32_t commonCharacters, int32_t allowedCharacters)
    {
        // Rough shares, measured on the built-in lists: a node per four characters, an entry per eight
        if (wordCharacters > 0)
        {
            _anchored.Reserve(_anchored.Count() + wordCharacters / 4);
            _floating.Reserve(_floating.Count() + wordCharacters / 24);
            _owned.reserve(_owned.size() + wordCharacters / 8);
            _entries.reserve(_entries.size() + wordCharacters / 8);
            _entryNext.reserve(_entryNext.size() + wordCharacters / 8);
        }

        if (commonCharacters > 0)
            _common.Reserve(_common.Count() + commonCharacters / 5, commonCharacters);

        if (allowedCharacters > 0)
            _allowed.Reserve(_allowed.Count() + allowedCharacters / 6, allowedCharacters);
    }

    bool ProfanityDictionary::Add(StringView pattern, ProfanityCategory category, StringView language, std::vector<String> replacements)
    {
        StringView text = Trim(pattern);

        if (text.empty())
            return false;

        bool leading = text.front() == u'*';
        bool trailing = text.size() > 1 && text.back() == u'*';

        while (!text.empty() && text.front() == u'*')
            text.remove_prefix(1);

        while (!text.empty() && text.back() == u'*')
            text.remove_suffix(1);

        text = Trim(text);

        _buildLetters.clear();
        _buildParts.clear();
        bool inPart = false;

        for (size_t i = 0; i < text.size(); i++)
        {
            char16_t letter = TextNormalizer::Fold(text[i]);

            if (!Unicode::IsLetterOrDigit(letter))
            {
                inPart = false;
                continue;
            }

            if (!inPart)
            {
                _buildParts.push_back(static_cast<int32_t>(_buildLetters.size()));
                inPart = true;
            }

            _buildLetters.push_back(letter);
        }

        if (_buildParts.empty())
            return false;

        uint32_t bit = LanguageBit(language);
        NoteLetters(text, bit);

        _owned.push_back(std::make_unique<ProfanityEntry>());
        ProfanityEntry* entry = _owned.back().get();
        entry->word = Lowercase(text);
        entry->category = category;
        entry->replacements = std::move(replacements);
        entry->language = bit;
        entry->special = HasSpecialLetter(text);

        if (bit != 0)
            entry->languageCode = _languages[BitIndex(bit)];

        if (_buildParts.size() == 1)
        {
            if (leading)
                entry->kind = trailing ? MatchKind::Contains : MatchKind::Suffix;
            else
                entry->kind = trailing ? MatchKind::Prefix : MatchKind::Exact;

            Insert(entry->AnchoredStart() ? _anchored : _floating, entry);
        }
        else
        {
            entry->kind = MatchKind::Exact;

            ProfanityPhrase phrase;
            phrase.entry = entry;

            for (size_t part = 0; part < _buildParts.size(); part++)
            {
                size_t from = _buildParts[part];
                size_t to = part + 1 < _buildParts.size() ? _buildParts[part + 1] : _buildLetters.size();

                std::vector<char16_t> letters;
                std::vector<int32_t> counts;

                for (size_t i = from; i < to; i++)
                {
                    if (i == from || _buildLetters[i] != _buildLetters[i - 1])
                    {
                        letters.push_back(_buildLetters[i]);
                        counts.push_back(0);
                    }

                    counts.back()++;
                }

                phrase.letters.push_back(std::move(letters));
                phrase.counts.push_back(std::move(counts));
            }

            char16_t key = phrase.letters[0][0];
            _phrases[key].push_back(std::move(phrase));
        }

        _count++;
        return true;
    }

    void ProfanityDictionary::Allow(StringView word, StringView language)
    {
        StringView text = Trim(word);

        if (text.empty())
            return;

        // No letters noted, allow lists hold other languages' words too (Hungarian words in the en list)
        uint32_t bit = LanguageBit(language);

        if (text.find(u'*') != StringView::npos)
        {
            AllowPiece(text, bit);
            return;
        }

        _buildParts.clear();
        int32_t partStart = -1;
        int32_t end = static_cast<int32_t>(text.size());

        for (int32_t i = 0; i <= end; i++)
        {
            bool inWord = i < end && Unicode::IsLetterOrDigit(TextNormalizer::Fold(text[i]));

            if (inWord)
            {
                if (partStart < 0)
                    partStart = i;

                continue;
            }

            if (partStart < 0)
                continue;

            _buildParts.push_back(partStart);
            _buildParts.push_back(i);
            partStart = -1;
        }

        size_t parts = _buildParts.size() / 2;

        if (parts == 0)
            return;

        if (parts == 1)
        {
            _allowed.Add(text.substr(_buildParts[0], _buildParts[1] - _buildParts[0]), bit != 0 ? bit : AnyLanguage);
            return;
        }

        std::vector<String> words;

        for (size_t part = 0; part < parts; part++)
            words.push_back(FoldToString(text.substr(_buildParts[part * 2], _buildParts[part * 2 + 1] - _buildParts[part * 2])));

        char16_t key = words[0][0];
        _allowedPhrases[key].push_back(std::move(words));
        _allowedPhraseCount++;
    }

    // piece*, *piece or *piece*: a word with it in it is fine
    void ProfanityDictionary::AllowPiece(StringView text, uint32_t bit)
    {
        StringView body = text;

        while (!body.empty() && body.front() == u'*')
            body.remove_prefix(1);

        while (!body.empty() && body.back() == u'*')
            body.remove_suffix(1);

        body = Trim(body);

        if (body.empty())
            return;

        for (size_t i = 0; i < body.size(); i++)
        {
            if (!Unicode::IsLetterOrDigit(TextNormalizer::Fold(body[i])))
                return;
        }

        AllowedPiece piece;
        piece.letters = FoldToString(body);
        piece.start = text.front() != u'*';
        piece.end = text.back() != u'*';
        piece.languages = bit != 0 ? bit : AnyLanguage;
        _allowedPieces.push_back(std::move(piece));
    }

    void ProfanityDictionary::Clear()
    {
        _anchored.Clear();
        _floating.Clear();
        _owned.clear();
        _entries.clear();
        _entryNext.clear();
        _phrases.clear();
        _allowed.Clear();
        _allowedPhrases.clear();
        _allowedPhraseCount = 0;
        _allowedPieces.clear();
        _common.Clear();
        _languages.clear();
        _letters.clear();
        _silly.clear();
        _count = 0;
    }

    void ProfanityDictionary::Insert(Trie& trie, ProfanityEntry* entry)
    {
        int32_t node = Trie::Root;

        for (size_t i = 0; i < _buildLetters.size(); i++)
            node = trie.GetOrAdd(node, _buildLetters[i]);

        int32_t index = static_cast<int32_t>(_entries.size());
        _entries.push_back(entry);
        _entryNext.push_back(Trie::None);

        // At the end of the chain, so entries keep the order they were listed in
        if (trie.firstEntry[node] == Trie::None)
        {
            trie.firstEntry[node] = index;
            return;
        }

        int32_t last = trie.firstEntry[node];
        ProfanityEntry* first = nullptr;

        while (true)
        {
            ProfanityEntry* other = _entries[last];

            if (first == nullptr && other->kind == entry->kind)
                first = other;

            if (_entryNext[last] == Trie::None)
                break;

            last = _entryNext[last];
        }

        _entryNext[last] = index;

        // Matching stops at the first of a kind, the other languages are reached from it
        if (first == nullptr || entry->language == 0)
            return;

        while (true)
        {
            if (first->language == entry->language)
                return;

            if (first->sibling == nullptr)
                break;

            first = first->sibling;
        }

        first->sibling = entry;
    }

    void ProfanityDictionary::AddCommon(StringView word, StringView language)
    {
        StringView text = Trim(word);

        if (text.empty())
            return;

        uint32_t bit = LanguageBit(language);
        NoteLetters(text, bit);
        _common.Add(text, bit != 0 ? bit : AnyLanguage);
    }

    bool ProfanityDictionary::IsCommon(StringView word) const
    {
        return _common.Find(word) != 0;
    }

    uint32_t ProfanityDictionary::AllowedLanguages(StringView word) const
    {
        uint32_t languages = _allowed.Find(word);

        for (size_t i = 0; i < _allowedPieces.size(); i++)
        {
            if (HasPiece(word, _allowedPieces[i]))
                languages |= _allowedPieces[i].languages;
        }

        return languages;
    }

    bool ProfanityDictionary::SameAccents(StringView text, const ProfanityEntry& entry) const
    {
        if (entry.language == 0)
            return true;

        size_t length = entry.word.size();
        size_t size = text.size();

        if (length > size || (entry.kind == MatchKind::Exact && length != size))
            return true;

        bool found = false;
        size_t last = entry.AnchoredStart() ? 0 : size - length;

        for (size_t at = entry.AnchoredEnd() ? size - length : 0; at <= last; at++)
        {
            if (!FoldedAt(text, at, entry.word))
                continue;

            found = true;

            if (AccentsAgree(text.substr(at), entry.word, entry.language))
                return true;
        }

        return !found;
    }

    // Unaccented letters could be anything, an accented one the language uses has to be the listed one
    bool ProfanityDictionary::AccentsAgree(StringView text, const String& word, uint32_t language) const
    {
        for (size_t i = 0; i < word.size(); i++)
        {
            char16_t character = text[i];

            if (character < 128 || !Unicode::IsLetter(character))
                continue;

            character = Unicode::ToLower(character);

            if (character == word[i])
                continue;

            auto users = _letters.find(character);

            if (users != _letters.end() && (users->second & language) != 0)
                return false;
        }

        return true;
    }

    uint32_t ProfanityDictionary::WordLanguages(StringView word) const
    {
        return _common.Find(word) | _allowed.Find(word);
    }

    uint32_t ProfanityDictionary::LetterLanguages(StringView word) const
    {
        uint32_t languages = AnyLanguage;
        bool any = false;

        for (size_t i = 0; i < word.size(); i++)
        {
            char16_t character = word[i];

            if (character < 128 || !Unicode::IsLetter(character))
                continue;

            auto users = _letters.find(Unicode::ToLower(character));

            if (users == _letters.end())
                continue;

            languages &= users->second;
            any = true;
        }

        return any ? languages : 0;
    }

    uint32_t ProfanityDictionary::FindLanguage(StringView code) const
    {
        if (code.empty())
            return 0;

        for (size_t i = 0; i < _languages.size(); i++)
        {
            if (SameCode(_languages[i], code))
                return 1u << i;
        }

        return 0;
    }

    uint32_t ProfanityDictionary::LanguageBit(StringView code)
    {
        if (IsBlank(code))
            return 0;

        uint32_t bit = FindLanguage(code);

        if (bit != 0 || _languages.size() >= MaxLanguages)
            return bit;

        // Stored without the region, en-US is en
        _languages.push_back(PurrFanity::LanguageCode(code));
        return 1u << (_languages.size() - 1);
    }

    void ProfanityDictionary::NoteLetters(StringView text, uint32_t bit)
    {
        if (bit == 0)
            return;

        for (size_t i = 0; i < text.size(); i++)
        {
            char16_t character = text[i];

            if (character < 128 || !Unicode::IsLetter(character))
                continue;

            _letters[Unicode::ToLower(character)] |= bit;
        }
    }

    bool ProfanityDictionary::HasSpecialLetter(StringView text)
    {
        for (size_t i = 0; i < text.size(); i++)
        {
            if (text[i] >= 128 && Unicode::IsLetter(text[i]))
                return true;
        }

        return false;
    }

    const ProfanityEntry* ProfanityDictionary::Match(const std::vector<Glyph>& glyphs, int32_t count, bool tolerant, bool whole) const
    {
        if (count == 0)
            return nullptr;

        Search search { &_anchored, &glyphs, count, tolerant, MaxSteps };
        const ProfanityEntry* entry = Walk(Step(), search);

        if (entry != nullptr || whole || _floating.IsEmpty())
            return entry;

        search.trie = &_floating;

        for (int32_t start = 0; start < count; start++)
        {
            search.budget = MaxSteps;

            Step step;
            step.position = start;
            entry = Walk(step, search);

            if (entry != nullptr)
                return entry;
        }

        return nullptr;
    }

    const ProfanityEntry* ProfanityDictionary::Walk(Step step, Search& search) const
    {
        if (--search.budget < 0)
            return nullptr;

        const Trie& trie = *search.trie;
        int32_t node = step.node;
        const ProfanityEntry* here = nullptr;

        if (!step.justSkipped && AcceptsSkips(step))
        {
            for (int32_t e = trie.firstEntry[node]; e != Trie::None; e = _entryNext[e])
            {
                if (!_entries[e]->AnchoredEnd() || step.position == search.count)
                {
                    here = _entries[e];
                    break;
                }
            }

            // A longer entry for the rest of the word wins over a shorter wildcard: arschloch => ekel over arsch*
            if (here != nullptr && (here->AnchoredEnd() || step.position == search.count || !trie.HasChildren(node)))
                return here;
        }

        const ProfanityEntry* found = Descend(step, search);
        return found != nullptr ? found : here;
    }

    const ProfanityEntry* ProfanityDictionary::Descend(Step step, Search& search) const
    {
        const Trie& trie = *search.trie;
        int32_t node = step.node;
        bool hasChildren = trie.HasChildren(node);
        char16_t nodeLetter = trie.letters[node];
        const ProfanityEntry* found;

        // Left out vowels, never the first letter or half of a double vowel (coolie isn't cole)
        if (hasChildren && search.tolerant && step.depth > 0)
        {
            for (int32_t v = 0; v < 5; v++)
            {
                char16_t vowel = Vowels[v];

                if (vowel == nodeLetter)
                    continue;

                int32_t skipped = trie.Child(node, vowel);

                if (skipped == Trie::None || trie.Child(skipped, vowel) != Trie::None)
                    continue;

                Step skip = step;
                skip.node = skipped;
                skip.depth++;
                skip.skipped++;
                skip.justSkipped = true;
                found = Walk(skip, search);

                if (found != nullptr)
                    return found;
            }
        }

        if (step.position == search.count)
            return nullptr;

        const std::vector<Glyph>& glyphs = *search.glyphs;
        const Glyph& glyph = glyphs[step.position];

        if (hasChildren)
        {
            int32_t next = trie.Child(node, glyph.letter);

            if (next != Trie::None)
            {
                found = Walk(Advance(step, next, glyph.letter, glyph, search.count), search);

                if (found != nullptr)
                    return found;
            }

            if (glyph.alternates != nullptr)
            {
                for (const char16_t* alternate = glyph.alternates; *alternate != 0; alternate++)
                {
                    next = trie.Child(node, *alternate);

                    if (next == Trie::None)
                        continue;

                    found = Walk(Advance(step, next, *alternate, glyph, search.count), search);

                    if (found != nullptr)
                        return found;
                }
            }
        }

        if (!search.tolerant || step.depth == 0)
            return nullptr;

        // Stretched letters, also when a symbol does the stretching: fuuuck, fa4g, f@@g
        if (!step.justSkipped && step.position > 0 && Reads(glyph, nodeLetter) && Reads(glyphs[step.position - 1], nodeLetter))
        {
            Step stay = step;
            stay.position++;
            found = Walk(stay, search);

            if (found != nullptr)
                return found;
        }

        // A symbol stuck in between letters: fu|ck, sh$it
        if (glyph.filler)
        {
            Step past = step;
            past.position++;
            past.justSkipped = false;
            return Walk(past, search);
        }

        return nullptr;
    }

    int32_t ProfanityDictionary::MatchAllowedPhrase(StringView text, const std::vector<Token>& tokens, int32_t tokenIndex) const
    {
        const Token& first = tokens[tokenIndex];

        // Only symbols (!!!), nothing to look up
        if (first.coreEnd <= first.coreStart)
            return 0;

        auto list = _allowedPhrases.find(TextNormalizer::Fold(text[first.coreStart]));

        if (list == _allowedPhrases.end())
            return 0;

        int32_t longest = 0;
        int32_t tokenCount = static_cast<int32_t>(tokens.size());

        for (const std::vector<String>& parts : list->second)
        {
            int32_t partCount = static_cast<int32_t>(parts.size());

            if (partCount <= longest || tokenIndex + partCount > tokenCount)
                continue;

            bool matched = true;

            for (int32_t part = 0; part < partCount && matched; part++)
            {
                const Token& token = tokens[tokenIndex + part];
                const String& word = parts[part];

                if (token.coreEnd - token.coreStart != static_cast<int32_t>(word.size()))
                {
                    matched = false;
                    break;
                }

                for (size_t i = 0; i < word.size(); i++)
                {
                    if (TextNormalizer::Fold(text[token.coreStart + i]) != word[i])
                    {
                        matched = false;
                        break;
                    }
                }
            }

            if (matched)
                longest = partCount;
        }

        return longest;
    }

    const ProfanityEntry* ProfanityDictionary::MatchPhrase(const Tokens& words, int32_t tokenIndex, bool tolerant, int32_t& lastToken) const
    {
        lastToken = tokenIndex;
        const Token& first = words.tokens[tokenIndex];

        if (first.runCount == 0)
            return nullptr;

        auto list = _phrases.find(words.letters[first.runStart]);

        if (list == _phrases.end())
            return nullptr;

        int32_t tokenCount = static_cast<int32_t>(words.tokens.size());

        for (const ProfanityPhrase& phrase : list->second)
        {
            int32_t parts = static_cast<int32_t>(phrase.letters.size());

            if (tokenIndex + parts > tokenCount)
                continue;

            bool matched = true;

            for (int32_t part = 0; part < parts && matched; part++)
            {
                const Token& token = words.tokens[tokenIndex + part];
                const std::vector<char16_t>& partLetters = phrase.letters[part];
                const std::vector<int32_t>& partCounts = phrase.counts[part];

                if (token.runCount != static_cast<int32_t>(partLetters.size()))
                {
                    matched = false;
                    break;
                }

                for (size_t k = 0; k < partLetters.size(); k++)
                {
                    int32_t actual = words.counts[token.runStart + k];

                    if (words.letters[token.runStart + k] != partLetters[k] || (tolerant ? actual < partCounts[k] : actual != partCounts[k]))
                    {
                        matched = false;
                        break;
                    }
                }
            }

            if (!matched)
                continue;

            lastToken = tokenIndex + parts - 1;
            return phrase.entry;
        }

        return nullptr;
    }
}