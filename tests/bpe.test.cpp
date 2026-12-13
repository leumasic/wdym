#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

import std;
import wdym;

using namespace wdym::literals;
using wdym::BytePairEncoding;
using wdym::BytePairEncodingSettings;

const std::vector<std::string> TEXTS = {
    "the quick brown fox jumps over the lazy dog",
    "the lazy dog sleeps",
    "a quick brown dog",
};

const BytePairEncodingSettings BPE_SETTINGS{.unknownCharacterFallback = wdym::DropCharacter{}};

std::vector<std::string_view> encodeToTokens(
    const BytePairEncoding& tokenizer,
    std::string_view text
) {
  std::vector<std::string_view> tokens;
  for (const std::uint32_t tokenId : tokenizer.encode(text))
    tokens.push_back(*tokenizer.idToToken(tokenId));

  return tokens;
}

TEST_CASE("text order does not change tokenizer merges", "[bpe]") {
  auto firstSequencePart = {"low", "low"};
  auto secondSequencePart = {"lower", "newest", "newest"};

  auto mergedSequences = std::views::concat(firstSequencePart, secondSequencePart);
  auto mergedWithReversedSecond =
      std::views::concat(firstSequencePart, secondSequencePart | std::views::reverse);

  auto tokenizer = BytePairEncoding::train(mergedSequences);
  auto reversedTokenizer = BytePairEncoding::train(mergedWithReversedSecond);

  REQUIRE(tokenizer == reversedTokenizer);
}

TEST_CASE("training produces tokenizer", "[bpe]") {
  // example from Speech And Language Processing (Dan & Jurafsky)
  auto sequence = {"set", "new", "new", "renew", "reset", "renew"};

  const std::vector<std::pair<std::string, std::string>> expected{
      {"e", "w"},
      {"n", "ew"},
      {" ", "r"},
      {" r", "e"},
      {" ", "new"},
      {"e", "t"},
      {"s", "et"},
      {" re", "new"},
      {" ", "set"},
      {" re", "set"},
  };

  REQUIRE(BytePairEncoding::train(sequence, {}, BPE_SETTINGS).merges() == expected);
}

TEST_CASE("max vocabulary size limits the number of merges", "[bpe]") {
  auto sequence = {"set", "new", "new", "renew", "reset", "renew"};

  REQUIRE(
      BytePairEncoding::train(sequence, {.maxVocabularySize = 11}, BPE_SETTINGS).merges().size() ==
      4
  );
}

TEST_CASE("characters of an unmergeable class stay tokens of their own", "[bpe]") {
  auto sequence = {"in 2023", "since 2020", "until 2023"};
  const auto tokenizer = BytePairEncoding::train(
      sequence, {.characterClasses = wdym::digitCharacterClasses(wdym::CharacterMerging::Never)}
  );

  REQUIRE(
      encodeToTokens(tokenizer, "2023") == std::vector<std::string_view>{" ", "2", "0", "2", "3"}
  );
}

TEST_CASE("tokens never mix character classes", "[bpe]") {
  const wdym::CharacterClass letterClass{
      .name = "letters",
      .codePointRanges = {{.first = U'a', .last = U'z'}},
  };
  auto sequence = {"hello, world", "hello, there"};
  const auto tokenizer = BytePairEncoding::train(sequence, {.characterClasses = {letterClass}});

  REQUIRE(encodeToTokens(tokenizer, "hello,") == std::vector<std::string_view>{" hello", ","});
}

TEST_CASE("maxTokenLength caps the length of learned tokens", "[bpe]") {
  const auto maxTokenLength = 3;
  const auto tokenizer = BytePairEncoding::train(TEXTS, {.maxTokenLength = maxTokenLength});

  for (const auto& [left, right] : tokenizer.merges())
    REQUIRE((left + right).size() <= maxTokenLength);
}

TEST_CASE("decoding encoded text gives back the text", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(TEXTS);

  for (const std::string& text : TEXTS)
    REQUIRE(tokenizer.decode(tokenizer.encode(text)) == text);
}

