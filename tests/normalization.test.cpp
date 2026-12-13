#include <catch2/catch_test_macros.hpp>

import std;
import wdym;

std::string normalize(const wdym::NormalizationSettings& normalization, std::string_view text) {
  std::string buffer;
  return std::string(wdym::Normalizer(normalization).normalize(text, buffer));
}

TEST_CASE("normalization applies replacement rules", "[normalization]") {
  const wdym::NormalizationSettings normalization{
      .steps = {
          wdym::NormalizationStep{.name = "lowercase", .rules = {{.input = "T", .output = "t"}}}
      },
  };

  REQUIRE(normalize(normalization, "The dog") == "the dog");
}

TEST_CASE("kept invalid UTF-8 passes through normalization unchanged", "[normalization]") {
  REQUIRE(
      normalize(
          {.invalidUtf8Fallback = wdym::KeepInvalidUtf8{},
           .steps = {{.name = "lowercase", .rules = {{.input = "T", .output = "t"}}}}},
          "\xE0The dog"
      ) == "\xE0the dog"
  );
  REQUIRE(
      normalize(
          {.invalidUtf8Fallback = wdym::KeepInvalidUtf8{},
           .steps = {wdym::NormalizationStep::getNfc()}},
          "e\u0301\xE0\u0301"
      ) == "\u00E9\xE0\u0301"
  );
}

TEST_CASE("normalization applies Unicode normalization forms", "[normalization]") {
  REQUIRE(
      normalize({.steps = {wdym::NormalizationStep::getNfc()}}, "cafe\u0301 a\u0301\u0323") ==
      "caf\u00E9 \u1EA1\u0301"
  );
  REQUIRE(normalize({.steps = {wdym::NormalizationStep::getNfd()}}, "caf\u00E9") == "cafe\u0301");
  REQUIRE(
      normalize({.steps = {wdym::NormalizationStep::getNfkc()}}, "\uFB01ne e\u0301") ==
      "fine \u00E9"
  );
  REQUIRE(
      normalize({.steps = {wdym::NormalizationStep::getNfkd()}}, "\uFB01ne \u00E9") ==
      "fine e\u0301"
  );
  REQUIRE(
      normalize({.steps = {wdym::NormalizationStep::getNfd()}}, "\uAC01") == "\u1100\u1161\u11A8"
  );
  REQUIRE(
      normalize(
          {.steps = {wdym::NormalizationStep::getNfc()}}, "\u1100\u1161\u11A8 \uAC00\u11A8"
      ) == "\uAC01 \uAC01"
  );
}

TEST_CASE(
    "normalization steps order and compose characters from their own tables",
    "[normalization]"
) {
  const wdym::NormalizationStep step{
      .name = "custom",
      .characterToCombiningClass = {{"1", 2}, {"2", 1}, {"3", 1}},
      .characterPairToComposedCharacter = {{"a2", "b"}},
  };

  REQUIRE(normalize({.steps = {step}}, "a12") == "b1");
  REQUIRE(normalize({.steps = {step}}, "a32") == "a32");
}

TEST_CASE("built-in steps lowercase and remove nonspacing marks", "[normalization]") {
  const wdym::NormalizationSettings normalization{
      .steps = {
          wdym::NormalizationStep::getNfd(),
          wdym::NormalizationStep::getNonspacingMarkRemoval(),
          wdym::NormalizationStep::getLowercase(),
      },
  };

  REQUIRE(
      normalize(normalization, "\u00C9LAN \u0394\u0388\u039B\u03A4\u0391") ==
      "elan \u03B4\u03B5\u03BB\u03C4\u03B1"
  );
}

TEST_CASE("invalid UTF-8 can be replaced byte by byte", "[normalization]") {
  const wdym::NormalizationSettings perByteReplacement{
      .invalidUtf8ReplacementUnit = wdym::InvalidUtf8ReplacementUnit::InvalidByte
  };

  REQUIRE(normalize({}, "\xE2\x96") == "\uFFFD");
  REQUIRE(normalize(perByteReplacement, "\xE2\x96") == "\uFFFD\uFFFD");
}
