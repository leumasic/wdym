module;

#include <ankerl/unordered_dense.h>
#include <nlohmann/json.hpp>

module wdym;

import std.compat;
import :containers;
import :normalization;
import :pieces;
import :utf8;
import :word_splitting;

using wdym::BytePairEncoding;
using wdym::ImportedBytePairEncoding;
using JsonValue = nlohmann::json;
using wdym::StringKeyMap;

namespace {
// https://github.com/huggingface/tokenizers/blob/v0.23.1/tokenizers/src/pre_tokenizers/byte_level.rs#L44
constexpr std::string_view GPT2_WORD_PATTERN =
    R"('s|'t|'re|'ve|'m|'ll|'d| ?\p{L}+| ?\p{N}+| ?[^\s\p{L}\p{N}]+|\s+(?!\S)|\s+)";

// GPT-2 writes bytes as characters: some as themselves, the rest from U+0100 in order:
// https://github.com/openai/gpt-2/blob/9b63575ef42771a015060c964af2c3da4cf7c8ab/src/encoder.py#L9-L28
constexpr bool isPrintedAsItself(char32_t codePoint) {
  return (codePoint >= 0x21 && codePoint <= 0x7E) ||
         (codePoint >= 0xA1 && codePoint <= 0xAC) ||
         (codePoint >= 0xAE && codePoint <= 0xFF);
}

constexpr std::array<uint8_t, 68> U0100_OFFSET_TO_BYTE = [] {
  std::array<uint8_t, 68> u0100OffsetToByte{};
  size_t u0100Offset = 0;
  for (char32_t byte = 0; byte < 256; ++byte)
    if (!isPrintedAsItself(byte))
      u0100OffsetToByte[u0100Offset++] = static_cast<uint8_t>(byte);

  return u0100OffsetToByte;
}();

[[noreturn]] void throwInvalidTokenizer(std::string_view problem) {
  throw std::invalid_argument(std::format("the Hugging Face tokenizer {}", problem));
}

std::optional<const JsonValue&> getJsonMemberValue(const JsonValue& object, std::string_view key) {
  const auto it = object.find(key);
  if (it == object.end())
    return std::nullopt;

  return std::optional<const JsonValue&>(std::in_place, *it);
}

const JsonValue& getRequiredMemberValue(const JsonValue& object, std::string_view key) {
  const auto memberValue = getJsonMemberValue(object, key);
  if (!memberValue.has_value())
    throwInvalidTokenizer(std::format("has no {:?}", key));

  return *memberValue;
}

template <typename T>
const T& getRequiredValue(const JsonValue& object, std::string_view key) {
  const auto* value = getRequiredMemberValue(object, key).template get_ptr<const T*>();
  if (value == nullptr)
    throwInvalidTokenizer(std::format("has a {:?} of the wrong JSON type", key));

  return *value;
}

uint32_t toTokenId(const JsonValue& value) {
  const auto* number = value.get_ptr<const JsonValue::number_unsigned_t*>();
  if (number == nullptr || *number > std::numeric_limits<uint32_t>::max())
    throwInvalidTokenizer("has a token ID that is not a 32-bit unsigned integer");

  return static_cast<uint32_t>(*number);
}

bool isNullOrMissing(const JsonValue& object, std::string_view key) {
  const auto memberValue = getJsonMemberValue(object, key);
  return !memberValue.has_value() || memberValue->is_null();
}

bool isTrue(const JsonValue& object, std::string_view key) {
  return !isNullOrMissing(object, key) && getRequiredValue<bool>(object, key);
}

bool hasString(const JsonValue& object, std::string_view key, std::string_view expected) {
  const auto memberValue = getJsonMemberValue(object, key);
  if (!memberValue.has_value())
    return false;

  const auto* string = memberValue->get_ptr<const std::string*>();
  return string != nullptr && *string == expected;
}

bool hasStringPattern(const JsonValue& component, std::string_view pattern) {
  const auto patternObject = getJsonMemberValue(component, "pattern");
  return patternObject.has_value() && hasString(*patternObject, "String", pattern);
}

bool isReplacement(const JsonValue& component, std::string_view from, std::string_view to) {
  return hasString(component, "type", "Replace") &&
         hasStringPattern(component, from) &&
         hasString(component, "content", to);
}

std::span<const JsonValue> getSequenceComponents(
    const JsonValue& component,
    std::string_view sequenceKey
) {
  if (!hasString(component, "type", "Sequence"))
    return std::span(&component, 1);

  return getRequiredValue<JsonValue::array_t>(component, sequenceKey);
}

void validateSpaceSymbolPipeline(const JsonValue& tokenizer) {
  if (!isReplacement(getRequiredMemberValue(tokenizer, "normalizer"), " ", "▁"))
    throwInvalidTokenizer("has a normalizer other than replacing spaces with ▁");

  if (!isNullOrMissing(tokenizer, "pre_tokenizer")) {
    const JsonValue& preTokenizer = getRequiredMemberValue(tokenizer, "pre_tokenizer");
    if (!hasString(preTokenizer, "type", "Split") || !hasStringPattern(preTokenizer, " "))
      throwInvalidTokenizer("has a pre-tokenizer other than splitting at spaces");
  }

  const auto decoders =
      getSequenceComponents(getRequiredMemberValue(tokenizer, "decoder"), "decoders");
  if (decoders.size() != 3 ||
      !isReplacement(decoders[0], "▁", " ") ||
      !hasString(decoders[1], "type", "ByteFallback") ||
      !hasString(decoders[2], "type", "Fuse"))
    throwInvalidTokenizer("has a decoder other than replacing ▁, joining bytes and fusing");
}

void validateBpeModel(const JsonValue& model) {
  if (!isNullOrMissing(model, "type") && !hasString(model, "type", "BPE"))
    throwInvalidTokenizer("is not a BPE tokenizer");

  if (!isNullOrMissing(model, "continuing_subword_prefix") &&
      !hasString(model, "continuing_subword_prefix", ""))
    throwInvalidTokenizer("has a continuing_subword_prefix");

  if (!isNullOrMissing(model, "end_of_word_suffix") && !hasString(model, "end_of_word_suffix", ""))
    throwInvalidTokenizer("has an end_of_word_suffix");

  if (!isNullOrMissing(model, "dropout"))
    throwInvalidTokenizer("has dropout");
}

void validateSpaceSymbolModel(const JsonValue& model) {
  validateBpeModel(model);

  if (!isTrue(model, "byte_fallback"))
    throwInvalidTokenizer("has byte_fallback off");

  if (isTrue(model, "ignore_merges"))
    throwInvalidTokenizer("ignores merges");
}

void validateByteLevelModel(const JsonValue& model) {
  validateBpeModel(model);

  if (isTrue(model, "byte_fallback"))
    throwInvalidTokenizer("has byte_fallback on");

  if (!isNullOrMissing(model, "unk_token"))
    throwInvalidTokenizer("has an unknown token");
}

wdym::NormalizationSettings getByteLevelNormalizationSettings(const JsonValue& tokenizer) {
  wdym::NormalizationSettings normalization;
  if (isNullOrMissing(tokenizer, "normalizer"))
    return normalization;

  for (
      const JsonValue& normalizer :
      getSequenceComponents(getRequiredMemberValue(tokenizer, "normalizer"), "normalizers")
  ) {
    if (!hasString(normalizer, "type", "NFC"))
      throwInvalidTokenizer("has a normalizer other than NFC");

    normalization.steps.push_back(wdym::NormalizationStep::getNfc());
  }

  return normalization;
}

// PCRE2's \s also matches U+180E, which Hugging Face's \s doesn't:
// https://github.com/PCRE2Project/pcre2/blob/pcre2-10.49/doc/html/pcre2pattern.html
std::string replaceSpaceEscapes(std::string_view pattern) {
  std::string replacedPattern;

  for (size_t position = 0; position < pattern.size(); ++position) {
    if (pattern[position] != '\\' || position + 1 == pattern.size()) {
      replacedPattern.push_back(pattern[position]);
      continue;
    }

    const char escapedCharacter = pattern[++position];
    if (escapedCharacter == 's')
      replacedPattern.append(R"(\p{White_Space})");
    else if (escapedCharacter == 'S')
      replacedPattern.append(R"(\P{White_Space})");
    else
      replacedPattern.append({'\\', escapedCharacter});
  }

  return replacedPattern;
}

std::vector<std::string> getWordPatterns(const JsonValue& tokenizer) {
  const auto steps =
      getSequenceComponents(getRequiredMemberValue(tokenizer, "pre_tokenizer"), "pretokenizers");

  if (steps.empty() || !hasString(steps.back(), "type", "ByteLevel"))
    throwInvalidTokenizer("doesn't end its pre-tokenizers with ByteLevel");

  std::vector<std::string> patterns;

  for (const JsonValue& step : steps.first(steps.size() - 1)) {
    if (hasString(step, "type", "Split")) {
      const JsonValue& pattern = getRequiredMemberValue(step, "pattern");
      const bool keepsTextBetweenMatches =
          hasString(step, "behavior", "Isolated") && !getRequiredValue<bool>(step, "invert");
      const bool dropsTextBetweenMatches =
          hasString(step, "behavior", "Removed") && getRequiredValue<bool>(step, "invert");
      if (isNullOrMissing(pattern, "Regex") ||
          (!keepsTextBetweenMatches && !dropsTextBetweenMatches))
        throwInvalidTokenizer("has a Split pre-tokenizer that wdym can't reproduce");

      patterns.push_back(replaceSpaceEscapes(getRequiredValue<std::string>(pattern, "Regex")));
    } else if (hasString(step, "type", "Digits")) {
      patterns.emplace_back(
          getRequiredValue<bool>(step, "individual_digits") ? R"(\p{N})" : R"(\p{N}+)"
      );
    } else {
      throwInvalidTokenizer("has a pre-tokenizer that wdym can't reproduce");
    }
  }

  const JsonValue& byteLevel = steps.back();
  if (isTrue(byteLevel, "add_prefix_space"))
    throwInvalidTokenizer("adds a space before the text");

  if (isNullOrMissing(byteLevel, "use_regex") || getRequiredValue<bool>(byteLevel, "use_regex"))
    patterns.push_back(replaceSpaceEscapes(GPT2_WORD_PATTERN));

  return patterns;
}

std::optional<std::string> getByteLevelPieceBytes(std::string_view piece) {
  std::string bytes;

  while (!piece.empty()) {
    const std::string_view character = wdym::getNextCharacter(piece);
    piece.remove_prefix(character.size());

    if (!wdym::isValidUtf8(character))
      return std::nullopt;

    const char32_t codePoint = wdym::getCodePointOfCharacter(character);
    if (isPrintedAsItself(codePoint))
      bytes.push_back(static_cast<char>(codePoint));
    else if (codePoint >= 0x100 && codePoint < 0x100 + U0100_OFFSET_TO_BYTE.size())
      bytes.push_back(static_cast<char>(U0100_OFFSET_TO_BYTE[codePoint - 0x100]));
    else
      return std::nullopt;
  }

  return bytes;
}

StringKeyMap<uint32_t> getMarkupTokenToTokenId(const JsonValue& tokenizer) {
  StringKeyMap<uint32_t> markupTokenToTokenId;

  for (
      const JsonValue& addedToken : getRequiredValue<JsonValue::array_t>(tokenizer, "added_tokens")
  ) {
    const auto& content = getRequiredValue<std::string>(addedToken, "content");

    if (!getRequiredValue<bool>(addedToken, "special"))
      throwInvalidTokenizer(std::format("has the added token {:?}, which is not special", content));

    if (getRequiredValue<bool>(addedToken, "single_word"))
      throwInvalidTokenizer(
          std::format("has the added token {:?}, which only matches whole words", content)
      );

    if (getRequiredValue<bool>(addedToken, "lstrip") ||
        getRequiredValue<bool>(addedToken, "rstrip"))
      throwInvalidTokenizer(
          std::format("has the added token {:?}, which swallows neighbouring spaces", content)
      );

    if (getRequiredValue<bool>(addedToken, "normalized"))
      throwInvalidTokenizer(
          std::format("has the added token {:?}, which matches normalized text", content)
      );

    if (!markupTokenToTokenId.emplace(content, toTokenId(getRequiredMemberValue(addedToken, "id")))
             .second)
      throwInvalidTokenizer(std::format("has the added token {:?} twice", content));
  }

  return markupTokenToTokenId;
}

std::vector<wdym::SymbolPair> getRankedSymbolPairs(
    const JsonValue& model,
    std::invocable<std::string_view> auto&& getSymbol
) {
  const auto getMergedSymbol = [&](std::string_view piece) {
    std::optional<std::string> symbol = getSymbol(piece);
    if (!symbol.has_value())
      throwInvalidTokenizer(
          std::format(
              "has the merge piece {:?}, which is not written in byte-level characters", piece
          )
      );

    return std::move(*symbol);
  };

  std::vector<wdym::SymbolPair> rankedSymbolPairs;

  for (const JsonValue& merge : getRequiredValue<JsonValue::array_t>(model, "merges")) {
    std::string_view leftPiece;
    std::string_view rightPiece;

    if (const auto* text = merge.get_ptr<const std::string*>()) {
      const size_t spacePosition = text->find(' ');
      if (spacePosition == std::string::npos)
        throwInvalidTokenizer(std::format("has the merge {:?} without two pieces", *text));

      leftPiece = std::string_view(*text).substr(0, spacePosition);
      rightPiece = std::string_view(*text).substr(spacePosition + 1);
    } else {
      const auto* pieces = merge.get_ptr<const JsonValue::array_t*>();
      if (pieces == nullptr ||
          pieces->size() != 2 ||
          !(*pieces)[0].is_string() ||
          !(*pieces)[1].is_string())
        throwInvalidTokenizer("has a merge without two pieces");

      leftPiece = (*pieces)[0].get_ref<const std::string&>();
      rightPiece = (*pieces)[1].get_ref<const std::string&>();
    }

    rankedSymbolPairs.push_back(
        {.leftSymbol = getMergedSymbol(leftPiece), .rightSymbol = getMergedSymbol(rightPiece)}
    );
  }

  return rankedSymbolPairs;
}

ImportedBytePairEncoding getSpaceSymbolBytePairEncoding(const JsonValue& tokenizer) {
  const JsonValue& model = getRequiredMemberValue(tokenizer, "model");
  validateSpaceSymbolModel(model);
  validateSpaceSymbolPipeline(tokenizer);

  ImportedBytePairEncoding bytePairEncoding{
      .normalization = {.steps = {wdym::getSpaceSymbolStep()}},
      .settings = {
          .wordSplitting = wdym::NoSplitting{},
          .textPrefix = "",
          .unknownCharacterFallback = wdym::ByteFallback{},
      },
  };
  bytePairEncoding.rankedSymbolPairs = getRankedSymbolPairs(model, wdym::replaceSpaceSymbols);
  bytePairEncoding.markupTokenToTokenId = getMarkupTokenToTokenId(tokenizer);
  std::array<std::optional<uint32_t>, 256> byteToOptionalTokenId{};

  for (const auto& [piece, tokenIdValue] : getRequiredValue<JsonValue::object_t>(model, "vocab")) {
    const uint32_t tokenId = toTokenId(tokenIdValue);
    if (const auto it = bytePairEncoding.markupTokenToTokenId.find(piece);
        it != bytePairEncoding.markupTokenToTokenId.end()) {
      if (it->second != tokenId)
        throwInvalidTokenizer(std::format("gives {:?} two token IDs", piece));
    } else if (const auto byte = wdym::getBytePieceByte(piece)) {
      if (byteToOptionalTokenId[*byte].has_value())
        throwInvalidTokenizer(std::format("has the byte piece {:?} twice", piece));

      byteToOptionalTokenId[*byte] = tokenId;
    } else {
      if (piece.contains(' '))
        throwInvalidTokenizer(
            std::format("has the piece {:?}, which holds a literal space", piece)
        );

      if (!wdym::isValidUtf8(piece))
        throwInvalidTokenizer(std::format("has the piece {:?}, which is not valid UTF-8", piece));

      if (!bytePairEncoding.symbols.emplace(wdym::replaceSpaceSymbols(piece)).second)
        throwInvalidTokenizer(std::format("has the piece {:?} twice", piece));

      bytePairEncoding.symbolIdToTokenId.push_back(tokenId);
    }
  }

  for (const auto& byteTokenId : byteToOptionalTokenId) {
    if (!byteTokenId.has_value())
      throwInvalidTokenizer("falls back to bytes without all 256 byte pieces");

    bytePairEncoding.fallbackByteToTokenId.push_back(*byteTokenId);
  }

  return bytePairEncoding;
}

ImportedBytePairEncoding getByteLevelBytePairEncoding(const JsonValue& tokenizer) {
  const JsonValue& model = getRequiredMemberValue(tokenizer, "model");
  validateByteLevelModel(model);

  ImportedBytePairEncoding bytePairEncoding{
      .normalization = getByteLevelNormalizationSettings(tokenizer),
      .settings = {
          .wordSplitting = wdym::PatternSplitting{.wordPatterns = getWordPatterns(tokenizer)},
          .textPrefix = "",
          .symbolUnit = wdym::SymbolUnit::Byte,
          .unknownCharacterFallback = wdym::DropCharacter{},
      },
  };
  bytePairEncoding.rankedSymbolPairs = getRankedSymbolPairs(model, getByteLevelPieceBytes);
  bytePairEncoding.areUnbuildableSymbolsTakenWhole = isTrue(model, "ignore_merges");

  const auto getAddedTokenId = [&](std::string_view text) -> std::optional<uint32_t> {
    if (const auto it = bytePairEncoding.markupTokenToTokenId.find(text);
        it != bytePairEncoding.markupTokenToTokenId.end())
      return it->second;

    if (const auto it = bytePairEncoding.inlineTokenToTokenId.find(text);
        it != bytePairEncoding.inlineTokenToTokenId.end())
      return it->second;

    return std::nullopt;
  };

  for (
      const JsonValue& addedToken : getRequiredValue<JsonValue::array_t>(tokenizer, "added_tokens")
  ) {
    const auto& content = getRequiredValue<std::string>(addedToken, "content");

    if (getRequiredValue<bool>(addedToken, "single_word"))
      throwInvalidTokenizer(
          std::format("has the added token {:?}, which only matches whole words", content)
      );

    if (getAddedTokenId(content).has_value())
      throwInvalidTokenizer(std::format("has the added token {:?} twice", content));

    const uint32_t tokenId = toTokenId(getRequiredMemberValue(addedToken, "id"));
    if (getRequiredValue<bool>(addedToken, "special"))
      bytePairEncoding.markupTokenToTokenId.emplace(content, tokenId);
    else
      bytePairEncoding.inlineTokenToTokenId.emplace(content, tokenId);
  }

  for (const auto& [piece, tokenIdValue] : getRequiredValue<JsonValue::object_t>(model, "vocab")) {
    const uint32_t tokenId = toTokenId(tokenIdValue);
    if (const auto addedTokenId = getAddedTokenId(piece)) {
      if (*addedTokenId != tokenId)
        throwInvalidTokenizer(std::format("gives {:?} two token IDs", piece));
    } else {
      const std::optional<std::string> symbol = getByteLevelPieceBytes(piece);
      if (!symbol.has_value() || symbol->empty())
        throwInvalidTokenizer(
            std::format("has the piece {:?}, which is not written in byte-level characters", piece)
        );

      if (!bytePairEncoding.symbols.emplace(*symbol).second)
        throwInvalidTokenizer(std::format("has the piece {:?} twice", piece));

      bytePairEncoding.symbolIdToTokenId.push_back(tokenId);
    }
  }

  return bytePairEncoding;
}
}  // namespace

BytePairEncoding BytePairEncoding::fromHuggingFace(std::span<const std::byte> bytes) {
  const auto* text = reinterpret_cast<const char*>(bytes.data());
  const JsonValue tokenizer = JsonValue::parse(text, text + bytes.size(), nullptr, false);
  if (tokenizer.is_discarded())
    throwInvalidTokenizer("is not valid JSON");

  if (hasString(getRequiredMemberValue(tokenizer, "decoder"), "type", "ByteLevel"))
    return fromImportedBytePairEncoding(getByteLevelBytePairEncoding(tokenizer));

  return fromImportedBytePairEncoding(getSpaceSymbolBytePairEncoding(tokenizer));
}

BytePairEncoding BytePairEncoding::loadHuggingFace(const std::filesystem::path& path) {
  return fromHuggingFace(getFileBytes(path));
}