TEST_CASE("lone delimiters are words of their own", "[bpe]") {
  auto sequence = {"the  lazy dog", "the dog"};
  const BytePairEncodingSettings loneDelimiterSettings{
      .wordSplitting =
          wdym::DelimiterSplitting{.wordDelimiterPlacement = wdym::WordDelimiterPlacement::Lone},
      .textPrefix = "",
  };
  const auto tokenizer = BytePairEncoding::train(sequence, {}, loneDelimiterSettings);

  REQUIRE(
      encodeToTokens(tokenizer, "the  dog") == std::vector<std::string_view>{"the", "  ", "dog"}
  );
  REQUIRE(tokenizer.decode(tokenizer.encode(" the  dog ")) == " the  dog ");
}

TEST_CASE("tokens cross spaces without word splitting", "[bpe]") {
  auto sequence = {"a b", "a b"};
  const auto tokenizer = BytePairEncoding::train(
      sequence, {}, {.wordSplitting = wdym::NoSplitting{}, .textPrefix = ""}
  );

  REQUIRE(encodeToTokens(tokenizer, "a b") == std::vector<std::string_view>{"a b"});
}

TEST_CASE("the text prefix comes before the first word and goes when decoding", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(
      TEXTS,
      {},
      {.wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+)"}}, .textPrefix = " "}
  );

  REQUIRE(encodeToTokens(tokenizer, "dog") == std::vector<std::string_view>{" dog"});
  REQUIRE(tokenizer.decode(tokenizer.encode("dog")) == "dog");
}

TEST_CASE("saved tokenizers load back unchanged", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(TEXTS);

  const auto tokenizerLoadedFromBytes = BytePairEncoding::fromBytes(tokenizer.toBytes());
  REQUIRE(tokenizerLoadedFromBytes == tokenizer);

  const auto path = std::filesystem::temp_directory_path() / "wdym-test-tokenizer.wdym";
  tokenizer.save(path);

  const auto tokenizerLoadedFromFile = BytePairEncoding::load(path);
  std::filesystem::remove(path);

  REQUIRE(tokenizerLoadedFromFile == tokenizer);
  REQUIRE(tokenizerLoadedFromFile.encode(TEXTS[0]) == tokenizer.encode(TEXTS[0]));
}

TEST_CASE("encoding normalizes text first", "[bpe]") {
  const wdym::NormalizationSettings normalization{
      .steps = {
          wdym::NormalizationStep{.name = "lowercase", .rules = {{.input = "T", .output = "t"}}}
      },
  };
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, {}, normalization);

  REQUIRE(tokenizer.normalize("The dog") == "the dog");
  REQUIRE(tokenizer.encode("The dog") == tokenizer.encode("the dog"));
}

TEST_CASE("saved tokenizers retain their normalization", "[bpe]") {
  const wdym::NormalizationStep customStep{
      .name = "custom",
      .characterToCombiningClass = {{"1", 2}, {"2", 1}, {"3", 1}},
      .characterPairToComposedCharacter = {{"a2", "b"}},
  };
  const wdym::NormalizationSettings normalization{
      .invalidUtf8ReplacementUnit = wdym::InvalidUtf8ReplacementUnit::InvalidByte,
      .steps = {
          wdym::NormalizationStep::getNfd(),
          wdym::NormalizationStep::getNonspacingMarkRemoval(),
          wdym::NormalizationStep::getLowercase(),
          customStep,
      },
  };
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, {}, normalization);

  REQUIRE(BytePairEncoding::fromBytes(tokenizer.toBytes()) == tokenizer);
}

TEST_CASE("saved tokenizers keep their settings", "[bpe]") {
  const std::vector<BytePairEncodingSettings> savedSettings = {
      {.wordSplitting =
           wdym::DelimiterSplitting{.wordDelimiterPlacement = wdym::WordDelimiterPlacement::Lone},
       .textPrefix = ""},
      {.wordSplitting = wdym::NoSplitting{}, .textPrefix = ""},
      {.wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+|\p{N})"}},
       .textPrefix = ""},
      {.wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+| ?[^\s\p{L}]+|\s+)"}},
       .textPrefix = "",
       .symbolUnit = wdym::SymbolUnit::Byte},
      {.inlineTokens = {"<mask>"}},
      {.markupTokens = {"<s>", "<sep>"},
       .markupTokenToDecodedText = {{"<s>", ""}, {"<sep>", " | "}}},
  };

  for (const BytePairEncodingSettings& settings : savedSettings) {
    const auto tokenizer = BytePairEncoding::train(TEXTS, {}, settings);
    REQUIRE(BytePairEncoding::fromBytes(tokenizer.toBytes()) == tokenizer);
  }
}

