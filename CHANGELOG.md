# Changelog

## [0.4.1] - 2026-12-28

### Changed
- Members of internal classes are marked `internal` too. Nothing public changed.

## [0.4.0] - 2026-12-28

### Added
- First release of PurrFanity Core: the filter engine and the built-in word lists, moved out of the Unity package so every engine uses the same ones. Its version numbers follow PurrFanity's.
- `WordListLoader`: loads a profile's languages (a language with its regions, `regions.txt`, every table sized once) from files an engine hands it.
