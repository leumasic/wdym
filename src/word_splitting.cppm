export module wdym:word_splitting;

import std.compat;

export namespace wdym {
enum class WordDelimiterAttachment : uint8_t {
  NextWord,
  PreviousWord,
};

enum class ExtraWordDelimiters : uint8_t {
  Drop,
  KeepWithWord,
  KeepAsOwnWord,
};

struct JoinedDelimiterPlacement {
  WordDelimiterAttachment wordDelimiterAttachment = WordDelimiterAttachment::NextWord;
  ExtraWordDelimiters extraWordDelimiters = ExtraWordDelimiters::KeepAsOwnWord;
  bool addWordDelimiterAtTextEdge = true;

  bool operator==(const JoinedDelimiterPlacement&) const = default;
};

struct LoneDelimiterPlacement {
  bool dropExtraWordDelimiters = false;

  bool operator==(const LoneDelimiterPlacement&) const = default;
};

struct WordSplittingSettings {
  std::string wordDelimiter = " ";
  std::variant<JoinedDelimiterPlacement, LoneDelimiterPlacement> wordDelimiterPlacement = {};

  bool operator==(const WordSplittingSettings&) const = default;
};
}  // namespace wdym

namespace wdym {
struct WordPosition {
  bool isFirstWord = false;
  bool isLastWord = false;

  auto operator<=>(const WordPosition&) const = default;
};

// Really wanted this function (and splitWordSymbols) to return a generator,
// which would be nicer to use at call sites. But generators can't be inlined
// (as opposed to this callback-form function) so there is a performance hit.
// To revisit...
template <std::invocable<std::string_view, WordPosition> OnWord>
void splitWords(std::string_view text, std::string_view delimiter, OnWord&& onWord) {
  if (delimiter.empty()) {
    if (!text.empty())
      onWord(text, WordPosition{.isFirstWord = true, .isLastWord = true});

    return;
  }

  auto words = std::views::split(text, delimiter) |
               std::views::filter([](const auto word) { return !word.empty(); });

  const auto firstIt = words.begin();
  auto it = firstIt;

  while (it != words.end()) {
    const std::string_view word(*it);
    const auto nextIt = std::next(it);

    onWord(word, WordPosition{.isFirstWord = it == firstIt, .isLastWord = nextIt == words.end()});

    it = nextIt;
  }
}
}  // namespace wdym
