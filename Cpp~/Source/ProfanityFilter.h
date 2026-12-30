#pragma once

#include "ProfanityDictionary.h"
#include "ProfanityFilterSettings.h"

#include <optional>

namespace PurrFanity
{
    // Thread safe for checks, as long as nothing changes the dictionary or settings meanwhile
    class ProfanityFilter
    {
    public:
        using ForcedAction = std::optional<ProfanityAction>;

        explicit ProfanityFilter(const ProfanityDictionary& dictionary, ProfanityFilterSettings settings = {});

        const ProfanityDictionary& Dictionary() const { return *_dictionary; }
        ProfanityFilterSettings& Settings() { return _settings; }
        const ProfanityFilterSettings& Settings() const { return _settings; }

        // Language is the sender's, empty when unknown
        bool Contains(StringView text, StringView language = {}) const;
        bool Contains(StringView text, ProfanityCategory& categories, StringView language = {}) const;

        String Filter(StringView text, StringView language = {}) const;

        // False when blocked. Output is reused, so filtering into the same string allocates nothing once it's grown.
        bool TryFilter(StringView text, String& output, ForcedAction forcedAction = {}, StringView language = {}) const;

        // TryFilter, with the matches in a list the caller reuses
        bool TryCheck(StringView text, String& output, std::vector<ProfanityMatch>& matches, ForcedAction forcedAction = {}, StringView language = {}) const;

        ProfanityResult Check(StringView text, ForcedAction forcedAction = {}, StringView language = {}) const;

    private:
        struct Scratch;

        const ProfanityDictionary* _dictionary;
        ProfanityFilterSettings _settings;

        static Scratch& GetScratch();

        bool IsBlocked(const std::vector<ProfanityMatch>& matches, ForcedAction forcedAction, ProfanityCategory& categories) const;
        void AppendFiltered(String& output, StringView text, Scratch& scratch, ForcedAction forcedAction) const;
        void AppendReplacement(String& output, StringView text, Scratch& scratch, const ProfanityMatch& match, ProfanityAction action) const;
        void AppendMask(String& output, StringView text, const ProfanityMatch& match, MaskStyle style) const;

        const ProfanityEntry* Chosen(StringView text, Scratch& scratch, const ProfanityMatch& match) const;
        const std::vector<String>* SillyPool(uint32_t language, Scratch& scratch) const;
        uint32_t UsedLanguage(StringView text, Scratch& scratch, const ProfanityMatch& match) const;

        void FindMatches(StringView text, Scratch& scratch, bool firstOnly, StringView language) const;
        bool IsAllowed(StringView text, const Detail::Token& token, const ProfanityEntry& entry) const;
        uint32_t OtherLanguages(StringView text, const Detail::Token& token, const ProfanityEntry& entry) const;
        void Settle(StringView text, Scratch& scratch, StringView language) const;
        bool Filters(StringView text, Scratch& scratch, int32_t undecided, uint32_t hint) const;
        uint32_t TokenLanguages(StringView text, Scratch& scratch, int32_t index) const;

        void Tokenize(StringView text, Scratch& scratch) const;
        const ProfanityEntry* MatchToken(StringView text, const Detail::Token& token, Scratch& scratch, int32_t& matchStart, int32_t& matchEnd) const;
        const ProfanityEntry* MatchJoined(StringView text, Scratch& scratch, int32_t first, int32_t end) const;
        int32_t MatchSpelled(StringView text, Scratch& scratch, int32_t first, bool hasAllowedPhrases) const;
        int32_t MatchPieces(StringView text, Scratch& scratch, int32_t first, bool hasAllowedPhrases) const;
        bool CanJoin(StringView text, Scratch& scratch, int32_t first, int32_t count, bool hasAllowedPhrases) const;
        bool PiecesAreFragments(StringView text, Scratch& scratch, int32_t first, int32_t count) const;
        const ProfanityEntry* Match(Scratch& scratch, bool whole) const;
        void AddGlyphs(StringView text, int32_t start, int32_t end, Scratch& scratch) const;
    };
}