#include "WordLists.h"
#include "Unicode.h"

namespace PurrFanity
{
    using namespace Detail;

    namespace
    {
        enum class Kind
        {
            Words,
            Common,
            Allowed,
            Silly
        };

        // "a, b ,c" into a string each
        std::vector<String> ReadReplacements(StringView text)
        {
            std::vector<String> replacements;
            size_t from = 0;

            while (from <= text.size())
            {
                size_t to = text.find(u',', from);

                if (to == StringView::npos)
                    to = text.size();

                StringView replacement = Trim(text.substr(from, to - from));

                if (!replacement.empty())
                    replacements.emplace_back(replacement);

                from = to + 1;
            }

            return replacements;
        }

        int32_t Read(StringView text, Kind kind, ProfanityCategory category, ProfanityDictionary& dictionary, StringView language)
        {
            int32_t added = 0;
            size_t position = 0;

            while (position < text.size())
            {
                size_t end = text.find_first_of(u"\n\r", position);

                if (end == StringView::npos)
                    end = text.size();

                StringView line = Trim(text.substr(position, end - position));
                position = end + 1;

                if (line.empty() || line[0] == u'#')
                    continue;

                switch (kind)
                {
                    case Kind::Common:
                        dictionary.AddCommon(line, language);
                        added++;
                        break;
                    case Kind::Allowed:
                        dictionary.Allow(line, language);
                        added++;
                        break;
                    case Kind::Silly:
                        dictionary.AddSilly(line, language);
                        added++;
                        break;
                    default:
                    {
                        std::vector<String> replacements;
                        size_t arrow = line.find(u"=>");

                        if (arrow != StringView::npos)
                        {
                            replacements = ReadReplacements(line.substr(arrow + 2));
                            line = line.substr(0, arrow);
                        }

                        if (dictionary.Add(line, category, language, std::move(replacements)))
                            added++;

                        break;
                    }
                }
            }

            return added;
        }

        const ProfanityCategory Categories[] =
        {
            ProfanityCategory::Mild, ProfanityCategory::Strong, ProfanityCategory::Sexual, ProfanityCategory::Insults,
            ProfanityCategory::Racism, ProfanityCategory::Phobic, ProfanityCategory::Ableism
        };

        const int32_t AllowKind = -1;
        const int32_t CommonKind = -2;
        const int32_t SillyKind = -3;

        // A list file read for one load, parsed once all of them are read
        struct ListFile
        {
            String text;
            String language;

            // Index into Categories, or one of the kinds above
            int32_t kind;
        };

        bool SameIgnoringCase(const String& a, const String& b)
        {
            if (a.size() != b.size())
                return false;

            for (size_t i = 0; i < a.size(); i++)
            {
                if (Unicode::ToUpper(a[i]) != Unicode::ToUpper(b[i]))
                    return false;
            }

            return true;
        }

        class Run
        {
        public:
            Run(const WordListLoader::ReadFile& read, ProfanityCategory categories)
                : _read(read), _categories(categories)
            {
            }

            // False when nothing was found for it
            bool Language(StringView code)
            {
                StringView trimmed = Trim(code);

                if (trimmed.empty())
                    return true;

                String full(trimmed);
                size_t dash = full.find(u'-');
                String language = dash != String::npos && dash > 0 ? full.substr(0, dash) : full;
                bool found = Folder(language);

                if (dash != String::npos && dash > 0)
                    found = Folder(full);
                else
                    Regions(language);

                return found;
            }

            // Every table sized once from the total, then parsed
            void Parse(ProfanityDictionary& dictionary)
            {
                int32_t words = 0;
                int32_t common = 0;
                int32_t allowed = 0;

                for (const ListFile& list : _lists)
                {
                    int32_t length = static_cast<int32_t>(list.text.size());

                    if (list.kind == CommonKind)
                        common += length;
                    else if (list.kind == AllowKind)
                        allowed += length;
                    else if (list.kind != SillyKind)
                        words += length;
                }

                dictionary.Reserve(words, common, allowed);

                for (const ListFile& list : _lists)
                {
                    if (list.kind == CommonKind)
                        WordListParser::ParseCommon(list.text, dictionary, list.language);
                    else if (list.kind == AllowKind)
                        WordListParser::ParseAllowed(list.text, dictionary, list.language);
                    else if (list.kind == SillyKind)
                        WordListParser::ParseSilly(list.text, dictionary, list.language);
                    else
                        WordListParser::Parse(list.text, Categories[list.kind], dictionary, list.language);
                }
            }

        private:
            const WordListLoader::ReadFile& _read;
            ProfanityCategory _categories;
            std::vector<ListFile> _lists;

            // So en-US and en-GB load en once
            std::vector<String> _folders;

            void Regions(const String& language)
            {
                String text;

                if (!_read(language + u"/regions", text))
                    return;

                size_t from = 0;

                while (from <= text.size())
                {
                    size_t to = text.find(u'\n', from);

                    if (to == String::npos)
                        to = text.size();

                    StringView region = Trim(StringView(text).substr(from, to - from));

                    if (!region.empty() && region[0] != u'#')
                        Folder(String(region));

                    from = to + 1;
                }
            }

            bool Folder(const String& name)
            {
                for (const String& folder : _folders)
                {
                    if (SameIgnoringCase(folder, name))
                        return true;
                }

                _folders.push_back(name);

                bool found = false;
                const std::vector<String>& files = WordListLoader::Files();

                for (size_t i = 0; i < files.size(); i++)
                {
                    String text;

                    if (!_read(name + u"/" + files[i], text))
                        continue;

                    found = true;

                    if (Any(_categories & Categories[i]))
                        _lists.push_back({ std::move(text), name, static_cast<int32_t>(i) });
                }

                found |= Add(name, u"allow", AllowKind);
                found |= Add(name, u"common", CommonKind);
                found |= Add(name, u"silly", SillyKind);
                return found;
            }

            bool Add(const String& name, const char16_t* file, int32_t kind)
            {
                String text;

                if (!_read(name + u"/" + file, text))
                    return false;

                _lists.push_back({ std::move(text), name, kind });
                return true;
            }
        };
    }

    namespace WordListParser
    {
        int32_t Parse(StringView text, ProfanityCategory category, ProfanityDictionary& dictionary, StringView language)
        {
            return Read(text, Kind::Words, category, dictionary, language);
        }

        int32_t ParseCommon(StringView text, ProfanityDictionary& dictionary, StringView language)
        {
            return Read(text, Kind::Common, ProfanityCategory::None, dictionary, language);
        }

        int32_t ParseAllowed(StringView text, ProfanityDictionary& dictionary, StringView language)
        {
            return Read(text, Kind::Allowed, ProfanityCategory::None, dictionary, language);
        }

        int32_t ParseSilly(StringView text, ProfanityDictionary& dictionary, StringView language)
        {
            return Read(text, Kind::Silly, ProfanityCategory::None, dictionary, language);
        }
    }

    namespace WordListLoader
    {
        const std::vector<String>& Files()
        {
            static const std::vector<String> files =
            {
                u"mild", u"strong", u"sexual", u"insults", u"racism", u"phobic", u"ableism"
            };

            return files;
        }

        std::vector<String> Load(ProfanityDictionary& dictionary, const std::vector<String>& languages, ProfanityCategory categories, const ReadFile& read)
        {
            Run run(read, categories);
            std::vector<String> missing;

            for (const String& language : languages)
            {
                if (!run.Language(language))
                    missing.emplace_back(Trim(language));
            }

            run.Parse(dictionary);
            return missing;
        }
    }
}