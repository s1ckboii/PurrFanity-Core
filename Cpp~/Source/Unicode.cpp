#include "Unicode.h"

namespace PurrFanity
{
    namespace Unicode
    {
        namespace
        {
            bool In(char16_t c, char16_t first, char16_t last)
            {
                return c >= first && c <= last;
            }

            // Runs where each capital is followed by its small letter: Ā ā Ă ă...
            bool CapitalInRun(char16_t c, char16_t first, char16_t last)
            {
                return In(c, first, last) && (c - first) % 2 == 0;
            }

            // How far a capital is from its small letter, 0 when it isn't a capital
            int Distance(char16_t c)
            {
                if (In(c, u'A', u'Z') || (In(c, u'À', u'Þ') && c != u'×') || (In(c, u'Α', u'Ϋ') && c != 0x03A2) || In(c, u'А', u'Я') || In(c, u'Ａ', u'Ｚ'))
                    return 32;

                if (In(c, u'Ѐ', u'Џ'))
                    return 80;

                if (In(c, u'Έ', u'Ί'))
                    return 37;

                if (c == u'Ύ' || c == u'Ώ')
                    return 63;

                if (In(c, u'Ⓐ', u'Ⓩ'))
                    return 26;

                if (CapitalInRun(c, u'Ā', u'į') || CapitalInRun(c, u'Ĳ', u'ķ') || CapitalInRun(c, u'Ĺ', u'ň') || CapitalInRun(c, u'Ŋ', u'ŷ') ||
                    CapitalInRun(c, u'Ź', u'ž') || CapitalInRun(c, u'Ϙ', u'ϯ') || CapitalInRun(c, u'Ѡ', u'ҁ') || CapitalInRun(c, u'Ҋ', u'ҿ') ||
                    CapitalInRun(c, u'Ӂ', u'ӎ') || CapitalInRun(c, u'Ӑ', u'ԯ'))
                    return 1;

                return 0;
            }

            struct Pair
            {
                char16_t capital;
                char16_t small;
            };

            // Capitals whose small letter isn't the usual distance away
            const Pair Pairs[] =
            {
                { u'Ÿ', u'ÿ' }, { u'Ά', u'ά' }, { u'Ό', u'ό' }, { u'Ӏ', u'ӏ' },

                // The capitals of the look-alikes TextNormalizer reads as letters (ƒuck, ɓitch)
                { u'Ƒ', u'ƒ' }, { u'Ƀ', u'ƀ' }, { u'Ɓ', u'ɓ' }, { u'Ƈ', u'ƈ' }, { u'Ɗ', u'ɗ' }, { u'Ǝ', u'ǝ' },
                { u'Ɛ', u'ɛ' }, { u'Ɠ', u'ɠ' }, { u'Ɡ', u'ɡ' }, { u'Ɦ', u'ɦ' }, { u'Ɨ', u'ɨ' }, { u'Ɩ', u'ɩ' },
                { u'Ʝ', u'ʝ' }, { u'Ƙ', u'ƙ' }, { u'Ɱ', u'ɱ' }, { u'Ɲ', u'ɲ' }, { u'Ɵ', u'ɵ' }, { u'Ƥ', u'ƥ' },
                { u'Ʂ', u'ʂ' }, { u'Ƭ', u'ƭ' }, { u'Ʉ', u'ʉ' }, { u'Ʋ', u'ʋ' }, { u'Ƴ', u'ƴ' }
            };

            // The Kelvin, Angstrom and Ohm signs look exactly like K, Å and Ω, so they're written as codes
            const char16_t Kelvin = 0x212A;
            const char16_t Angstrom = 0x212B;
            const char16_t Ohm = 0x2126;

            // Look-alikes that lowercase to a usual letter
            const Pair SecondCapitals[] =
            {
                { Kelvin, u'k' }, { Angstrom, u'å' }, { Ohm, u'ω' }
            };
        }

        bool IsWhiteSpace(char16_t c)
        {
            return In(c, 0x0009, 0x000D) || c == 0x0020 || c == 0x0085 || c == 0x00A0 || c == 0x1680 || In(c, 0x2000, 0x200A) ||
                c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
        }

