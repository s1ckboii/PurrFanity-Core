#include "ProfanityFilter.h"
#include "TextNormalizer.h"
#include "Unicode.h"

#include <algorithm>

namespace PurrFanity
{
    using namespace Detail;

    namespace
    {
        // Words on each side looked at to tell languages apart
        const int32_t ContextWords = 4;
        const int32_t MaxSpelled = 16;

        // Longest number of words read as one
        const int32_t MaxPieces = 4;

        bool IsEmpty(const std::vector<String>* pool)
        {
            return pool == nullptr || pool->empty();
        }

        bool IsLetterOrDigit(char16_t c)
        {
            return TextNormalizer::IsLetter(c) || Unicode::IsDigit(c);
        }

        bool HasWhiteSpace(StringView text, int32_t start, int32_t end)
        {
            for (int32_t i = start; i < end; i++)
            {
                if (Unicode::IsWhiteSpace(text[i]))
                    return true;
            }

            return false;
        }

        int32_t VisibleLength(StringView text, int32_t start, int32_t end)
        {
            int32_t visible = 0;

            for (int32_t i = start; i < end; i++)
            {
                char16_t drawn;
                int32_t sequence = TextNormalizer::Sequence(text, i, drawn);

                if (sequence > 0 && i + sequence <= end)
                    i += sequence - 1;
                else if (TextNormalizer::IsInvisible(text[i]))
                    continue;

                visible++;
            }

            return visible;
        }

        void AppendRuns(StringView text, int32_t start, int32_t end, bool leet, Tokens& words)
        {
            int32_t first = static_cast<int32_t>(words.letters.size());

            for (int32_t i = start; i < end; i++)
            {
                if (TextNormalizer::IsInvisible(text[i]))
                    continue;

                char16_t character = 0;
                int32_t sequence = leet ? TextNormalizer::Sequence(text, i, character) : 0;

                if (sequence > 0 && i + sequence <= end)
                    i += sequence - 1;
                else
                {
                    character = TextNormalizer::Fold(text[i]);

                    if (leet)
                        character = TextNormalizer::Leet(character);
                }

                int32_t last = static_cast<int32_t>(words.letters.size()) - 1;

                if (last >= first && words.letters[last] == character)
                    words.counts[last]++;
                else
                {
                    words.letters.push_back(character);
                    words.counts.push_back(1);
                }
            }
        }

        bool Keeps(MaskStyle style, char16_t character, bool first, bool last)
        {
            switch (style)
            {
                // Vowels and anything standing in for a letter go, separators like s.h.i.t stay
                case MaskStyle::Vowels:
                {
                    if (!Unicode::IsLetter(character))
                        return !Unicode::IsDigit(character) && !TextNormalizer::IsLeetSymbol(character);

                    char16_t folded = TextNormalizer::Fold(character);
                    return folded != u'a' && folded != u'e' && folded != u'i' && folded != u'o' && folded != u'u';
                }
                case MaskStyle::KeepFirst:
                    return first;
                case MaskStyle::KeepEnds:
                    return first || last;
                default:
                    return false;
            }
        }

        const ProfanityEntry* Pick(const ProfanityEntry* entry, uint32_t language)
        {
            if (language == 0)
                return nullptr;

            for (const ProfanityEntry* candidate = entry; candidate != nullptr; candidate = candidate->sibling)
            {
                if (candidate->language == language)
                    return candidate;
            }

            return nullptr;
        }

        StringView Core(StringView text, const Token& token)
        {
            return text.substr(token.coreStart, token.coreEnd - token.coreStart);
        }
    }

    struct ProfanityFilter::Scratch
    {
        // A match on a word that's ordinary in another language, settled once the whole text is read
        struct Undecided
        {
            int32_t match = 0;
            uint32_t others = 0;
            bool filtered = false;
        };

        std::vector<Glyph> glyphs = std::vector<Glyph>(128);
        int32_t glyphCount = 0;
        Tokens words;
        std::vector<bool> allowed;
        std::vector<ProfanityMatch> matches;
        std::vector<Undecided> undecided;
        uint32_t sender = 0;
    };

