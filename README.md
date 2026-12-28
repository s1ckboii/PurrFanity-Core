# PurrFanity Core

The profanity filter and word lists behind PurrFanity, with no game engine in it. If you make a game, install the one for your engine, it brings this along:

| Engine | Repository |
|---|---|
| Unity | [PurrFanity-Unity](https://github.com/s1ckboii/PurrFanity-Unity) |
| Godot | [PurrFanity-Godot](https://github.com/s1ckboii/PurrFanity-Godot) |

This repository is for working on the filter and the word lists themselves. PurrFanity-Unity adds it to a project as the package `dev.purrnet.purrfanity.core`, PurrFanity-Godot downloads it when the addon is turned on.

## Languages

| Language | Code | Regions |
|---|---|---|
| English | `en` | `en-US`, `en-GB`, `en-AU` |
| Hungarian | `hu` | - |
| German | `de` | - |
| Spanish | `es` | `es-ES` |
| Finnish (in progress) | `fi` | - |

## What's in it

| Folder | What it is |
|---|---|
| `Runtime/Engine` | The filter: matching, evasion, languages, the list format and `WordListLoader` |
| `Runtime/Resources/PurrFanity/WordLists` | The built-in word lists, one folder per language and region |
| `Documentation~/WordLists.md` | The list format, regions, several languages and adding a language |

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

Word lists are the easiest way to help: new words, look-alikes that get filtered by mistake, or a whole new language. Try changes in your engine first, as a language folder of your own (see the engine's README, Your own words), then open a pull request against `dev`. The files are described in [WordLists.md](Documentation~/WordLists.md).

## Changelog

What changed in each version is in [CHANGELOG.md](CHANGELOG.md).

## Credits

The people who helped are in [CREDITS.md](CREDITS.md).

## License

MIT, see [LICENSE.md](LICENSE.md).