        // 0-9, also fullwidth
        bool IsDigit(char16_t c)
        {
            return In(c, u'0', u'9') || In(c, u'０', u'９');
        }

        // Combining accents (s̈hit), zero width spaces and joiners, and variation selectors
        bool IsMarkOrFormat(char16_t c)
        {
            return c == 0x00AD || In(c, 0x0300, 0x036F) || In(c, 0x0483, 0x0489) || In(c, 0x1AB0, 0x1AFF) || In(c, 0x1DC0, 0x1DFF) ||
                In(c, 0x200B, 0x200F) || In(c, 0x202A, 0x202E) || In(c, 0x2060, 0x206F) || In(c, 0x20D0, 0x20F0) ||
                In(c, 0xFE00, 0xFE0F) || In(c, 0xFE20, 0xFE2F) || c == 0xFEFF;
        }

        bool IsLetter(char16_t c)
        {
            if (c < 0x0080)
                return In(c, u'A', u'Z') || In(c, u'a', u'z');

            // Latin-1: accented letters, ª, µ and º, but not × and ÷
            if (c < 0x0100)
                return c == u'ª' || c == u'µ' || c == u'º' || (c >= u'À' && c != u'×' && c != u'÷');

            if (IsMarkOrFormat(c) || IsWhiteSpace(c))
                return false;

            // Greek and Cyrillic punctuation and signs
            if (c == u'͵' || c == u';' || c == u'΄' || c == u'΅' || c == u'·' || c == u'϶' || c == u'҂')
                return false;

            // Spacing accents and modifier symbols
            if (In(c, 0x02C2, 0x02C5) || In(c, 0x02D2, 0x02DF) || In(c, 0x02E5, 0x02FF))
                return false;

            if (c == Kelvin || c == Angstrom || c == Ohm)
                return true;

            // Punctuation, symbols, arrows, math, circled letters and box drawing
            if (In(c, 0x2000, 0x2BFF) || In(c, 0x2E00, 0x3040))
                return false;

            // Surrogates and private use
            if (In(c, 0xD800, 0xF8FF))
                return false;

            // Small and fullwidth punctuation, and specials
            if (In(c, 0xFE10, 0xFE6F) || In(c, 0xFF00, 0xFF20) || In(c, 0xFF3B, 0xFF40) || In(c, 0xFF5B, 0xFF65) || c >= 0xFFE0)
                return false;

            // Everything else is a letter of some script
            return true;
        }

        char16_t ToLower(char16_t c)
        {
            for (const Pair& pair : Pairs)
            {
                if (c == pair.capital)
                    return pair.small;
            }

            for (const Pair& pair : SecondCapitals)
            {
                if (c == pair.capital)
                    return pair.small;
            }

            return static_cast<char16_t>(c + Distance(c));
        }

        char16_t ToUpper(char16_t c)
        {
            for (const Pair& pair : Pairs)
            {
                if (c == pair.small)
                    return pair.capital;
            }

            // µ is a Greek μ, ς a σ at the end of a word, ſ an old s
            if (c == u'µ')
                return u'Μ';

            if (c == u'ſ')
                return u'S';

            if (c == u'ς')
                return u'Σ';

            const int Distances[] = { 1, 26, 32, 37, 63, 80 };

            for (int distance : Distances)
            {
                char16_t capital = static_cast<char16_t>(c - distance);

                if (Distance(capital) == distance)
                    return capital;
            }

            return c;
        }

        bool IsUpper(char16_t c)
        {
            return c == u'İ' || (IsLetter(c) && ToLower(c) != c);
        }

        // Also ß, ı and the small capitals used to dodge filters (ꜰᴜᴄᴋ), which have no capital of their own
        bool IsLower(char16_t c)
        {
            if (c == u'ß' || c == u'ı' || c == u'ĸ' || c == u'ŉ' || In(c, u'ᴀ', u'ᴫ'))
                return true;

            return IsLetter(c) && ToUpper(c) != c;
        }
    }
}