    ProfanityFilter::Scratch& ProfanityFilter::GetScratch()
    {
        thread_local Scratch scratch;
        return scratch;
    }

    ProfanityFilter::ProfanityFilter(const ProfanityDictionary& dictionary, ProfanityFilterSettings settings)
        : _dictionary(&dictionary), _settings(std::move(settings))
    {
    }

    bool ProfanityFilter::Contains(StringView text, StringView language) const
    {
        if (!_settings.enabled || text.empty())
            return false;

        Scratch& scratch = GetScratch();
        FindMatches(text, scratch, true, language);
        return !scratch.matches.empty();
    }

    bool ProfanityFilter::Contains(StringView text, ProfanityCategory& categories, StringView language) const
    {
        categories = ProfanityCategory::None;

        if (!_settings.enabled || text.empty())
            return false;

        Scratch& scratch = GetScratch();
        FindMatches(text, scratch, false, language);

        for (size_t i = 0; i < scratch.matches.size(); i++)
            categories |= scratch.matches[i].Category();

        return !scratch.matches.empty();
    }

    String ProfanityFilter::Filter(StringView text, StringView language) const
    {
        String output;
        TryFilter(text, output, {}, language);
        return output;
    }

    bool ProfanityFilter::TryFilter(StringView text, String& output, ForcedAction forcedAction, StringView language) const
    {
        output.clear();

        if (!_settings.enabled || text.empty())
        {
            output.append(text);
            return true;
        }

        Scratch& scratch = GetScratch();
        FindMatches(text, scratch, false, language);

        if (scratch.matches.empty())
        {
            output.append(text);
            return true;
        }

        ProfanityCategory categories;

        if (IsBlocked(scratch.matches, forcedAction, categories))
            return false;

        AppendFiltered(output, text, scratch, forcedAction);
        return true;
    }

    bool ProfanityFilter::TryCheck(StringView text, String& output, std::vector<ProfanityMatch>& matches, ForcedAction forcedAction, StringView language) const
    {
        output.clear();
        matches.clear();

        if (!_settings.enabled || text.empty())
        {
            output.append(text);
            return true;
        }

        Scratch& scratch = GetScratch();
        FindMatches(text, scratch, false, language);
        matches.insert(matches.end(), scratch.matches.begin(), scratch.matches.end());

        if (matches.empty())
        {
            output.append(text);
            return true;
        }

        ProfanityCategory categories;

        if (IsBlocked(scratch.matches, forcedAction, categories))
            return false;

        AppendFiltered(output, text, scratch, forcedAction);
        return true;
    }

    ProfanityResult ProfanityFilter::Check(StringView text, ForcedAction forcedAction, StringView language) const
    {
        ProfanityResult result;

        if (!_settings.enabled || text.empty())
        {
            result.filtered = String(text);
            return result;
        }

        Scratch& scratch = GetScratch();
        FindMatches(text, scratch, false, language);

        if (scratch.matches.empty())
        {
            result.filtered = String(text);
            return result;
        }

        result.matches = scratch.matches;
        result.blocked = IsBlocked(scratch.matches, forcedAction, result.categories);

        if (!result.blocked)
            AppendFiltered(result.filtered, text, scratch, forcedAction);

        return result;
    }

    bool ProfanityFilter::IsBlocked(const std::vector<ProfanityMatch>& matches, ForcedAction forcedAction, ProfanityCategory& categories) const
    {
        categories = ProfanityCategory::None;
        bool blocked = false;

        for (size_t i = 0; i < matches.size(); i++)
        {
            categories |= matches[i].Category();

            if (forcedAction.value_or(_settings.GetAction(matches[i].Category())) == ProfanityAction::Block)
                blocked = true;
        }

        return blocked;
    }

    void ProfanityFilter::AppendFiltered(String& output, StringView text, Scratch& scratch, ForcedAction forcedAction) const
    {
        int32_t position = 0;

        for (size_t i = 0; i < scratch.matches.size(); i++)
        {
            const ProfanityMatch& match = scratch.matches[i];
            output.append(text.substr(position, match.index - position));
            AppendReplacement(output, text, scratch, match, forcedAction.value_or(_settings.GetAction(match.Category())));
            position = match.index + match.length;
        }

        output.append(text.substr(position));
    }

