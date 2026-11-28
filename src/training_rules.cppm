export module wdym:training_rules;

import std;

export namespace wdym {
struct CodePointRange {
  char32_t first;
  char32_t last;

  bool operator==(const CodePointRange&) const = default;
};

struct CharacterClass {
  std::string name;
  std::vector<CodePointRange> codePointRanges;
  // Exclusively merge with character ranges in the same class
  bool isMergeable = true;
  bool inheritsPreviousCharacterClass = false;

  bool operator==(const CharacterClass&) const = default;
};

inline std::vector<CharacterClass> digitCharacterClasses(bool isMergeable) {
  return {{
      .name = "digits",
      .codePointRanges = {{.first = U'0', .last = U'9'}, {.first = U'０', .last = U'９'}},
      .isMergeable = isMergeable,
  }};
}
}  // namespace wdym
