export module wdym:word_splitting;

import std.compat;
import :containers;
import :double_array_trie;
import :normalization;
import :tokenizer;
import :utf8;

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
inline void trimWordDelimitersAtTextEdges(
    std::string& text,
    std::vector<size_t>& markupTokenPositions,
    std::string_view delimiter
) {
  const auto isDelimiterAt = [&](size_t position) {
    const auto nextMarkupTokenPosition = std::ranges::upper_bound(markupTokenPositions, position);
    const size_t segmentEnd = nextMarkupTokenPosition == markupTokenPositions.end()
                                  ? text.size()
                                  : *nextMarkupTokenPosition;

    return std::string_view(text).substr(position, segmentEnd - position).starts_with(delimiter);
  };

  size_t textStart = 0;
  size_t textEnd = text.size();

  while (isDelimiterAt(textStart))
    textStart += delimiter.size();

  while (textEnd - textStart >= delimiter.size() && isDelimiterAt(textEnd - delimiter.size()))
    textEnd -= delimiter.size();

  text.erase(textEnd);
  text.erase(0, textStart);

  for (size_t& position : markupTokenPositions)
    position = std::clamp(position, textStart, textEnd) - textStart;
}

inline void addWordDelimiterAtTextEdge(
    std::string& text,
    std::vector<size_t>& markupTokenPositions,
    std::string_view delimiter,
    WordDelimiterAttachment attachment
) {
  if (text.empty())
    return;

  if (attachment == WordDelimiterAttachment::NextWord) {
    text.insert(0, delimiter);

    for (size_t& position : markupTokenPositions)
      if (position > 0)
        position += delimiter.size();
  } else {
    for (size_t& position : markupTokenPositions)
      if (position == text.size())
        position += delimiter.size();

    text.append(delimiter);
  }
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
    const JoinedDelimiterPlacement& placement,
    std::invocable<std::string_view> auto&& onWord
) {
  const auto onWordIfNotEmpty = [&](size_t start, size_t end) {
    if (start < end)
      onWord(segment.substr(start, end - start));
  };

  const bool attachesToNextWord =
      placement.wordDelimiterAttachment == WordDelimiterAttachment::NextWord;
  size_t wordStart = 0;

  for (
      size_t delimiterRunStart = segment.find(delimiter);
      delimiterRunStart != std::string_view::npos;
  ) {
    const size_t delimiterRunEnd = findWordDelimiterRunEnd(segment, delimiterRunStart, delimiter);
    const size_t firstDelimiterEnd = delimiterRunStart + delimiter.size();
    const size_t lastDelimiterStart = delimiterRunEnd - delimiter.size();

    const bool isDelimiterRunAttachedToWord =
        attachesToNextWord ? delimiterRunEnd < segment.size() : wordStart < delimiterRunStart;

    if (!isDelimiterRunAttachedToWord) {
      onWordIfNotEmpty(wordStart, delimiterRunStart);
      onWordIfNotEmpty(
          delimiterRunStart,
          placement.extraWordDelimiters == ExtraWordDelimiters::Drop ? firstDelimiterEnd
                                                                     : delimiterRunEnd
      );
      wordStart = delimiterRunEnd;
    } else {
      if (attachesToNextWord) {
        onWordIfNotEmpty(wordStart, delimiterRunStart);

        switch (placement.extraWordDelimiters) {
          case ExtraWordDelimiters::Drop:
            wordStart = lastDelimiterStart;
            break;
          case ExtraWordDelimiters::KeepWithWord:
            wordStart = delimiterRunStart;
            break;
          case ExtraWordDelimiters::KeepAsOwnWord:
            onWordIfNotEmpty(delimiterRunStart, lastDelimiterStart);
            wordStart = lastDelimiterStart;
            break;
        }
      } else {
        switch (placement.extraWordDelimiters) {
          case ExtraWordDelimiters::Drop:
            onWordIfNotEmpty(wordStart, firstDelimiterEnd);
            break;
          case ExtraWordDelimiters::KeepWithWord:
            onWordIfNotEmpty(wordStart, delimiterRunEnd);
            break;
          case ExtraWordDelimiters::KeepAsOwnWord:
            onWordIfNotEmpty(wordStart, firstDelimiterEnd);
            onWordIfNotEmpty(firstDelimiterEnd, delimiterRunEnd);
            break;
        }

        wordStart = delimiterRunEnd;
      }
    }

    delimiterRunStart = segment.find(delimiter, delimiterRunEnd);
  }

  onWordIfNotEmpty(wordStart, segment.size());
}