    void ProfanityFilter::AppendReplacement(String& output, StringView text, Scratch& scratch, const ProfanityMatch& match, ProfanityAction action) const
    {
        const std::vector<String>* pool = nullptr;
        const ProfanityEntry* entry = Chosen(text, scratch, match);

        if (action == ProfanityAction::ReplaceSimilar)
            pool = &entry->replacements;

        // No similar word listed, a silly one is better than ****
        if (action == ProfanityAction::ReplaceSilly || (action == ProfanityAction::ReplaceSimilar && IsEmpty(pool)))
            pool = SillyPool(entry->language, scratch);

        if (IsEmpty(pool))
        {
            AppendMask(output, text, match, _settings.maskStyle);
            return;
        }

        // Same message, same pick (FNV-1a)
        uint32_t hash = 2166136261u;
        int32_t upper = 0;
        int32_t lower = 0;
        bool startsUpper = false;
        bool seenLetter = false;

        for (int32_t i = 0; i < match.length; i++)
        {
            char16_t character = text[match.index + i];
            hash = (hash ^ Unicode::ToLower(character)) * 16777619u;

            if (!Unicode::IsLetter(character))
                continue;

            bool isUpper = Unicode::IsUpper(character);

            if (!seenLetter)
            {
                seenLetter = true;
                startsUpper = isUpper;
            }

            if (isUpper)
                upper++;
            else
                lower++;
        }

        hash = (hash ^ static_cast<uint32_t>(match.index)) * 16777619u;

        const String& replacement = (*pool)[hash % static_cast<uint32_t>(pool->size())];

        if (replacement.empty())
            return;

        if (upper > 1 && lower == 0)
        {
            for (size_t i = 0; i < replacement.size(); i++)
                output.push_back(Unicode::ToUpper(replacement[i]));
        }
        else if (startsUpper)
        {
            output.push_back(Unicode::ToUpper(replacement[0]));
            output.append(replacement, 1, String::npos);
        }
        else
            output.append(replacement);
    }

    void ProfanityFilter::AppendMask(String& output, StringView text, const ProfanityMatch& match, MaskStyle style) const
    {
        size_t start = output.size();
        int32_t firstLetter = -1;
        int32_t lastLetter = -1;

        for (int32_t i = 0; i < match.length; i++)
        {
            if (!Unicode::IsLetterOrDigit(text[match.index + i]))
                continue;

            if (firstLetter < 0)
                firstLetter = i;

            lastLetter = i;
        }

        StringView symbols = _settings.maskSymbols.empty() ? StringView(ProfanityFilterSettings::DefaultMaskSymbols) : StringView(_settings.maskSymbols);
        int32_t masked = 0;

        for (int32_t i = 0; i < match.length; i++)
        {
            char16_t character = text[match.index + i];

            if (Unicode::IsWhiteSpace(character) || Keeps(style, character, i == firstLetter, i == lastLetter))
            {
                output.push_back(character);
                continue;
            }

            output.push_back(style == MaskStyle::Symbols ? symbols[(match.index + masked) % symbols.size()] : _settings.maskCharacter);
            masked++;
        }

        if (masked > 0 || style == MaskStyle::All)
            return;

        // Nothing got hidden (fvck has no vowels, a two letter word in KeepEnds), try the next stricter style
        output.resize(start);

        MaskStyle stricter = MaskStyle::All;

        if (style == MaskStyle::Vowels)
            stricter = MaskStyle::KeepEnds;
        else if (style == MaskStyle::KeepEnds)
            stricter = MaskStyle::KeepFirst;

        AppendMask(output, text, match, stricter);
    }

