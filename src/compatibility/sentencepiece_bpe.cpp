module;

#include <ankerl/unordered_dense.h>

module wdym;

import std.compat;
import :containers;
import :normalization;
import :pieces;
import :sentencepiece_model;
import :utf8;
import :word_splitting;

using wdym::BytePairEncoding;
using wdym::getNextCharacter;
using wdym::ImportedBytePairEncoding;
using wdym::SentencePieceModel;
using wdym::SentencePieceType;
using wdym::StringKeyMap;
using wdym::StringKeySet;
using wdym::throwInvalidModel;

namespace {
void validateModel(const SentencePieceModel& model) {
  if (model.algorithm != wdym::SentencePieceAlgorithm::BytePairEncoding)
    throwInvalidModel("is not a BPE model");

  if (model.hasPrecompiledCharacterMap)
    throwInvalidModel(
        std::format("has the {:?} normalizer's precompiled character map", model.normalizerName)
    );

  if (!model.escapeWhitespaces)
    throwInvalidModel("has escape_whitespaces off");

  if (model.treatWhitespaceAsSuffix)
    throwInvalidModel("has treat_whitespace_as_suffix on");

  if (!model.pretokenizationDelimiter.empty())
    throwInvalidModel("has a pretokenization_delimiter");

  if (model.hasDenormalizerCharacterMap)
    throwInvalidModel("has a denormalizer's precompiled character map");

  if (!model.byteFallback)
    throwInvalidModel("has byte_fallback off");

  if (model.removeExtraWhitespaces)
    throwInvalidModel("has remove_extra_whitespaces on");
}

void validateCharactersAreSymbols(const StringKeySet& symbols) {
  for (const std::string_view symbol : symbols.values())
    for (std::string_view unreadSymbol = symbol; !unreadSymbol.empty();) {
      const std::string_view character = getNextCharacter(unreadSymbol);
      unreadSymbol.remove_prefix(character.size());

      if (!symbols.contains(character))
        throwInvalidModel(
            std::format("has the piece {:?}, which uses a character that is not a piece", symbol)
        );
    }
}

std::vector<wdym::SymbolPair> getRankedSymbolPairs(
    const StringKeySet& symbols,
    std::span<const uint32_t> symbolIdToTokenId,
    std::span<const float> symbolIdToScore
) {
  std::vector<uint32_t> symbolIdsByPriority(symbols.size());
  std::iota(symbolIdsByPriority.begin(), symbolIdsByPriority.end(), 0);
  std::ranges::sort(symbolIdsByPriority, [&](uint32_t left, uint32_t right) {
    return symbolIdToScore[left] != symbolIdToScore[right]
               ? symbolIdToScore[left] > symbolIdToScore[right]
               : symbolIdToTokenId[left] < symbolIdToTokenId[right];
  });

  std::vector<wdym::SymbolPair> rankedSymbolPairs;

  for (const uint32_t symbolId : symbolIdsByPriority) {
    const std::string_view symbol = symbols.values()[symbolId];

    for (
        size_t splitPosition = getNextCharacter(symbol).size(); splitPosition < symbol.size();
        splitPosition += getNextCharacter(symbol.substr(splitPosition)).size()
    ) {
      const std::string_view leftSymbol = symbol.substr(0, splitPosition);
      const std::string_view rightSymbol = symbol.substr(splitPosition);

      if (symbols.contains(leftSymbol) && symbols.contains(rightSymbol))
        rankedSymbolPairs.push_back(
            {.leftSymbol = std::string(leftSymbol), .rightSymbol = std::string(rightSymbol)}
        );
    }
  }

  return rankedSymbolPairs;
}

}  // namespace

