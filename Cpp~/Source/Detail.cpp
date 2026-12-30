#include "Detail.h"
#include "TextNormalizer.h"

#include <algorithm>

namespace PurrFanity
{
    namespace Detail
    {
        namespace
        {
            uint32_t Hash(StringView word)
            {
                uint32_t hash = 2166136261u; // FNV-1a again

                for (size_t i = 0; i < word.size(); i++)
                    hash = (hash ^ TextNormalizer::Fold(word[i])) * 16777619u;

                return hash;
            }

            int32_t NextPowerOfTwo(int32_t value)
            {
                int32_t power = 1;

                while (power < value)
                    power <<= 1;

                return power;
            }
        }

        void FoldedWords::Reserve(int32_t words, int32_t characters)
        {
            if (words > static_cast<int32_t>(_hashes.size()))
            {
                size_t size = std::max<size_t>(words, _hashes.size() * 2);
                _hashes.resize(size);
                _starts.resize(size);
                _lengths.resize(size);
                _languages.resize(size);
            }

            if (characters > static_cast<int32_t>(_pool.capacity()))
                _pool.reserve(std::max<size_t>(characters, _pool.capacity() * 2));

            if (words * 2 > static_cast<int32_t>(_slots.size()))
                Rehash(NextPowerOfTwo(std::max(64, words * 2)));
        }

        void FoldedWords::Add(StringView word, uint32_t languages)
        {
            if (word.empty())
                return;

            uint32_t hash = Hash(word);
            int32_t slot = FindSlot(hash, word);

            if (slot >= 0 && _slots[slot] != 0)
            {
                _languages[_slots[slot] - 1] |= languages;
                return;
            }

            int32_t length = static_cast<int32_t>(word.size());
            Reserve(_count + 1, static_cast<int32_t>(_pool.size()) + length);
            slot = FindSlot(hash, word);

            _hashes[_count] = hash;
            _starts[_count] = static_cast<int32_t>(_pool.size());
            _lengths[_count] = length;
            _languages[_count] = languages;

            for (int32_t i = 0; i < length; i++)
                _pool.push_back(TextNormalizer::Fold(word[i]));

            _count++;
            _slots[slot] = _count;
        }

        uint32_t FoldedWords::Find(StringView word) const
        {
            if (_count == 0 || word.empty())
                return 0;

            int32_t slot = FindSlot(Hash(word), word);
            return slot >= 0 && _slots[slot] != 0 ? _languages[_slots[slot] - 1] : 0;
        }

        void FoldedWords::Clear()
        {
            std::fill(_slots.begin(), _slots.end(), 0);
            _pool.clear();
            _count = 0;
        }

        // The word's slot, or the free one it would go in, -1 with no table yet
        int32_t FoldedWords::FindSlot(uint32_t hash, StringView word) const
        {
            if (_slots.empty())
                return -1;

            int32_t mask = static_cast<int32_t>(_slots.size()) - 1;
            int32_t slot = static_cast<int32_t>(hash & static_cast<uint32_t>(mask));

            while (_slots[slot] != 0)
            {
                int32_t index = _slots[slot] - 1;

                if (_hashes[index] == hash && SameWord(index, word))
                    return slot;

                slot = (slot + 1) & mask;
            }

            return slot;
        }

        void FoldedWords::Rehash(int32_t size)
        {
            _slots.assign(size, 0);
            int32_t mask = size - 1;

            for (int32_t index = 0; index < _count; index++)
            {
                int32_t slot = static_cast<int32_t>(_hashes[index] & static_cast<uint32_t>(mask));

                while (_slots[slot] != 0)
                    slot = (slot + 1) & mask;

                _slots[slot] = index + 1;
            }
        }

        bool FoldedWords::SameWord(int32_t index, StringView word) const
        {
            if (_lengths[index] != static_cast<int32_t>(word.size()))
                return false;

            int32_t at = _starts[index];

            for (int32_t i = 0; i < _lengths[index]; i++)
            {
                if (_pool[at + i] != TextNormalizer::Fold(word[i]))
                    return false;
            }

            return true;
        }

        Trie::Trie()
        {
            Reserve(64);
            Clear();
        }

        int32_t Trie::Child(int32_t node, char16_t letter) const
        {
            for (int32_t child = firstChild[node]; child != None; child = nextSibling[child])
            {
                if (letters[child] == letter)
                    return child;
            }

            return None;
        }

        int32_t Trie::GetOrAdd(int32_t node, char16_t letter)
        {
            int32_t child = Child(node, letter);

            if (child != None)
                return child;

            child = Count();
            letters.push_back(letter);
            firstChild.push_back(None);
            firstEntry.push_back(None);
            nextSibling.push_back(firstChild[node]);
            firstChild[node] = child;
            return child;
        }

        void Trie::Reserve(int32_t nodes)
        {
            letters.reserve(nodes);
            firstChild.reserve(nodes);
            nextSibling.reserve(nodes);
            firstEntry.reserve(nodes);
        }

        void Trie::Clear()
        {
            letters.assign(1, 0);
            firstChild.assign(1, None);
            nextSibling.assign(1, None);
            firstEntry.assign(1, None);
        }
    }
}