    // Same word listed in several languages (idiota, accented in hu, plain in es): the one of the language it's used in,
    // then the sender's, then English, then the first language loaded
    const ProfanityEntry* ProfanityFilter::Chosen(StringView text, Scratch& scratch, const ProfanityMatch& match) const
    {
        const ProfanityEntry* entry = match.entry;

        if (entry == nullptr || entry->sibling == nullptr)
            return entry;

        const ProfanityEntry* chosen = Pick(entry, UsedLanguage(text, scratch, match));

        if (chosen == nullptr && scratch.sender != 0)
            chosen = Pick(entry, scratch.sender);

        if (chosen == nullptr)
            chosen = Pick(entry, _dictionary->FindLanguage(u"en"));

        return chosen != nullptr ? chosen : entry;
    }

    const std::vector<String>* ProfanityFilter::SillyPool(uint32_t language, Scratch& scratch) const
    {
        if (language == 0)
            language = scratch.sender;

        const String* code = _dictionary->LanguageCode(language);
        const std::vector<String>* pool = code != nullptr ? _settings.SillyWordsOf(*code) : nullptr;

        if (IsEmpty(pool))
            pool = &_settings.sillyWords;

        if (IsEmpty(pool))
            pool = _dictionary->SillyWords(language);

        if (IsEmpty(pool))
            pool = _dictionary->SillyWords(_dictionary->FindLanguage(u"en"));

        return IsEmpty(pool) ? &ProfanityFilterSettings::DefaultSillyWords() : pool;
    }

    uint32_t ProfanityFilter::UsedLanguage(StringView text, Scratch& scratch, const ProfanityMatch& match) const
    {
        if (match.token < 0)
            return 0;

        const std::vector<Token>& tokens = scratch.words.tokens;
        uint32_t letters = _dictionary->LetterLanguages(Core(text, tokens[match.token]));
        int32_t first = std::max(0, match.token - ContextWords);
        int32_t last = std::min(static_cast<int32_t>(tokens.size()) - 1, match.token + ContextWords);
        uint32_t best = 0;
        int32_t bestScore = 0;
        bool tied = false;

        for (const ProfanityEntry* candidate = match.entry; candidate != nullptr; candidate = candidate->sibling)
        {
            uint32_t language = candidate->language;

            // o with double acute is Hungarian, n with tilde is Spanish
            if (letters != 0 && (letters & language) == 0)
                continue;

            int32_t score = 0;

            for (int32_t t = first; t <= last; t++)
            {
                if (t == match.token)
                    continue;

                uint32_t languages = TokenLanguages(text, scratch, t);

                if (languages != ProfanityDictionary::AnyLanguage && (languages & language) != 0)
                    score++;
            }

            if (score > bestScore)
            {
                best = language;
                bestScore = score;
                tied = false;
            }
            else if (score == bestScore && score > 0)
                tied = true;
        }

        return tied ? 0 : best;
    }

