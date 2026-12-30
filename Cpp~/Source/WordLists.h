#pragma once

#include "ProfanityDictionary.h"

#include <functional>

namespace PurrFanity
{
    // One word per line, # for comments, "word => replacement, other" for similar words
    namespace WordListParser
    {
        int32_t Parse(StringView text, ProfanityCategory category, ProfanityDictionary& dictionary, StringView language = {});
        int32_t ParseCommon(StringView text, ProfanityDictionary& dictionary, StringView language = {});
        int32_t ParseAllowed(StringView text, ProfanityDictionary& dictionary, StringView language = {});
        int32_t ParseSilly(StringView text, ProfanityDictionary& dictionary, StringView language);
    }

    namespace WordListLoader
    {
        // Gets "en/mild" and the like, false when there's no such file
        using ReadFile = std::function<bool(const String& path, String& text)>;

        // mild, strong, sexual, insults, racism, phobic, ableism
        const std::vector<String>& Files();

        // en-GB loads en and en-GB, plain en loads en and every region in its regions.txt.
        // Returns the languages that had no lists.
        std::vector<String> Load(ProfanityDictionary& dictionary, const std::vector<String>& languages, ProfanityCategory categories, const ReadFile& read);
    }
}