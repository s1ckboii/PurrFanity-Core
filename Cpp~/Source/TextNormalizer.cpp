#include "TextNormalizer.h"
#include "Unicode.h"

namespace PurrFanity
{
    namespace TextNormalizer
    {
        namespace
        {
            // U+00C0..U+00FF, '.' means no base letter
            const char16_t* Latin1 =
                u"aaaaaaaceeeeiiiidnooooo.ouuuuy.s"
                u"aaaaaaaceeeeiiiidnooooo.ouuuuy.y";

            // U+0100..U+017F
            const char16_t* LatinExtendedA =
                u"aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkkllllllllll"
                u"nnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";

            // Several characters drawn as one letter: f|_|ck, |\|, c()ck. Longest first.
            const char16_t* Sequences[] =
            {
                u"\\/\\/", u"/\\/\\", u"|\\/|", u"|\\|", u"|_|", u"|-|", u"/\\", u"\\/", u"|<", u"|)", u"|3", u"()"
            };

            const char16_t* SequenceLetters = u"wmmnuhavkdbo";

            const int32_t SequenceCount = 12;

            int32_t Length(const char16_t* text)
            {
                int32_t length = 0;

                while (text[length] != 0)
                    length++;

                return length;
            }

            char16_t Unconfuse(char16_t character)
            {
                switch (character)
                {
                    // Cyrillic
                    case u'а': return u'a';
                    case u'в': return u'b';
                    case u'е': case u'ё': return u'e';
                    case u'к': return u'k';
                    case u'м': return u'm';
                    case u'н': return u'h';
                    case u'о': return u'o';
                    case u'п': return u'n';
                    case u'р': return u'p';
                    case u'с': return u'c';
                    case u'т': return u't';
                    case u'у': return u'y';
                    case u'х': return u'x';
                    case u'ь': return u'b';
                    case u'і': case u'ї': return u'i';
                    case u'ј': return u'j';
                    case u'ѕ': return u's';
                    case u'һ': return u'h';
                    case u'ԁ': return u'd';
                    case u'ӏ': return u'l';
                    case u'ԛ': return u'q';
                    case u'ѵ': return u'v';
                    case u'ш': return u'w';
                    // Greek
                    case u'α': return u'a';
                    case u'β': return u'b';
                    case u'γ': return u'y';
                    case u'ε': return u'e';
                    case u'η': return u'n';
                    case u'ι': return u'i';
                    case u'κ': return u'k';
                    case u'μ': return u'u';
                    case u'ν': return u'v';
                    case u'ο': case u'σ': case u'θ': return u'o';
                    case u'ρ': return u'p';
                    case u'ς': return u's';
                    case u'τ': return u't';
                    case u'υ': return u'u';
                    case u'χ': return u'x';
                    case u'ω': return u'w';
                    // Latin look-alikes: ƒuck, µ
                    case u'ƒ': return u'f';
                    case u'µ': return u'u';
                    case u'ƀ': case u'ɓ': return u'b';
                    case u'ƈ': return u'c';
                    case u'ɗ': return u'd';
                    case u'ǝ': case u'ɛ': return u'e';
                    case u'ɠ': case u'ɡ': return u'g';
                    case u'ɦ': return u'h';
                    case u'ɨ': case u'ɩ': return u'i';
                    case u'ʝ': return u'j';
                    case u'ƙ': return u'k';
                    case u'ɭ': return u'l';
                    case u'ɱ': return u'm';
                    case u'ɲ': return u'n';
                    case u'ɵ': return u'o';
                    case u'ƥ': return u'p';
                    case u'ʂ': return u's';
                    case u'ƭ': return u't';
                    case u'ʉ': return u'u';
                    case u'ʋ': return u'v';
                    case u'ƴ': return u'y';
                    case u'ʐ': return u'z';
                    // Small caps: ꜰᴜᴄᴋ
                    case u'ᴀ': return u'a';
                    case u'ʙ': return u'b';
                    case u'ᴄ': return u'c';
                    case u'ᴅ': return u'd';
                    case u'ᴇ': return u'e';
                    case u'ꜰ': return u'f';
                    case u'ɢ': return u'g';
                    case u'ʜ': return u'h';
                    case u'ɪ': return u'i';
                    case u'ᴊ': return u'j';
                    case u'ᴋ': return u'k';
                    case u'ʟ': return u'l';
                    case u'ᴍ': return u'm';
                    case u'ɴ': return u'n';
                    case u'ᴏ': return u'o';
                    case u'ᴘ': return u'p';
                    case u'ʀ': return u'r';
                    case u'ꜱ': return u's';
                    case u'ᴛ': return u't';
                    case u'ᴜ': return u'u';
                    case u'ᴠ': return u'v';
                    case u'ᴡ': return u'w';
                    case u'ʏ': return u'y';
                    case u'ᴢ': return u'z';
                    default: return character;
                }
            }

