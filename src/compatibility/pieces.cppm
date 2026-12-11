module wdym:pieces;

import std;
import :normalization;

namespace wdym {
// https://github.com/google/sentencepiece/blob/v0.2.0/src/sentencepiece_processor.cc#L47
inline constexpr std::string_view SPACE_SYMBOL = "▁";

inline std::string replaceSpaceSymbols(std::string_view piece) {
  std::string text(piece);

  for (
      std::size_t position = text.find(SPACE_SYMBOL); position != std::string::npos;
      position = text.find(SPACE_SYMBOL, position + 1)
  )
    text.replace(position, SPACE_SYMBOL.size(), " ");

  return text;
}

// SentencePiece writes byte pieces as <0x%02X>:
// https://github.com/google/sentencepiece/blob/v0.2.0/src/model_interface.cc#L210-L212
inline std::optional<std::uint8_t> getBytePieceByte(std::string_view piece) {
  if (piece.size() != 6 || !piece.starts_with("<0x") || !piece.ends_with('>'))
    return std::nullopt;

  std::uint8_t byte = 0;
  const char* const hexEnd = piece.data() + 5;
  if (const auto [end, error] = std::from_chars(piece.data() + 3, hexEnd, byte, 16);
      error != std::errc() || end != hexEnd)
    return std::nullopt;

  return byte;
}

inline NormalizationStep getSpaceSymbolStep() {
  return {
      .name = "space symbols",
      .rules = {{.input = std::string(SPACE_SYMBOL), .output = " "}},
  };
}
}  // namespace wdym
