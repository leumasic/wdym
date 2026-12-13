export module wdym:word_splitting;

import std.compat;
import :containers;
import :double_array_trie;
import :normalization;
import :tokenizer;
import :utf8;

export namespace wdym {
enum class WordDelimiterPlacement : uint8_t {
  Joined,
  Lone,
};

struct DelimiterSplitting {
  std::string wordDelimiter = " ";
  WordDelimiterPlacement wordDelimiterPlacement = WordDelimiterPlacement::Joined;

  bool operator==(const DelimiterSplitting&) const = default;
};

struct PatternSplitting {
  std::vector<std::string> wordPatterns;

  bool operator==(const PatternSplitting&) const = default;
};

struct NoSplitting {
  bool operator==(const NoSplitting&) const = default;
};

using WordSplitting = std::variant<DelimiterSplitting, PatternSplitting, NoSplitting>;

enum class SymbolUnit : uint8_t {
  Character,
  Byte,
};
}  // namespace wdym

namespace wdym {
struct PatternMatch {
  size_t start;
  size_t end;
};

class WordPattern {
 public:
  explicit WordPattern(const std::string& pattern);

  std::optional<PatternMatch> getNextMatch(std::string_view text, size_t searchStart) const;

 private:
  struct CompiledPattern;

  std::shared_ptr<const CompiledPattern> compiledPattern_;
};

inline std::vector<WordPattern> buildWordPatterns(const WordSplitting& wordSplitting) {
  std::vector<WordPattern> wordPatterns;
  if (const auto* patternSplitting = std::get_if<PatternSplitting>(&wordSplitting))
    for (const std::string& wordPattern : patternSplitting->wordPatterns)
      wordPatterns.emplace_back(wordPattern);

  return wordPatterns;
}

inline std::optional<std::string_view> getWordDelimiter(const WordSplitting& wordSplitting) {
  if (const auto* delimiterSplitting = std::get_if<DelimiterSplitting>(&wordSplitting))
    return delimiterSplitting->wordDelimiter;

  return std::nullopt;
}

inline void addTextPrefix(
    std::string& text,
    std::vector<size_t>& markupTokenPositions,
    std::string_view textPrefix
) {
  if (text.empty() || textPrefix.empty())
    return;

  text.insert(0, textPrefix);

  for (size_t& position : markupTokenPositions)
    if (position > 0)
      position += textPrefix.size();
}

inline size_t findWordDelimiterRunEnd(
    std::string_view segment,
    size_t delimiterRunStart,
    std::string_view delimiter
) {
  size_t delimiterRunEnd = delimiterRunStart + delimiter.size();
  while (segment.substr(delimiterRunEnd).starts_with(delimiter))
    delimiterRunEnd += delimiter.size();

  return delimiterRunEnd;
}

void splitAtWordDelimiters(
    std::string_view segment,
    std::string_view delimiter,
    WordDelimiterPlacement placement,
    std::invocable<std::string_view> auto&& onWord
) {
  const auto onWordIfNotEmpty = [&](size_t start, size_t end) {
    if (start < end)
      onWord(segment.substr(start, end - start));
  };

  size_t wordStart = 0;

  for (
      size_t delimiterRunStart = segment.find(delimiter);
      delimiterRunStart != std::string_view::npos;
  ) {
    onWordIfNotEmpty(wordStart, delimiterRunStart);

    const size_t delimiterRunEnd = findWordDelimiterRunEnd(segment, delimiterRunStart, delimiter);

    if (placement == WordDelimiterPlacement::Joined && delimiterRunEnd < segment.size()) {
      const size_t lastDelimiterStart = delimiterRunEnd - delimiter.size();
      onWordIfNotEmpty(delimiterRunStart, lastDelimiterStart);
      wordStart = lastDelimiterStart;
    } else {
      onWordIfNotEmpty(delimiterRunStart, delimiterRunEnd);
      wordStart = delimiterRunEnd;
    }

    delimiterRunStart = segment.find(delimiter, delimiterRunEnd);
  }

  onWordIfNotEmpty(wordStart, segment.size());
}

inline size_t getBytePairIndex(char leftByte, char rightByte) {
  return (static_cast<size_t>(static_cast<uint8_t>(leftByte)) << 8) |
         static_cast<uint8_t>(rightByte);
}

inline std::bitset<256 * 256> buildSpannedBytePairs(const StringKeySet& symbols) {
  std::bitset<256 * 256> spannedBytePairs;
  for (const std::string_view symbol : symbols.values())
    for (size_t position = 1; position < symbol.size(); ++position)
      spannedBytePairs.set(getBytePairIndex(symbol[position - 1], symbol[position]));

  return spannedBytePairs;
}

void splitAtUnspannedBytePairs(
    std::string_view word,
    const std::bitset<256 * 256>& spannedBytePairs,
    std::invocable<std::string_view> auto&& onWordPart
) {
  size_t wordPartStart = 0;

  for (size_t position = 1; position < word.size(); ++position)
    if (!isUtf8ContinuationByte(word[position]) &&
        !spannedBytePairs.test(getBytePairIndex(word[position - 1], word[position]))) {
      onWordPart(word.substr(wordPartStart, position - wordPartStart));
      wordPartStart = position;
    }

  onWordPart(word.substr(wordPartStart));
}

void splitAtPatternMatches(
    std::span<const WordPattern> wordPatterns,
    std::string_view segment,
    std::invocable<std::string_view> auto&& onWord
) {
  if (wordPatterns.empty()) {
    if (!segment.empty())
      onWord(segment);

    return;
  }

  const auto splitPiece = [&](std::string_view piece) {
    splitAtPatternMatches(wordPatterns.subspan(1), piece, onWord);
  };

  size_t pieceStart = 0;

  while (const auto match = wordPatterns.front().getNextMatch(segment, pieceStart)) {
    if (match->start > pieceStart)
      splitPiece(segment.substr(pieceStart, match->start - pieceStart));

    splitPiece(segment.substr(match->start, match->end - match->start));
    pieceStart = match->end;
  }

  if (pieceStart < segment.size())
    splitPiece(segment.substr(pieceStart));
}

void splitSegments(
    std::string_view text,
    std::span<const size_t> markupTokenPositions,
    std::span<const uint32_t> inlineTokenTrieUnits,
    std::invocable<std::string_view> auto&& onSegment,
    std::invocable<std::string_view> auto&& onInlineToken,
    std::invocable<size_t> auto&& onMarkupToken
) {
  size_t segmentStart = 0;

  for (
      size_t markupTokenIndex = 0; markupTokenIndex <= markupTokenPositions.size();
      ++markupTokenIndex
  ) {
    const size_t segmentEnd = markupTokenIndex < markupTokenPositions.size()
                                  ? markupTokenPositions[markupTokenIndex]
                                  : text.size();

    splitAtLongestPrefixMatches(
        inlineTokenTrieUnits,
        text.substr(segmentStart, segmentEnd - segmentStart),
        onSegment,
        onInlineToken
    );

    if (markupTokenIndex < markupTokenPositions.size())
      onMarkupToken(markupTokenIndex);

    segmentStart = segmentEnd;
  }
}

void splitWords(
    std::string text,
    std::vector<size_t> markupTokenPositions,
    std::span<const uint32_t> inlineTokenTrieUnits,
    std::string_view textPrefix,
    const WordSplitting& wordSplitting,
    std::span<const WordPattern> wordPatterns,
    std::invocable<std::string_view> auto&& onWord,
    std::invocable<std::string_view> auto&& onInlineToken,
    std::invocable<size_t> auto&& onMarkupToken
) {
  addTextPrefix(text, markupTokenPositions, textPrefix);

  splitSegments(
      text,
      markupTokenPositions,
      inlineTokenTrieUnits,
      [&](std::string_view segment) {
        if (const auto* delimiterSplitting = std::get_if<DelimiterSplitting>(&wordSplitting))
          splitAtWordDelimiters(
              segment,
              delimiterSplitting->wordDelimiter,
              delimiterSplitting->wordDelimiterPlacement,
              onWord
          );
        else if (std::holds_alternative<PatternSplitting>(wordSplitting))
          splitAtPatternMatches(wordPatterns, segment, onWord);
        else if (!segment.empty())
          onWord(segment);
      },
      onInlineToken,
      onMarkupToken
  );
}

void splitWordSymbols(
    std::string_view word,
    SymbolUnit symbolUnit,
    std::optional<std::string_view> wordDelimiter,
    std::invocable<std::string_view> auto&& onSymbol
) {
  if (symbolUnit == SymbolUnit::Byte) {
    for (size_t position = 0; position < word.size(); ++position)
      onSymbol(word.substr(position, 1));

    return;
  }

  while (!word.empty()) {
    const auto symbol = wordDelimiter.has_value() && word.starts_with(*wordDelimiter)
                            ? word.substr(0, wordDelimiter->size())
                            : getNextCharacter(word);
    word.remove_prefix(symbol.size());

    onSymbol(symbol);
  }
}

// TODO: make use of multithreading
inline StringKeyMap<uint64_t> getWordToCount(
    TextStream texts,
    const Normalizer& normalizer,
    std::span<const uint32_t> inlineTokenTrieUnits,
    std::string_view textPrefix,
    const WordSplitting& wordSplitting,
    std::span<const WordPattern> wordPatterns
) {
  StringKeyMap<uint64_t> wordToCount;
  std::string normalizationBuffer;

  for (const auto text : texts) {
    const auto normalizedText = normalizer.normalize(text, normalizationBuffer);

    splitWords(
        std::string(normalizedText),
        {},
        inlineTokenTrieUnits,
        textPrefix,
        wordSplitting,
        wordPatterns,
        [&](std::string_view word) {
          if (auto it = wordToCount.find(word); it != wordToCount.end())
            ++it->second;
          else
            wordToCount.emplace(word, 1);
        },
        [](std::string_view) {},
        [](size_t) {}
    );
  }

  return wordToCount;
}
}  // namespace wdym
