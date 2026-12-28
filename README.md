# PurrFanity Core

The profanity filter and word lists behind [PurrFanity](https://github.com/s1ckboii/PurrFanity-Unity), with no game engine in it. The engine layers build on it:

| Engine | Repository |
|---|---|
| Unity | [PurrFanity-Unity](https://github.com/s1ckboii/PurrFanity-Unity) |
| Godot | [PurrFanity-Godot](https://github.com/s1ckboii/PurrFanity-Godot) |

If you make a game, install the one for your engine, it brings this along. This repository is for working on the filter and the word lists themselves.

## What's in it

| Folder | What it is |
|---|---|
| `Runtime/Engine` | The filter: matching, evasion, languages, the list format and `WordListLoader` |
| `Runtime/Resources/PurrFanity/WordLists` | The built-in word lists, one folder per language and region |
| `Documentation~/WordLists.md` | The list format, regions, several languages and adding a language |

It's also a Unity package (`dev.purrnet.purrfanity.core`), which is how PurrFanity-Unity depends on it.

## Using it without an engine layer

```csharp
var dictionary = new ProfanityDictionary();
var languages = new[] { "en-US", "hu" };
WordListLoader.Load(dictionary, languages, ProfanityCategory.All, path => ReadMyFile(path));

var filter = new ProfanityFilter(dictionary, new ProfanityFilterSettings { Action = ProfanityAction.Mask });
string clean = filter.Filter("what the hell");   // "what the ****"
```

`ReadMyFile` gets paths like `en-US/mild` and returns that file's text, or null when there's no such file.

## Contributing

Word lists are the easiest way to help: new words, look-alikes that get filtered by mistake, or a whole new language. See [Documentation~/WordLists.md](Documentation~/WordLists.md), and open a pull request against `dev`.

## Credits

The people who helped are in [CREDITS.md](CREDITS.md).

## License

MIT, see [LICENSE.md](LICENSE.md).
