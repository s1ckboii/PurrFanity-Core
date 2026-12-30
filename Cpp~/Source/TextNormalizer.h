#pragma once

#include "Types.h"

namespace PurrFanity
{
    // Word lists and messages go through the same folding, so they always meet in the same form
    namespace TextNormalizer
    {
        bool IsLeetSymbol(char16_t character);

        // Zero width characters and combining marks, skipped inside a word
        bool IsInvisible(char16_t c);

        bool IsWordChar(char16_t c, bool detectEvasion);

        // Letters, and symbols drawn as one (circled f)
        bool IsLetter(char16_t c);

        // How many characters from index read as one: a sequence, one word character, or 0 when it isn't part of a word
        int32_t WordCharLength(StringView text, int32_t index, bool detectEvasion);

        // Length of a look-alike sequence at index, 0 when there's none
        int32_t Sequence(StringView text, int32_t index, char16_t& letter);

        // Lowercase, no accents, look-alikes from other scripts mapped to latin
        char16_t Fold(char16_t character);

        // One reading per character, for phrases
        char16_t Leet(char16_t character);

        // What else a character could be, null when nothing
        const char16_t* Alternates(StringView text, int32_t index);
    }
}