            const char16_t* Alternates(char16_t character)
            {
                switch (character)
                {
                    case u'0': return u"o";
                    case u'1': return u"il";
                    case u'2': return u"z";
                    case u'3': return u"e";
                    case u'4': return u"a";
                    case u'5': return u"s";
                    case u'6': return u"gb";
                    case u'7': return u"t";
                    case u'8': return u"b";
                    case u'9': return u"g";
                    case u'@': return u"a";
                    case u'$': return u"s";
                    case u'!': return u"il";
                    case u'|': return u"il";
                    case u'+': return u"t";
                    case u'€': return u"e";
                    case u'¢': return u"c";
                    case u'£': return u"l";
                    case u'¡': return u"i";
                    case u'§': return u"s";
                    case u'©': return u"c";
                    case u'®': return u"r";
                    case u'¥': return u"y";
                    case u'(': case u'<': case u'[': case u'{': return u"c";
                    case u'l': return u"i";
                    case u'v': case u'V': return u"u";
                    case u'q': case u'Q': return u"g";
                    case u'z': case u'Z': return u"s";
                    case u'k': case u'K': return u"c";
                    default: return nullptr;
                }
            }

            bool NextToLowercase(StringView text, int32_t index)
            {
                for (int32_t i = index - 1; i <= index + 1; i += 2)
                {
                    if (i >= 0 && i < static_cast<int32_t>(text.size()) && Unicode::IsLower(text[i]))
                        return true;
                }

                return false;
            }
        }

        bool IsLeetSymbol(char16_t character)
        {
            switch (character)
            {
                case u'@': case u'$': case u'!': case u'|': case u'+': case u'€': case u'¢': case u'£': case u'¡':
                case u'§': case u'©': case u'®': case u'¥': case u'(': case u'<': case u'[': case u'{':
                    return true;
                default:
                    return false;
            }
        }

        bool IsInvisible(char16_t c)
        {
            if (c < 0x0300)
                return false;

            return Unicode::IsMarkOrFormat(c);
        }

        bool IsWordChar(char16_t c, bool detectEvasion)
        {
            return IsLetter(c) || Unicode::IsDigit(c) || (detectEvasion && IsLeetSymbol(c)) || IsInvisible(c);
        }

        bool IsLetter(char16_t c)
        {
            return Unicode::IsLetter(c) || (c >= u'Ⓐ' && c <= u'ⓩ') || (c >= u'⒜' && c <= u'⒵');
        }

        int32_t WordCharLength(StringView text, int32_t index, bool detectEvasion)
        {
            if (detectEvasion)
            {
                char16_t letter;
                int32_t length = Sequence(text, index, letter);

                if (length > 0)
                    return length;
            }

            return IsWordChar(text[index], detectEvasion) ? 1 : 0;
        }

        int32_t Sequence(StringView text, int32_t index, char16_t& letter)
        {
            letter = 0;
            char16_t first = text[index];

            if (first != u'|' && first != u'/' && first != u'\\' && first != u'(')
                return 0;

            for (int32_t s = 0; s < SequenceCount; s++)
            {
                const char16_t* sequence = Sequences[s];
                int32_t length = Length(sequence);

                if (index + length > static_cast<int32_t>(text.size()))
                    continue;

                bool same = true;

                for (int32_t i = 0; i < length && same; i++)
                    same = text[index + i] == sequence[i];

                if (!same)
                    continue;

                letter = SequenceLetters[s];
                return length;
            }

            return 0;
        }

        char16_t Fold(char16_t character)
        {
            if (character < 128)
            {
                if (character >= u'A' && character <= u'Z')
                    return static_cast<char16_t>(character + 32);

                return character;
            }

            if (character >= u'À' && character <= u'ÿ')
            {
                char16_t mapped = Latin1[character - u'À'];
                return mapped == u'.' ? Unicode::ToLower(character) : mapped;
            }

            if (character >= u'Ā' && character <= u'ſ')
            {
                char16_t mapped = LatinExtendedA[character - u'Ā'];
                return mapped == u'.' ? Unicode::ToLower(character) : mapped;
            }

            if (character >= u'Ａ' && character <= u'Ｚ')
                return static_cast<char16_t>(character - u'Ａ' + u'a');

            if (character >= u'ａ' && character <= u'ｚ')
                return static_cast<char16_t>(character - u'ａ' + u'a');

            if (character >= u'０' && character <= u'９')
                return static_cast<char16_t>(character - u'０' + u'0');

            // Circled and bracketed letters: ⓕⓤⓒⓚ, Ⓕ, ⒡
            if (character >= u'Ⓐ' && character <= u'Ⓩ')
                return static_cast<char16_t>(character - u'Ⓐ' + u'a');

            if (character >= u'ⓐ' && character <= u'ⓩ')
                return static_cast<char16_t>(character - u'ⓐ' + u'a');

            if (character >= u'⒜' && character <= u'⒵')
                return static_cast<char16_t>(character - u'⒜' + u'a');

            return Unconfuse(Unicode::ToLower(character));
        }

        char16_t Leet(char16_t character)
        {
            if (Unicode::IsLetter(character))
                return character;

            const char16_t* readings = Alternates(character);
            return readings != nullptr ? readings[0] : character;
        }

        const char16_t* Alternates(StringView text, int32_t index)
        {
            char16_t character = text[index];

            // In caps an I is just an I (MIST, BLIND)
            if (character == u'I')
                return NextToLowercase(text, index) ? u"l" : nullptr;

            return Alternates(character);
        }
    }
}