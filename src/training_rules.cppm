export module wdym:training_rules;

import std;
import :utf8;

export namespace wdym {
struct CodePointRange {
  char32_t first;
  char32_t last;

  bool operator==(const CodePointRange&) const = default;
};

enum class CharacterMerging : std::uint8_t {
  // Exclusively merge with character ranges in the same class
  WithinClass,
  Never,
  AsPreviousCharacter,
};

struct CharacterClass {
  std::string name;
  std::vector<CodePointRange> codePointRanges;
  CharacterMerging merging = CharacterMerging::WithinClass;

  bool operator==(const CharacterClass&) const = default;
};

inline std::vector<CharacterClass> digitCharacterClasses(CharacterMerging merging) {
  return {{
      .name = "digits",
      .codePointRanges = {{.first = U'0', .last = U'9'}, {.first = U'０', .last = U'９'}},
      .merging = merging,
  }};
}
}  // namespace wdym

namespace wdym {
inline void validateCharacterClasses(std::span<const CharacterClass> characterClasses) {
  for (const CharacterClass& characterClass : characterClasses)
    for (const CodePointRange& codePointRange : characterClass.codePointRanges)
      if (codePointRange.first > codePointRange.last || codePointRange.last > MAX_CODE_POINT)
        throw std::invalid_argument(
            std::format(
                "characterClasses contains {:?}, which has the invalid code point range "
                "U+{:04X}..U+{:04X}",
                characterClass.name,
                static_cast<std::uint32_t>(codePointRange.first),
                static_cast<std::uint32_t>(codePointRange.last)
            )
        );
}

inline std::optional<const CharacterClass&> getCharacterClass(
    std::span<const CharacterClass> characterClasses,
    std::string_view character
) {
  if (!isValidUtf8(character))
    return std::nullopt;

  const char32_t codePoint = getCodePointOfCharacter(character);
  const auto it = std::ranges::find_if(characterClasses, [&](const CharacterClass& characterClass) {
    return std::ranges::any_of(
        characterClass.codePointRanges, [&](const CodePointRange& codePointRange) {
          return codePointRange.first <= codePoint && codePoint <= codePointRange.last;
        }
    );
  });

  if (it == characterClasses.end())
    return std::nullopt;

  return *it;
}

inline bool isSymbolAllowedByCharacterClasses(
    std::string_view symbol,
    std::optional<std::string_view> wordDelimiter,
    std::span<const CharacterClass> characterClasses
) {
  static const CharacterClass UNLISTED_CHARACTER_CLASS{
      .name = "unlisted",
      .codePointRanges = {},
  };

  const CharacterClass* previousCharacterClass = nullptr;

  while (!symbol.empty()) {
    if (wordDelimiter.has_value() && symbol.starts_with(*wordDelimiter)) {
      symbol.remove_prefix(wordDelimiter->size());
      continue;
    }

    const auto character = getNextCharacter(symbol);
    symbol.remove_prefix(character.size());

    const auto characterClassOptional = getCharacterClass(characterClasses, character);
    const CharacterClass& characterClass =
        characterClassOptional.has_value() ? *characterClassOptional : UNLISTED_CHARACTER_CLASS;

    if (characterClass.merging == CharacterMerging::AsPreviousCharacter)
      continue;

    if (characterClass.merging == CharacterMerging::Never ||
        (previousCharacterClass != nullptr && previousCharacterClass != &characterClass))
      return false;

    previousCharacterClass = &characterClass;
  }

  return true;
}
}  // namespace wdym
