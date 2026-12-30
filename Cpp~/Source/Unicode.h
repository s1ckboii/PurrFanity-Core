#pragma once

#include <cstdint>

namespace PurrFanity
{
    // What C#'s char.IsLetter, char.ToLowerInvariant and friends answer, for the scripts the filter reads:
    // Latin, Greek, Cyrillic and fullwidth letters exactly, other scripts as letters without case
    namespace Unicode
    {
        bool IsLetter(char16_t c);
        bool IsDigit(char16_t c);
        bool IsWhiteSpace(char16_t c);
        bool IsUpper(char16_t c);
        bool IsLower(char16_t c);

        // Combining accents and zero width characters, which aren't seen as anything on their own
        bool IsMarkOrFormat(char16_t c);

        char16_t ToLower(char16_t c);
        char16_t ToUpper(char16_t c);

        inline bool IsLetterOrDigit(char16_t c)
        {
            return IsLetter(c) || IsDigit(c);
        }
    }
}