    void ProfanityFilter::FindMatches(StringView text, Scratch& scratch, bool firstOnly, StringView language) const
    {
        scratch.sender = _dictionary->FindLanguage(language);

        std::vector<Token>& tokens = scratch.words.tokens;
        std::vector<ProfanityMatch>& matches = scratch.matches;

        scratch.words.letters.clear();
        scratch.words.counts.clear();
        tokens.clear();
        matches.clear();
        scratch.undecided.clear();

        bool evasion = _settings.detectEvasion;
        Tokenize(text, scratch);

        int32_t tokenCount = static_cast<int32_t>(tokens.size());
        bool hasAllowedPhrases = _dictionary->HasAllowedPhrases();

        if (hasAllowedPhrases)
        {
            scratch.allowed.assign(tokenCount, false);

            for (int32_t t = 0; t < tokenCount; t++)
            {
                int32_t covered = _dictionary->MatchAllowedPhrase(text, tokens, t);

                for (int32_t j = 0; j < covered; j++)
                    scratch.allowed[t + j] = true;
            }
        }

        bool hasPhrases = _dictionary->HasPhrases();
        int32_t index = 0;

        while (index < tokenCount)
        {
            // Spelled out: s h i t
            if (evasion && tokens[index].single)
            {
                int32_t spelled = MatchSpelled(text, scratch, index, hasAllowedPhrases);

                if (spelled > 0)
                {
                    if (firstOnly)
                        return;

                    index += spelled;
                    continue;
                }
            }

            // Split up by spaces: fu ck, f u ck, f uck
            int32_t pieces = evasion ? MatchPieces(text, scratch, index, hasAllowedPhrases) : 0;

            if (pieces > 0)
            {
                if (firstOnly)
                    return;

                index += pieces;
                continue;
            }

            int32_t groupEnd = index + 1;

            while (evasion && groupEnd < tokenCount && tokens[groupEnd].glued)
                groupEnd++;

            size_t before = matches.size();
            int32_t next = groupEnd;
            bool groupAllowed = false;

            for (int32_t t = index; t < groupEnd; t++)
            {
                const Token& token = tokens[t];

                if (hasAllowedPhrases && scratch.allowed[t])
                {
                    groupAllowed = true;
                    continue;
                }

                if (hasPhrases)
                {
                    int32_t lastToken;
                    const ProfanityEntry* phrase = _dictionary->MatchPhrase(scratch.words, t, evasion, lastToken);

                    if (phrase != nullptr)
                    {
                        matches.push_back({ token.coreStart, tokens[lastToken].coreEnd - token.coreStart, -1, phrase });

                        if (firstOnly)
                            return;

                        t = lastToken;
                        next = std::max(next, lastToken + 1);
                        continue;
                    }
                }

                int32_t matchStart;
                int32_t matchEnd;
                const ProfanityEntry* entry = MatchToken(text, token, scratch, matchStart, matchEnd);

                if (entry == nullptr)
                    continue;

                if (IsAllowed(text, token, *entry))
                {
                    groupAllowed = true;
                    continue;
                }

                matches.push_back({ matchStart, matchEnd - matchStart, t, entry });

                uint32_t others = OtherLanguages(text, token, *entry);

                if (others != 0)
                {
                    Scratch::Undecided word;
                    word.match = static_cast<int32_t>(matches.size()) - 1;
                    word.others = others;
                    scratch.undecided.push_back(word);
                    continue;
                }

                if (firstOnly)
                    return;
            }

            // Recognizing 5_/TuP1___D as stupid
            if (matches.size() == before && groupEnd - index > 1 && !groupAllowed)
            {
                const ProfanityEntry* entry = MatchJoined(text, scratch, index, groupEnd);

                if (entry != nullptr)
                {
                    int32_t start = tokens[index].start;
                    matches.push_back({ start, tokens[groupEnd - 1].end - start, -1, entry });

                    if (firstOnly)
                        return;
                }
            }

            index = next;
        }

        if (!scratch.undecided.empty())
            Settle(text, scratch, language);
    }

    bool ProfanityFilter::IsAllowed(StringView text, const Token& token, const ProfanityEntry& entry) const
    {
        StringView word = Core(text, token);

        if (!_dictionary->SameAccents(word, entry))
            return true;

        uint32_t allowed = _dictionary->AllowedLanguages(word);

        return allowed != 0 && (allowed == ProfanityDictionary::AnyLanguage || entry.language == 0 || (allowed & entry.language) != 0);
    }

    // The matched word is an ordinary word in other loaded languages (Hungarian asz for english ass)
    uint32_t ProfanityFilter::OtherLanguages(StringView text, const Token& token, const ProfanityEntry& entry) const
    {
        if (entry.language == 0 || !_dictionary->HasLanguages())
            return 0;

        uint32_t languages = _dictionary->WordLanguages(Core(text, token));

        // Typed with symbols it isnt listed anywhere, but the word it reads as might be
        if (entry.kind == MatchKind::Exact)
            languages |= _dictionary->WordLanguages(entry.word);

        return languages == ProfanityDictionary::AnyLanguage ? 0 : languages & ~entry.language;
    }

    void ProfanityFilter::Settle(StringView text, Scratch& scratch, StringView language) const
    {
        std::vector<Scratch::Undecided>& undecided = scratch.undecided;
        uint32_t hint = _dictionary->FindLanguage(language.empty() ? StringView(_settings.fallbackLanguage) : language);

        // All decided first, every one reads the others as still undecided
        for (size_t i = 0; i < undecided.size(); i++)
            undecided[i].filtered = Filters(text, scratch, static_cast<int32_t>(i), hint);

        // From the back, so removing one keeps the earlier indexes
        for (size_t i = undecided.size(); i-- > 0;)
        {
            if (!undecided[i].filtered)
                scratch.matches.erase(scratch.matches.begin() + undecided[i].match);
        }
    }

