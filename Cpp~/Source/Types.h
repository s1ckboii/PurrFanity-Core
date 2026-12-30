#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace PurrFanity
{
    using String = std::u16string;
    using StringView = std::u16string_view;

    enum class ProfanityCategory : uint32_t
    {
        None = 0,
        Mild = 1u << 0,
        Strong = 1u << 1,
        Sexual = 1u << 2,
        Insults = 1u << 3,
        Racism = 1u << 4,
        Phobic = 1u << 5,
        Ableism = 1u << 6,
        Custom = 1u << 7,
        All = 0xFFFFFFFFu
    };

    inline ProfanityCategory operator|(ProfanityCategory a, ProfanityCategory b)
    {
        return static_cast<ProfanityCategory>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
    }

    inline ProfanityCategory operator&(ProfanityCategory a, ProfanityCategory b)
    {
        return static_cast<ProfanityCategory>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
    }

    inline ProfanityCategory& operator|=(ProfanityCategory& a, ProfanityCategory b)
    {
        a = a | b;
        return a;
    }

    inline bool Any(ProfanityCategory category)
    {
        return category != ProfanityCategory::None;
    }

    enum class ProfanityAction : int32_t
    {
        Mask,
        ReplaceSimilar,
        ReplaceSilly,
        Block
    };

    enum class MaskStyle : int32_t
    {
        // ****
        All,
        // f*ck
        Vowels,
        // f***
        KeepFirst,
        // f**k
        KeepEnds,
        // @#$%
        Symbols
    };

    enum class MatchKind : int32_t
    {
        Exact,
        Prefix,
        Suffix,
        Contains
    };

    // One listed word
    struct ProfanityEntry
    {
        String word;
        ProfanityCategory category = ProfanityCategory::None;
        std::vector<String> replacements;
        MatchKind kind = MatchKind::Exact;

        // Bit of the language the word came from, 0 for lists without one
        uint32_t language = 0;
        String languageCode;

        // Spelled with letters that only some languages use (asz with an accented a)
        bool special = false;

        // The same word listed in another language (idiota, accented in hu, plain in es), in load order
        ProfanityEntry* sibling = nullptr;

        bool AnchoredStart() const { return kind == MatchKind::Exact || kind == MatchKind::Prefix; }
        bool AnchoredEnd() const { return kind == MatchKind::Exact || kind == MatchKind::Suffix; }
    };

    // A filtered word in the text
    struct ProfanityMatch
    {
        int32_t index = 0;
        int32_t length = 0;

        // The word it was read as, -1 when it covers several
        int32_t token = -1;
        const ProfanityEntry* entry = nullptr;

        const String& Word() const { return entry->word; }
        ProfanityCategory Category() const { return entry->category; }

        // The language it was listed in, empty for lists without one
        const String& Language() const { return entry->languageCode; }
    };

    struct ProfanityResult
    {
        String filtered;
        bool blocked = false;
        ProfanityCategory categories = ProfanityCategory::None;
        std::vector<ProfanityMatch> matches;

        bool HasProfanity() const { return !matches.empty(); }
    };
}