TEST_CASE("markup tokens encode and decode as single tokens", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, {.markupTokens = {"<s>", "</s>"}});

  const auto startTokenId = tokenizer.markupTokenToId("<s>");
  REQUIRE(startTokenId.has_value());

  const std::vector<wdym::TextOrMarkupToken> parts = {"<s>"_markup, "the lazy dog", "</s>"_markup};
  const std::vector<std::uint32_t> tokenIds = tokenizer.encodeParts(parts);

  REQUIRE(tokenIds.front() == *startTokenId);
  REQUIRE(tokenIds.back() == tokenizer.markupTokenToId("</s>"));
  REQUIRE(tokenizer.decodeParts(tokenIds) == parts);
}

TEST_CASE("inline tokens are single tokens wherever they occur", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, {.inlineTokens = {"<mask>"}});

  const auto maskTokenId = tokenizer.tokenToId("<mask>");
  REQUIRE(maskTokenId.has_value());
  REQUIRE(tokenizer.idToToken(*maskTokenId) == "<mask>");

  const std::vector<std::uint32_t> tokenIds = tokenizer.encode("the<mask>dog");
  REQUIRE(std::ranges::contains(tokenIds, *maskTokenId));
  REQUIRE(tokenizer.decode(tokenIds) == "the<mask>dog");
}

TEST_CASE("markup tokens in text are matched only when asked", "[bpe]") {
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, {.markupTokens = {"<s>"}});
  const std::vector<wdym::TextOrMarkupToken> parts = {"<s>"_markup, "the dog"};
  const std::string textWithMarkupToken = "<s>the dog";
  const std::vector<std::uint32_t> partTokenIds = tokenizer.encodeParts(parts);

  REQUIRE(tokenizer.encode(textWithMarkupToken, {.matchMarkupTokensInText = true}) == partTokenIds);
  REQUIRE(tokenizer.encode(textWithMarkupToken) != partTokenIds);
}

TEST_CASE("byte fallback encodes characters unseen in training", "[bpe]") {
  const auto tokenizer =
      BytePairEncoding::train(TEXTS, {}, {.unknownCharacterFallback = wdym::ByteFallback{}});

  REQUIRE(tokenizer.decode(tokenizer.encode("the dog Ω")) == "the dog Ω");
}

TEST_CASE("markup tokens decode as their decoded text", "[bpe]") {
  const BytePairEncodingSettings settings{
      .markupTokens = {"<s>", "<sep>"},
      .markupTokenToDecodedText = {{"<s>", ""}, {"<sep>", " | "}},
  };
  const auto tokenizer = BytePairEncoding::train(TEXTS, {}, settings);
  const std::vector<wdym::TextOrMarkupToken> parts = {"<s>"_markup, "the dog", "<sep>"_markup};
  const std::vector<std::uint32_t> tokenIds = tokenizer.encodeParts(parts);

  REQUIRE(tokenizer.decode(tokenIds) == "the dog | ");
  REQUIRE(tokenizer.decodeParts(tokenIds) == parts);
}

TEST_CASE("invalid input is rejected", "[bpe]") {
  const std::vector<std::byte> notATokenizerFile(64, std::byte{1});
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::fromBytes(notATokenizerFile),
      std::invalid_argument,
      Catch::Matchers::Message("the bytes are not a wdym tokenizer file")
  );

  const BytePairEncodingSettings unlistedMarkupFallbackSettings{
      .unknownCharacterFallback = wdym::MarkupToken{"<unk>"},
  };
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(TEXTS, {}, unlistedMarkupFallbackSettings),
      std::invalid_argument,
      Catch::Matchers::Message(
          "unknownCharacterFallback is the markup token \"<unk>\", which markupTokens doesn't list"
      )
  );

  const BytePairEncodingSettings unlistedMarkupDecodedTextSettings{
      .markupTokenToDecodedText = {{"<s>", ""}},
  };
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(TEXTS, {}, unlistedMarkupDecodedTextSettings),
      std::invalid_argument,
      Catch::Matchers::Message(
          "markupTokenToDecodedText has \"<s>\", which markupTokens doesn't list"
      )
  );
}