    bool ProfanityFilter::Filters(StringView text, Scratch& scratch, int32_t undecided, uint32_t hint) const
    {
        const std::vector<Token>& tokens = scratch.words.tokens;
        const Scratch::Undecided& word = scratch.undecided[undecided];
        const ProfanityMatch& match = scratch.matches[word.match];
        StringView core = Core(text, tokens[match.token]);
        uint32_t own = match.entry->language;
        uint32_t others = word.others;

        // Its own letters: an accented asz is Hungarian, whatever is around it
        uint32_t letters = _dictionary->LetterLanguages(core);
        bool ownLetters = (letters & own) != 0;

        if (letters != 0 && ownLetters != ((letters & others) != 0))
            return ownLetters;

        // Typed without the listed words accents by someone who types them
        if (match.entry->special && !ProfanityDictionary::HasSpecialLetter(core))
        {
            for (size_t t = 0; t < tokens.size(); t++)
            {
                if (static_cast<int32_t>(t) != match.token && (_dictionary->LetterLanguages(Core(text, tokens[t])) & own) != 0)
                    return false;
            }
        }

        // The words around it
        int32_t score = 0;
        int32_t first = std::max(0, match.token - ContextWords);
        int32_t last = std::min(static_cast<int32_t>(tokens.size()) - 1, match.token + ContextWords);

        for (int32_t t = first; t <= last; t++)
        {
            if (t == match.token)
                continue;

            uint32_t languages = TokenLanguages(text, scratch, t);

            if (languages == ProfanityDictionary::AnyLanguage)
                continue;

            bool isOwn = (languages & own) != 0;
            bool isOther = (languages & others) != 0;

            if (isOwn && !isOther)
                score++;
            else if (isOther && !isOwn)
                score--;
        }

        if (score != 0)
            return score > 0;

        return (hint & others) == 0;
    }

    uint32_t ProfanityFilter::TokenLanguages(StringView text, Scratch& scratch, int32_t index) const
    {
        StringView core = Core(text, scratch.words.tokens[index]);
        uint32_t languages = _dictionary->WordLanguages(core) | _dictionary->LetterLanguages(core);

        for (size_t m = 0; m < scratch.matches.size(); m++)
        {
            if (scratch.matches[m].token != index)
                continue;

            bool undecided = false;

            for (size_t i = 0; i < scratch.undecided.size() && !undecided; i++)
                undecided = scratch.undecided[i].match == static_cast<int32_t>(m);

            if (!undecided)
                languages |= scratch.matches[m].entry->language;
        }

        return languages;
    }

    void ProfanityFilter::Tokenize(StringView text, Scratch& scratch) const
    {
        bool evasion = _settings.detectEvasion;
        int32_t length = static_cast<int32_t>(text.size());
        int32_t previousEnd = -1;
        int32_t i = 0;

        while (i < length)
        {
            int32_t read = TextNormalizer::WordCharLength(text, i, evasion);

            if (read == 0)
            {
                i++;
                continue;
            }

            Token token;
            token.start = i;

            while (read > 0)
            {
                // A sequence is drawn as a letter: |\|1..
                if (read > 1 || TextNormalizer::IsLetter(text[i]))
                    token.hasLetter = true;

                i += read;
                read = i < length ? TextNormalizer::WordCharLength(text, i, evasion) : 0;
            }

            token.end = i;
            token.coreStart = token.start;
            token.coreEnd = token.end;

            if (evasion)
            {
                while (token.coreStart < token.coreEnd && !IsLetterOrDigit(text[token.coreStart]))
                    token.coreStart++;

                while (token.coreEnd > token.coreStart && !IsLetterOrDigit(text[token.coreEnd - 1]))
                    token.coreEnd--;

                token.glued = previousEnd >= 0 && !HasWhiteSpace(text, previousEnd, token.start);

                // A lone symbol is a letter too when spelled out: f u | c k
                if (token.coreEnd > token.coreStart)
                    token.single = VisibleLength(text, token.coreStart, token.coreEnd) == 1;
                else
                    token.single = VisibleLength(text, token.start, token.end) == 1;
            }

            previousEnd = token.end;

            token.runStart = static_cast<int32_t>(scratch.words.letters.size());
            AppendRuns(text, token.coreStart, token.coreEnd, evasion, scratch.words);
            token.runCount = static_cast<int32_t>(scratch.words.letters.size()) - token.runStart;
            scratch.words.tokens.push_back(token);
        }
    }