void splitAtWordDelimiters(
    std::string_view segment,
    std::string_view delimiter,
    const LoneDelimiterPlacement& placement,
    std::invocable<std::string_view> auto&& onWord
) {
  size_t wordStart = 0;

  for (
      size_t delimiterRunStart = segment.find(delimiter);
      delimiterRunStart != std::string_view::npos;
  ) {
    const size_t delimiterRunEnd = findWordDelimiterRunEnd(segment, delimiterRunStart, delimiter);

    if (wordStart < delimiterRunStart)
      onWord(segment.substr(wordStart, delimiterRunStart - wordStart));

    onWord(segment.substr(
        delimiterRunStart,
        placement.dropExtraWordDelimiters ? delimiter.size() : delimiterRunEnd - delimiterRunStart
    ));

    wordStart = delimiterRunEnd;
    delimiterRunStart = segment.find(delimiter, delimiterRunEnd);
  }

  if (wordStart < segment.size())
    onWord(segment.substr(wordStart));
}

void splitWords(
    std::string text,
    std::vector<size_t> markupTokenPositions,
    std::span<const uint32_t> inlineTokenTrieUnits,
    const WordSplittingSettings& settings,
    std::invocable<std::string_view> auto&& onWord,
    std::invocable<std::string_view> auto&& onInlineToken,
    std::invocable<size_t> auto&& onMarkupToken
) {
  if (const auto* joinedPlacement =
          std::get_if<JoinedDelimiterPlacement>(&settings.wordDelimiterPlacement)) {
    if (joinedPlacement->extraWordDelimiters == ExtraWordDelimiters::Drop)
      trimWordDelimitersAtTextEdges(text, markupTokenPositions, settings.wordDelimiter);

    if (joinedPlacement->addWordDelimiterAtTextEdge)
      addWordDelimiterAtTextEdge(
          text,
          markupTokenPositions,
          settings.wordDelimiter,
          joinedPlacement->wordDelimiterAttachment
      );
  } else if (
      std::get<LoneDelimiterPlacement>(settings.wordDelimiterPlacement).dropExtraWordDelimiters
  ) {
    trimWordDelimitersAtTextEdges(text, markupTokenPositions, settings.wordDelimiter);
  }

  std::visit(
      [&](const auto& placement) {
        const auto splitSegment = [&](std::string_view segment) {
          splitAtWordDelimiters(segment, settings.wordDelimiter, placement, onWord);
        };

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
              std::string_view(text).substr(segmentStart, segmentEnd - segmentStart),
              splitSegment,
              onInlineToken
          );

          if (markupTokenIndex < markupTokenPositions.size())
            onMarkupToken(markupTokenIndex);

          segmentStart = segmentEnd;
        }
      },
      settings.wordDelimiterPlacement
  );
}

void splitWordSymbols(
    std::string_view word,
    std::string_view delimiter,
    std::invocable<std::string_view> auto&& onSymbol
) {
  while (!word.empty()) {
    const auto symbol =
        word.starts_with(delimiter) ? word.substr(0, delimiter.size()) : getNextCharacter(word);
    word.remove_prefix(symbol.size());

    onSymbol(symbol);
  }
}

// TODO: make use of multithreading
inline StringKeyMap<uint64_t> getWordToCount(
    TextStream texts,
    const Normalizer& normalizer,
    std::span<const uint32_t> inlineTokenTrieUnits,
    const WordSplittingSettings& wordSplitting
) {
  StringKeyMap<uint64_t> wordToCount;
  std::string normalizationBuffer;

  for (const auto text : texts) {
    const auto normalizedText = normalizer.normalize(text, normalizationBuffer);

    splitWords(
        std::string(normalizedText),
        {},
        inlineTokenTrieUnits,
        wordSplitting,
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