BytePairEncoding BytePairEncoding::fromSentencePiece(
    std::span<const std::byte> bytes,
    const SentencePieceImportOptions& importOptions
) {
  const SentencePieceModel model = readSentencePieceModel(
      std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
  );
  validateModel(model);

  ImportedBytePairEncoding bytePairEncoding{
      .normalization =
          {
              .invalidUtf8ReplacementUnit = InvalidUtf8ReplacementUnit::InvalidByte,
              .steps = {getSpaceSymbolStep()},
          },
      .settings = {
          .wordSplitting = NoSplitting{},
          .textPrefix = model.addDummyPrefix ? " " : "",
          .unknownCharacterFallback = ByteFallback{},
          .invalidUtf8ReplacementUnit = InvalidUtf8ReplacementUnit::InvalidByte,
      },
  };
  std::vector<float> symbolIdToScore;
  std::array<std::optional<uint32_t>, 256> byteToOptionalTokenId{};

  for (uint32_t tokenId = 0; tokenId < model.pieces.size(); ++tokenId) {
    const auto& [piece, score, type] = model.pieces[tokenId];

    if (!isValidUtf8(piece))
      throwInvalidModel(std::format("has the piece {:?}, which is not valid UTF-8", piece));

    switch (type) {
      case SentencePieceType::Normal:
        if (piece.contains(' '))
          throwInvalidModel(std::format("has the piece {:?}, which holds a literal space", piece));

        if (std::isnan(score))
          throwInvalidModel(
              std::format("gives the piece {:?} a score that is not a number", piece)
          );

        if (!bytePairEncoding.symbols.emplace(replaceSpaceSymbols(piece)).second)
          throwInvalidModel(std::format("has the piece {:?} twice", piece));

        bytePairEncoding.symbolIdToTokenId.push_back(tokenId);
        symbolIdToScore.push_back(score);
        break;

      case SentencePieceType::UserDefined:
        if (piece.contains(' '))
          throwInvalidModel(std::format("has the piece {:?}, which holds a literal space", piece));

        if (!bytePairEncoding.inlineTokenToTokenId.emplace(replaceSpaceSymbols(piece), tokenId)
                 .second)
          throwInvalidModel(std::format("has the piece {:?} twice", piece));

        break;

      case SentencePieceType::Unknown:
        if (!bytePairEncoding.markupTokenToTokenId.emplace(piece, tokenId).second)
          throwInvalidModel(std::format("has the piece {:?} twice", piece));

        bytePairEncoding.settings.markupTokenToDecodedText.emplace(piece, model.unknownSurface);
        break;

      case SentencePieceType::Control:
        if (!bytePairEncoding.markupTokenToTokenId.emplace(piece, tokenId).second)
          throwInvalidModel(std::format("has the piece {:?} twice", piece));

        bytePairEncoding.settings.markupTokenToDecodedText.emplace(piece, "");
        break;

      case SentencePieceType::Byte: {
        const auto byte = getBytePieceByte(piece);
        if (!byte.has_value())
          throwInvalidModel(std::format("has the byte piece {:?}, which names no byte", piece));

        if (byteToOptionalTokenId[*byte].has_value())
          throwInvalidModel(std::format("has the byte piece {:?} twice", piece));

        byteToOptionalTokenId[*byte] = tokenId;
        break;
      }

      case SentencePieceType::Unused:
        throwInvalidModel(std::format("has the unused piece {:?}", piece));
    }
  }

  for (const auto& byteTokenId : byteToOptionalTokenId) {
    if (!byteTokenId.has_value())
      throwInvalidModel("falls back to bytes without all 256 byte pieces");

    bytePairEncoding.fallbackByteToTokenId.push_back(*byteTokenId);
  }

  validateCharactersAreSymbols(bytePairEncoding.symbols);
  for (const auto& [markupToken, tokenId] : importOptions.additionalMarkupTokenToTokenId)
    if (!bytePairEncoding.markupTokenToTokenId.emplace(markupToken, tokenId).second)
      throw std::invalid_argument(
          std::format(
              "additionalMarkupTokenToTokenId has {:?}, which is already a markup token",
              markupToken
          )
      );

  bytePairEncoding.rankedSymbolPairs = getRankedSymbolPairs(
      bytePairEncoding.symbols, bytePairEncoding.symbolIdToTokenId, symbolIdToScore
  );

  return fromImportedBytePairEncoding(std::move(bytePairEncoding));
}

BytePairEncoding BytePairEncoding::loadSentencePiece(
    const std::filesystem::path& path,
    const SentencePieceImportOptions& importOptions
) {
  return fromSentencePiece(getFileBytes(path), importOptions);
}