    const ProfanityEntry* ProfanityFilter::MatchToken(StringView text, const Token& token, Scratch& scratch, int32_t& matchStart, int32_t& matchEnd) const
    {
        matchStart = token.coreStart;
        matchEnd = token.coreEnd;

        // Plain numbers aren't words, otherwise "455" reads as "ass"
        if (!token.hasLetter)
            return nullptr;

        if (token.start != token.coreStart || token.end != token.coreEnd)
        {
            scratch.glyphCount = 0;
            AddGlyphs(text, token.start, token.end, scratch);

            const ProfanityEntry* entry = Match(scratch, false);

            if (entry != nullptr)
            {
                matchStart = token.start;
                matchEnd = token.end;
                return entry;
            }
        }

        scratch.glyphCount = 0;
        AddGlyphs(text, token.coreStart, token.coreEnd, scratch);
        return Match(scratch, false);
    }

    const ProfanityEntry* ProfanityFilter::MatchJoined(StringView text, Scratch& scratch, int32_t first, int32_t end) const
    {
        const std::vector<Token>& tokens = scratch.words.tokens;
        bool hasLetter = false;
        scratch.glyphCount = 0;

        for (int32_t t = first; t < end; t++)
        {
            hasLetter |= tokens[t].hasLetter;
            AddGlyphs(text, tokens[t].start, tokens[t].end, scratch);
        }

        return hasLetter ? Match(scratch, true) : nullptr;
    }

    int32_t ProfanityFilter::MatchSpelled(StringView text, Scratch& scratch, int32_t first, bool hasAllowedPhrases) const
    {
        const std::vector<Token>& tokens = scratch.words.tokens;
        int32_t tokenCount = static_cast<int32_t>(tokens.size());
        int32_t last = first;

        while (last < tokenCount && last - first < MaxSpelled && tokens[last].single && !(hasAllowedPhrases && scratch.allowed[last]))
            last++;

        // Longest first
        for (int32_t count = last - first; count >= 3; count--)
        {
            bool hasLetter = false;
            scratch.glyphCount = 0;

            for (int32_t t = first; t < first + count; t++)
            {
                const Token& token = tokens[t];
                hasLetter |= token.hasLetter;

                if (token.coreEnd > token.coreStart)
                    AddGlyphs(text, token.coreStart, token.coreEnd, scratch);
                else
                    AddGlyphs(text, token.start, token.end, scratch);
            }

            const ProfanityEntry* entry = hasLetter ? Match(scratch, true) : nullptr;

            if (entry == nullptr)
                continue;

            int32_t start = tokens[first].coreStart;
            scratch.matches.push_back({ start, tokens[first + count - 1].coreEnd - start, -1, entry });
            return count;
        }

        return 0;
    }

    // Standalone words read as one word, longest first. Returns how many were used, 0 when none.
    int32_t ProfanityFilter::MatchPieces(StringView text, Scratch& scratch, int32_t first, bool hasAllowedPhrases) const
    {
        if (!_dictionary->HasCommon())
            return 0;

        const std::vector<Token>& tokens = scratch.words.tokens;

        for (int32_t count = MaxPieces; count >= 2; count--)
        {
            if (!CanJoin(text, scratch, first, count, hasAllowedPhrases))
                continue;

            scratch.glyphCount = 0;

            for (int32_t piece = first; piece < first + count; piece++)
                AddGlyphs(text, tokens[piece].coreStart, tokens[piece].coreEnd, scratch);

            const ProfanityEntry* entry = Match(scratch, true);

            if (entry == nullptr || !PiecesAreFragments(text, scratch, first, count))
                continue;

            int32_t start = tokens[first].coreStart;
            scratch.matches.push_back({ start, tokens[first + count - 1].coreEnd - start, -1, entry });
            return count;
        }

        return 0;
    }