TEST_CASE("invalid training rules are rejected", "[bpe]") {
  const wdym::CharacterClass reversedCodePointRange{
      .name = "letters",
      .codePointRanges = {{.first = U'z', .last = U'a'}},
  };
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(TEXTS, {.characterClasses = {reversedCodePointRange}}),
      std::invalid_argument,
      Catch::Matchers::Message(
          "characterClasses contains \"letters\", which has the invalid code point range "
          "U+007A..U+0061"
      )
  );

  const wdym::CharacterClass codePointRangePastUnicode{
      .name = "everything",
      .codePointRanges = {{.first = 0, .last = 0x110000}},
  };
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(TEXTS, {.characterClasses = {codePointRangePastUnicode}}),
      std::invalid_argument,
      Catch::Matchers::Message(
          "characterClasses contains \"everything\", which has the invalid code point range "
          "U+0000..U+110000"
      )
  );

  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(TEXTS, {.maxTokenLength = -1}),
      std::invalid_argument,
      Catch::Matchers::Message("maxTokenLength -1 is negative")
  );
}

TEST_CASE("patterns split words at their matches and the text between them", "[bpe]") {
  auto sequence = {"in 2023 and 2024, today", "since 2020"};
  const BytePairEncodingSettings settings{
      .wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+|\p{N})"}},
      .textPrefix = "",
  };
  const auto tokenizer = BytePairEncoding::train(sequence, {}, settings);

  REQUIRE(encodeToTokens(tokenizer, "2023") == std::vector<std::string_view>{"2", "0", "2", "3"});
  REQUIRE(tokenizer.decode(tokenizer.encode("in 2023, today")) == "in 2023, today");
}

TEST_CASE("words can start as bytes", "[bpe]") {
  const BytePairEncodingSettings settings{
      .wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+| ?[^\s\p{L}]+|\s+)"}},
      .textPrefix = "",
      .symbolUnit = wdym::SymbolUnit::Byte,
  };
  const auto tokenizer = BytePairEncoding::train(TEXTS, {.maxVocabularySize = 300}, settings);

  const std::vector<std::string_view> tokens = encodeToTokens(tokenizer, "Ω");
  REQUIRE(tokens == std::vector<std::string_view>{"\xCE", "\xA9"});
  REQUIRE(tokenizer.tokenToId("\xFF").has_value());
  REQUIRE(tokenizer.decode(tokenizer.encode("the dog Ω")) == "the dog Ω");
}

TEST_CASE("patterns split invalid UTF-8 that normalization keeps", "[bpe]") {
  const BytePairEncodingSettings settings{
      .wordSplitting = wdym::PatternSplitting{.wordPatterns = {R"( ?\p{L}+)"}},
      .symbolUnit = wdym::SymbolUnit::Byte,
  };
  const auto tokenizer = BytePairEncoding::train(
      TEXTS, {}, settings, {.invalidUtf8Fallback = wdym::KeepInvalidUtf8{}}
  );

  const std::string text = "the\xFF dog\xE2\x96";
  REQUIRE(
      tokenizer.decode(tokenizer.encode(text), {.invalidUtf8Fallback = wdym::KeepInvalidUtf8{}}) ==
      text
  );
}

TEST_CASE("invalid patterns and byte classes are rejected", "[bpe]") {
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(
          TEXTS, {}, {.wordSplitting = wdym::PatternSplitting{.wordPatterns = {"(unclosed"}}}
      ),
      std::invalid_argument,
      Catch::Matchers::Message(
          "the word pattern \"(unclosed\" is invalid at byte 9: missing closing parenthesis"
      )
  );
  REQUIRE_THROWS_MATCHES(
      BytePairEncoding::train(
          TEXTS,
          {.characterClasses = wdym::digitCharacterClasses(wdym::CharacterMerging::Never)},
          {.symbolUnit = wdym::SymbolUnit::Byte}
      ),
      std::invalid_argument,
      Catch::Matchers::Message("characterClasses don't work with SymbolUnit::Byte")
  );
}
