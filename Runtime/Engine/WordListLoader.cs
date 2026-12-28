using System;
using System.Collections.Generic;

namespace PurrFanity
{
    /// <summary>
    /// Loads the built-in lists of some languages. read gets paths like "en-GB/mild" and returns the file's text, or null when it isn't there.
    /// </summary>
    public static class WordListLoader
    {
        private static readonly ProfanityCategory[] _categories =
        {
            ProfanityCategory.Mild, ProfanityCategory.Strong, ProfanityCategory.Sexual, ProfanityCategory.Insults,
            ProfanityCategory.Racism, ProfanityCategory.Phobic, ProfanityCategory.Ableism
        };

        private static readonly string[] _files =
        {
            "mild", "strong", "sexual", "insults", "racism", "phobic", "ableism"
        };

        private const string AllowFile = "allow";
        private const string CommonFile = "common";
        private const string SillyFile = "silly";
        private const string RegionsFile = "regions";

        private const int AllowKind = -1;
        private const int CommonKind = -2;
        private const int SillyKind = -3;

        /// <summary>
        /// Every category file a language can have, for engines that pack the lists ahead of time.
        /// </summary>
        public static IReadOnlyList<string> Files => _files;

        /// <summary>
        /// Loads the languages into dictionary and returns the codes that had no lists.
        /// </summary>
        public static List<string> Load(ProfanityDictionary dictionary, IReadOnlyList<string> languages, ProfanityCategory categories, Func<string, string> read)
        {
            if (dictionary == null)
                throw new ArgumentNullException(nameof(dictionary));

            if (read == null)
                throw new ArgumentNullException(nameof(read));

            var run = new Run(read, categories);
            var missing = new List<string>();

            for (var i = 0; i < (languages?.Count ?? 0); i++)
            {
                if (!run.Language(languages[i]))
                    missing.Add(languages[i].Trim());
            }

            run.Parse(dictionary);
            return missing;
        }

        // A list file read for one load, parsed once all of them are read
        private struct ListFile
        {
            public string text;
            public string language;

            // Index into _categories, or one of the kinds above
            public int kind;
        }

        private sealed class Run
        {
            private readonly Func<string, string> _read;
            private readonly ProfanityCategory _categories;
            private readonly List<ListFile> _lists = new List<ListFile>(32);

            // So en-US and en-GB load en once
            private readonly HashSet<string> _folders = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

            public Run(Func<string, string> read, ProfanityCategory categories)
            {
                _read = read;
                _categories = categories;
            }

            // en-GB loads en and en-GB, plain en loads en and every region in its regions.txt
            public bool Language(string code)
            {
                if (string.IsNullOrWhiteSpace(code))
                    return true;

                code = code.Trim();
                int dash = code.IndexOf('-');
                var language = dash > 0 ? code.Substring(0, dash) : code;
                bool found = Folder(language);

                if (dash > 0)
                    found = Folder(code);
                else
                    Regions(language);

                return found;
            }

            private void Regions(string language)
            {
                var text = _read($"{language}/{RegionsFile}");

                if (text == null)
                    return;

                var lines = text.Split('\n');

                for (var i = 0; i < lines.Length; i++)
                {
                    var region = lines[i].Trim();

                    if (region.Length > 0 && region[0] != '#')
                        Folder(region);
                }
            }

            // False when the folder has no lists
            private bool Folder(string name)
            {
                if (!_folders.Add(name))
                    return true;

                bool found = false;

                for (var i = 0; i < _files.Length; i++)
                {
                    var text = _read($"{name}/{_files[i]}");

                    if (text == null)
                        continue;

                    found = true;

                    if ((_categories & WordListLoader._categories[i]) != 0)
                        _lists.Add(new ListFile { text = text, language = name, kind = i });
                }

                found |= Add(name, AllowFile, AllowKind);
                found |= Add(name, CommonFile, CommonKind);
                found |= Add(name, SillyFile, SillyKind);
                return found;
            }

            private bool Add(string name, string file, int kind)
            {
                var text = _read($"{name}/{file}");

                if (text == null)
                    return false;

                _lists.Add(new ListFile { text = text, language = name, kind = kind });
                return true;
            }

            // Every table sized once from the total, then parsed
            public void Parse(ProfanityDictionary dictionary)
            {
                int words = 0;
                int common = 0;
                int allowed = 0;

                for (var i = 0; i < _lists.Count; i++)
                {
                    var list = _lists[i];

                    if (list.kind == CommonKind)
                        common += list.text.Length;
                    else if (list.kind == AllowKind)
                        allowed += list.text.Length;
                    else if (list.kind != SillyKind)
                        words += list.text.Length;
                }

                dictionary.Reserve(words, common, allowed);

                for (var i = 0; i < _lists.Count; i++)
                {
                    var list = _lists[i];

                    if (list.kind == CommonKind)
                        WordListParser.ParseCommon(list.text, dictionary, list.language);
                    else if (list.kind == AllowKind)
                        WordListParser.ParseAllowed(list.text, dictionary, list.language);
                    else if (list.kind == SillyKind)
                        WordListParser.ParseSilly(list.text, dictionary, list.language);
                    else
                        WordListParser.Parse(list.text, WordListLoader._categories[list.kind], dictionary, list.language);
                }
            }
        }
    }
}