    // Pieces need to stand alone, and more than two need a short one among them (f u ck), so three real words never join
    bool ProfanityFilter::CanJoin(StringView text, Scratch& scratch, int32_t first, int32_t count, bool hasAllowedPhrases) const
    {
        const std::vector<Token>& tokens = scratch.words.tokens;
        int32_t tokenCount = static_cast<int32_t>(tokens.size());
        int32_t end = first + count;

        if (end > tokenCount || tokens[first].glued || (end < tokenCount && tokens[end].glued))
            return false;

        bool hasLetter = false;
        bool hasShort = false;

        for (int32_t piece = first; piece < end; piece++)
        {
            const Token& token = tokens[piece];

            if ((piece > first && token.glued) || (hasAllowedPhrases && scratch.allowed[piece]))
                return false;

            int32_t length = VisibleLength(text, token.coreStart, token.coreEnd);

            if (length == 0)
                return false;

            hasLetter |= token.hasLetter;
            hasShort |= length <= 2;
        }

        return hasLetter && (count == 2 || hasShort);
    }

    // No piece is filtered on its own, or a common word (pen is)
    bool ProfanityFilter::PiecesAreFragments(StringView text, Scratch& scratch, int32_t first, int32_t count) const
    {
        const std::vector<Token>& tokens = scratch.words.tokens;

        for (int32_t piece = first; piece < first + count; piece++)
        {
            const Token& token = tokens[piece];
            int32_t matchStart;
            int32_t matchEnd;

            if (MatchToken(text, token, scratch, matchStart, matchEnd) != nullptr)
                return false;

            if (VisibleLength(text, token.coreStart, token.coreEnd) >= 2 && _dictionary->IsCommon(Core(text, token)))
                return false;
        }

        return true;
    }

    const ProfanityEntry* ProfanityFilter::Match(Scratch& scratch, bool whole) const
    {
        std::vector<Glyph>& glyphs = scratch.glyphs;
        int32_t count = scratch.glyphCount;

        for (int32_t i = 0; i < count;)
        {
            int32_t end = i + 1;

            while (end < count && glyphs[end].letter == glyphs[i].letter)
                end++;

            for (int32_t k = i; k < end; k++)
                glyphs[k].run = end - i;

            i = end;
        }

        return _dictionary->Match(glyphs, count, _settings.detectEvasion, whole);
    }

    void ProfanityFilter::AddGlyphs(StringView text, int32_t start, int32_t end, Scratch& scratch) const
    {
        bool evasion = _settings.detectEvasion;

        for (int32_t i = start; i < end; i++)
        {
            char16_t c = text[i];

            if (scratch.glyphCount == static_cast<int32_t>(scratch.glyphs.size()))
                scratch.glyphs.resize(scratch.glyphs.size() * 2);

            char16_t drawn = 0;
            int32_t sequence = evasion ? TextNormalizer::Sequence(text, i, drawn) : 0;

            if (sequence > 0 && i + sequence <= end)
            {
                Glyph& glyph = scratch.glyphs[scratch.glyphCount++];
                glyph = Glyph();
                glyph.letter = drawn;
                i += sequence - 1;
                continue;
            }

            if (TextNormalizer::IsInvisible(c) || !TextNormalizer::IsWordChar(c, evasion))
                continue;

            Glyph& glyph = scratch.glyphs[scratch.glyphCount++];
            glyph = Glyph();
            glyph.letter = TextNormalizer::Fold(c);
            glyph.alternates = evasion ? TextNormalizer::Alternates(text, i) : nullptr;
            glyph.filler = evasion && TextNormalizer::IsLeetSymbol(c);
        }
    }
}