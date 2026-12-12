module;

#include <darts.h>
// TODO: Delete include statement once Clang builds typescript binding just fine without it
#include <vector>

module wdym;

import std;
import :double_array_trie;

std::vector<std::uint32_t> wdym::buildTrieUnits(
    std::span<const char* const> keys,
    std::span<const std::size_t> keySizes
) {
  if (keys.empty())
    return {};

  Darts::DoubleArray trie;
  trie.build(keys.size(), keys.data(), keySizes.data());

  const auto* trieUnits = static_cast<const std::uint32_t*>(trie.array());
  return std::vector<std::uint32_t>(trieUnits, trieUnits + trie.size());
}
