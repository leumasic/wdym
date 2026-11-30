module wdym;

import std.compat;
import :double_array_trie;
import :normalization;
import :unicode_data;
import :utf8;

namespace {
struct ReplacementRuleMatch {
  size_t position;
  size_t inputSize;
  std::string_view output;
};

std::string_view getRuleOutput(const wdym::CompiledNormalizationStep& step, size_t ruleIndex) {
  const uint32_t outputStart = step.outputOffsets[ruleIndex];
  return std::string_view(step.outputs)
      .substr(outputStart, step.outputOffsets[ruleIndex + 1] - outputStart);
}

std::optional<ReplacementRuleMatch> getReplacementRuleMatch(
    std::string_view text,
    size_t position,
    const wdym::CompiledNormalizationStep& step
) {
  while (position < text.size()) {
    const auto longestInputMatch =
        wdym::getLongestPrefixMatch(step.trieUnits, text.substr(position));

    if (longestInputMatch.has_value())
      return ReplacementRuleMatch{
          .position = position,
          .inputSize = longestInputMatch->prefixSize,
          .output = getRuleOutput(step, longestInputMatch->keyIndex),
      };

    ++position;
  }

  return std::nullopt;
}

bool tryReplacingRuleMatches(
    std::string_view text,
    const wdym::CompiledNormalizationStep& step,
    std::string& normalizedBuffer
) {
  if (step.trieUnits.empty())
    return false;

  normalizedBuffer.clear();
  size_t nextCopyPosition = 0;

  while (const auto replacementRuleMatch = getReplacementRuleMatch(text, nextCopyPosition, step)) {
    normalizedBuffer.append(
        text.substr(nextCopyPosition, replacementRuleMatch->position - nextCopyPosition)
    );
    normalizedBuffer.append(replacementRuleMatch->output);

    nextCopyPosition = replacementRuleMatch->position + replacementRuleMatch->inputSize;
  }

  if (nextCopyPosition == 0)
    return false;

  normalizedBuffer.append(text.substr(nextCopyPosition));
  return true;
}

std::optional<uint8_t> getCombiningClass(
    std::span<const wdym::CodePointCombiningClass> codePointCombiningClasses,
    char32_t codePoint
) {
  const auto it = std::ranges::lower_bound(
      codePointCombiningClasses, codePoint, {}, &wdym::CodePointCombiningClass::codePoint
  );
  if (it == codePointCombiningClasses.end() || it->codePoint != codePoint)
    return std::nullopt;

  return it->combiningClass;
}

std::pair<char32_t, char32_t> getSecondAndFirstCodePoints(
    const wdym::CodePointComposition& composition
) {
  return {composition.secondCodePoint, composition.firstCodePoint};
}

std::optional<char32_t> getComposedCodePoint(
    std::span<const wdym::CodePointComposition> codePointCompositions,
    char32_t firstCodePoint,
    char32_t secondCodePoint
) {
  const auto secondAndFirstCodePoints = std::pair(secondCodePoint, firstCodePoint);
  const auto it = std::ranges::lower_bound(
      codePointCompositions, secondAndFirstCodePoints, {}, getSecondAndFirstCodePoints
  );
  if (it == codePointCompositions.end() ||
      getSecondAndFirstCodePoints(*it) != secondAndFirstCodePoints)
    return std::nullopt;

  return it->composedCodePoint;
}

bool tryOrderingAndComposingCharacters(
    std::string_view text,
    const wdym::CompiledNormalizationStep& step,
    std::string& normalizedBuffer
) {
  if (step.codePointCombiningClasses.empty() && step.codePointCompositions.empty())
    return false;

  normalizedBuffer.clear();
  std::optional<char32_t> segmentStarter;
  std::vector<wdym::CodePointCombiningClass> segmentMarks;

  const auto composeMarksIntoStarter = [&] {
    if (!segmentStarter.has_value())
      return;

    std::vector<wdym::CodePointCombiningClass> uncomposedMarks;
    for (const wdym::CodePointCombiningClass mark : segmentMarks) {
      // Composing a mark past an uncomposed mark of the same class would swap their visible order.
      // https://www.unicode.org/versions/Unicode16.0.0/core-spec/chapter-3/#G49610
      const bool isCompositionBlocked =
          !uncomposedMarks.empty() && uncomposedMarks.back().combiningClass >= mark.combiningClass;
      const auto composedCodePoint =
          isCompositionBlocked
              ? std::nullopt
              : getComposedCodePoint(step.codePointCompositions, *segmentStarter, mark.codePoint);

      if (composedCodePoint.has_value())
        segmentStarter = *composedCodePoint;
      else
        uncomposedMarks.push_back(mark);
    }

    segmentMarks = std::move(uncomposedMarks);
  };

  const auto appendSegment = [&] {
    if (segmentStarter.has_value())
      wdym::appendCodePointToText(*segmentStarter, normalizedBuffer);

    for (const wdym::CodePointCombiningClass& mark : segmentMarks)
      wdym::appendCodePointToText(mark.codePoint, normalizedBuffer);

    segmentStarter.reset();
    segmentMarks.clear();
  };

  const bool canCopyAsciiRuns = (step.codePointCombiningClasses.empty() ||
                                 step.codePointCombiningClasses.front().codePoint >= 0x80) &&
                                (step.codePointCompositions.empty() ||
                                 step.codePointCompositions.front().secondCodePoint >= 0x80);

  while (!text.empty()) {
    if (canCopyAsciiRuns && wdym::isAsciiByte(text.front())) {
      const size_t asciiRunSize = wdym::findNonAsciiPosition(text, 0);
      composeMarksIntoStarter();
      appendSegment();
      normalizedBuffer.append(text.substr(0, asciiRunSize - 1));
      segmentStarter = static_cast<unsigned char>(text[asciiRunSize - 1]);
      text.remove_prefix(asciiRunSize);
      continue;
    }

    const auto sequenceValidity = wdym::checkUtf8SequenceValidity(text);
    if (!sequenceValidity.isValid) {
      composeMarksIntoStarter();
      appendSegment();
      normalizedBuffer.push_back(text.front());
      text.remove_prefix(1);
      continue;
    }

    const char32_t codePoint =
        wdym::getCodePointOfCharacter(text.substr(0, sequenceValidity.validLength));
    text.remove_prefix(sequenceValidity.validLength);

    if (const auto combiningClass = getCombiningClass(step.codePointCombiningClasses, codePoint)) {
      segmentMarks.insert(
          std::ranges::upper_bound(
              segmentMarks, *combiningClass, {}, &wdym::CodePointCombiningClass::combiningClass
          ),
          wdym::CodePointCombiningClass{.codePoint = codePoint, .combiningClass = *combiningClass}
      );
      continue;
    }

    composeMarksIntoStarter();
    const auto composedCodePoint =
        segmentStarter.has_value() && segmentMarks.empty()
            ? getComposedCodePoint(step.codePointCompositions, *segmentStarter, codePoint)
            : std::nullopt;

    if (composedCodePoint.has_value())
      segmentStarter = *composedCodePoint;
    else {
      appendSegment();
      segmentStarter = codePoint;
    }
  }

  composeMarksIntoStarter();
  appendSegment();

  return true;
}

wdym::CompiledNormalizationStep compileNormalizationStep(const wdym::NormalizationStep& step) {
  wdym::CompiledNormalizationStep compiledStep;
  compiledStep.name = step.name;

  for (const auto& [character, combiningClass] : step.characterToCombiningClass)
    compiledStep.codePointCombiningClasses.push_back({
        .codePoint = wdym::getCodePointOfCharacter(character),
        .combiningClass = combiningClass,
    });
  // Sorting is crucial for binary search in getCombiningClass
  std::ranges::sort(
      compiledStep.codePointCombiningClasses, {}, &wdym::CodePointCombiningClass::codePoint
  );

  for (const auto& [characterPair, composedCharacter] : step.characterPairToComposedCharacter) {
    const std::string_view firstCharacter = wdym::getNextCharacter(characterPair);
    compiledStep.codePointCompositions.push_back({
        .firstCodePoint = wdym::getCodePointOfCharacter(firstCharacter),
        .secondCodePoint = wdym::getCodePointOfCharacter(
            std::string_view(characterPair).substr(firstCharacter.size())
        ),
        .composedCodePoint = wdym::getCodePointOfCharacter(composedCharacter),
    });
  }
  // Sorting is crucial for binary search in getComposedCodePoint
  std::ranges::sort(compiledStep.codePointCompositions, {}, getSecondAndFirstCodePoints);

  if (step.rules.empty())
    return compiledStep;

  // Darts requires its keys sorted in byte order to build the trie
  // See https://github.com/s-yata/darts-clone/blob/master/doc/en/Interface.md#build-dictionary
  auto sortedRules = step.rules;
  std::ranges::sort(sortedRules, {}, &wdym::ReplacementRule::input);

  compiledStep.outputOffsets.push_back(0);

  for (const wdym::ReplacementRule& rule : sortedRules) {
    compiledStep.outputs.append(rule.output);
    compiledStep.outputOffsets.push_back(static_cast<uint32_t>(compiledStep.outputs.size()));
  }

  compiledStep.trieUnits =
      wdym::buildTrieUnits(sortedRules | std::views::transform(&wdym::ReplacementRule::input));

  return compiledStep;
}

std::vector<wdym::CompiledNormalizationStep> compileNormalizationSteps(
    const std::vector<wdym::NormalizationStep>& steps
) {
  std::vector<wdym::CompiledNormalizationStep> compiledSteps;
  compiledSteps.reserve(steps.size());

  for (size_t stepIndex = 0; stepIndex < steps.size(); ++stepIndex) {
    const wdym::NormalizationStep& step = steps[stepIndex];

    const std::string stepDescription =
        step.name.empty() ? std::format("normalization step {}", stepIndex)
                          : std::format("normalization step {} ({:?})", stepIndex, step.name);

    std::unordered_set<std::string_view> inputs;

    for (const auto& rule : step.rules) {
      if (rule.input.empty())
        throw std::invalid_argument(
            std::format("{} has a rule with an empty input", stepDescription)
        );

      if (rule.input.contains('\0'))
        throw std::invalid_argument(
            std::format(
                "{} has a rule input {:?} that contains disallowed U+0000",
                stepDescription,
                rule.input
            )
        );

      if (!wdym::isValidUtf8(rule.input))
        throw std::invalid_argument(
            std::format(
                "{} has a rule input {:?} that is not valid UTF-8", stepDescription, rule.input
            )
        );

      if (rule.input == rule.output)
        throw std::invalid_argument(
            std::format("{} has a rule that maps {:?} to itself", stepDescription, rule.input)
        );

      if (!inputs.insert(rule.input).second)
        throw std::invalid_argument(
            std::format("{} has more than one rule with input {:?}", stepDescription, rule.input)
        );
    }

    for (const auto& [character, combiningClass] : step.characterToCombiningClass) {
      if (!wdym::isValidUtf8(character) || wdym::getCharacterCount(character) != 1)
        throw std::invalid_argument(
            std::format(
                "{} has a characterToCombiningClass key {:?} that is not one character",
                stepDescription,
                character
            )
        );

      if (combiningClass == 0)
        throw std::invalid_argument(
            std::format(
                "{} has a characterToCombiningClass key {:?} with disallowed combining class 0",
                stepDescription,
                character
            )
        );
    }

    for (const auto& [characterPair, composedCharacter] : step.characterPairToComposedCharacter) {
      if (!wdym::isValidUtf8(characterPair) || wdym::getCharacterCount(characterPair) != 2)
        throw std::invalid_argument(
            std::format(
                "{} has a characterPairToComposedCharacter key {:?} that is not two characters",
                stepDescription,
                characterPair
            )
        );

      if (!wdym::isValidUtf8(composedCharacter) || wdym::getCharacterCount(composedCharacter) != 1)
        throw std::invalid_argument(
            std::format(
                "{} has a characterPairToComposedCharacter value {:?} that is not one character",
                stepDescription,
                composedCharacter
            )
        );
    }

    compiledSteps.push_back(compileNormalizationStep(step));
  }

  return compiledSteps;
}

// Hangul is the Korean alphabet. Unicode only defines the canonical decomposition of Hangul
// letters, called jamo, in a formulaic way. Hence, we have to use that formula to recreate those
// decompositions. See below a brief primer of Hangul and Jamo
//
// As mentioned, Hangul letters are called jamo. This includes consonants like ㄱ (g/k), ㄴ (n) and
// ㅎ (h), and vowels like ㅏ (a) and ㅡ (eu). Letters are used to compose syllables, which are
// square blocks:
//
// ┌───────────┬───────────────────┬─────────┬────────────────────┐
// │   Block   │ Leading consonant │  Vowel  │ Trailing consonant │
// ├───────────┼───────────────────┼─────────┼────────────────────┤
// │ 한 (han)  │ ㅎ (h)            │ ㅏ (a)  │ ㄴ (n)             │
// ├───────────┼───────────────────┼─────────┼────────────────────┤
// │ 글 (geul) │ ㄱ (g)            │ ㅡ (eu) │ ㄹ (l)             │
// ├───────────┼───────────────────┼─────────┼────────────────────┤
// │ 가 (ga)   │ ㄱ (g)            │ ㅏ (a)  │ none               │
// └───────────┴───────────────────┴─────────┴────────────────────┘
//
// // So "한글" (the word Hangul itself) is two blocks made of six jamo. Every block has a leading
// consonant and a vowel. The trailing consonant, however, is optional.
//
// Hangul and jamo (Unicode Standard, Section 18.6):
// https://www.unicode.org/versions/Unicode16.0.0/core-spec/chapter-18/#G31028
// The decomposition formula (Unicode Standard, Section 3.12):
// https://www.unicode.org/versions/Unicode16.0.0/core-spec/chapter-3/#G24646
constexpr char32_t FIRST_HANGUL_SYLLABLE = 0xAC00;
constexpr char32_t FIRST_HANGUL_LEADING_CONSONANT = 0x1100;
constexpr char32_t LAST_HANGUL_LEADING_CONSONANT = 0x1112;
constexpr char32_t FIRST_HANGUL_VOWEL = 0x1161;
constexpr char32_t LAST_HANGUL_VOWEL = 0x1175;
constexpr char32_t FIRST_HANGUL_TRAILING_CONSONANT = 0x11A8;
constexpr char32_t LAST_HANGUL_TRAILING_CONSONANT = 0x11C2;

struct HangulSyllable {
  char32_t codePoint;
  char32_t leadingConsonant;
  char32_t vowel;
  std::optional<char32_t> trailingConsonant;
  char32_t leadingConsonantAndVowelSyllable;
};

std::vector<HangulSyllable> getHangulSyllables() {
  std::vector<HangulSyllable> syllables;
  char32_t codePoint = FIRST_HANGUL_SYLLABLE;

  for (
      char32_t leadingConsonant = FIRST_HANGUL_LEADING_CONSONANT;
      leadingConsonant <= LAST_HANGUL_LEADING_CONSONANT;
      ++leadingConsonant
  )
    for (char32_t vowel = FIRST_HANGUL_VOWEL; vowel <= LAST_HANGUL_VOWEL; ++vowel) {
      const char32_t leadingConsonantAndVowelSyllable = codePoint;
      syllables.push_back({
          .codePoint = codePoint,
          .leadingConsonant = leadingConsonant,
          .vowel = vowel,
          .trailingConsonant = std::nullopt,
          .leadingConsonantAndVowelSyllable = leadingConsonantAndVowelSyllable,
      });
      ++codePoint;

      for (
          char32_t trailingConsonant = FIRST_HANGUL_TRAILING_CONSONANT;
          trailingConsonant <= LAST_HANGUL_TRAILING_CONSONANT;
          ++trailingConsonant
      ) {
        syllables.push_back({
            .codePoint = codePoint,
            .leadingConsonant = leadingConsonant,
            .vowel = vowel,
            .trailingConsonant = trailingConsonant,
            .leadingConsonantAndVowelSyllable = leadingConsonantAndVowelSyllable,
        });
        ++codePoint;
      }
    }

  return syllables;
}

wdym::NormalizationStep getDecompositionStep(
    std::string name,
    std::span<const wdym::CodePointMapping> decompositions
) {
  wdym::NormalizationStep step{.name = std::move(name)};

  for (const auto& [codePoint, decomposition] : decompositions)
    step.rules.push_back(
        {.input = wdym::getTextOfCodePoint(codePoint),
         .output = wdym::getTextOfCodePoints(decomposition)}
    );

  for (const HangulSyllable& syllable : getHangulSyllables()) {
    std::string decomposition = wdym::getTextOfCodePoint(syllable.leadingConsonant) +
                                wdym::getTextOfCodePoint(syllable.vowel);
    if (syllable.trailingConsonant.has_value())
      decomposition += wdym::getTextOfCodePoint(*syllable.trailingConsonant);

    step.rules.push_back(
        {.input = wdym::getTextOfCodePoint(syllable.codePoint), .output = decomposition}
    );
  }

  for (const auto& [codePoint, combiningClass] : wdym::COMBINING_CLASSES)
    step.characterToCombiningClass.emplace(wdym::getTextOfCodePoint(codePoint), combiningClass);

  return step;
}

void addCompositions(wdym::NormalizationStep& step) {
  for (
      const auto& [firstCodePoint, secondCodePoint, composedCodePoint] :
      wdym::CANONICAL_COMPOSITIONS
  )
    step.characterPairToComposedCharacter.emplace(
        wdym::getTextOfCodePoint(firstCodePoint) + wdym::getTextOfCodePoint(secondCodePoint),
        wdym::getTextOfCodePoint(composedCodePoint)
    );

  for (const HangulSyllable& syllable : getHangulSyllables()) {
    if (syllable.trailingConsonant.has_value())
      step.characterPairToComposedCharacter.emplace(
          wdym::getTextOfCodePoint(syllable.leadingConsonantAndVowelSyllable) +
              wdym::getTextOfCodePoint(*syllable.trailingConsonant),
          wdym::getTextOfCodePoint(syllable.codePoint)
      );
    else
      step.characterPairToComposedCharacter.emplace(
          wdym::getTextOfCodePoint(syllable.leadingConsonant) +
              wdym::getTextOfCodePoint(syllable.vowel),
          wdym::getTextOfCodePoint(syllable.codePoint)
      );
  }
}
}  // namespace

wdym::Normalizer::Normalizer(const NormalizationSettings& settings)
    : Normalizer(
          compileNormalizationSteps(settings.steps),
          settings.invalidUtf8Fallback,
          settings.invalidUtf8ReplacementUnit
      ) {}

wdym::Normalizer::Normalizer(
    std::vector<CompiledNormalizationStep> compiledSteps,
    InvalidUtf8Fallback fallback,
    InvalidUtf8ReplacementUnit replacementUnit
)
    : invalidUtf8Fallback(std::move(fallback)),
      invalidUtf8ReplacementUnit(replacementUnit),
      steps(std::move(compiledSteps)) {
  if (const auto* replacement = std::get_if<std::string>(&invalidUtf8Fallback);
      replacement != nullptr && !isValidUtf8(*replacement))
    throw std::invalid_argument(
        std::format("invalidUtf8Fallback {:?} is not valid UTF-8", *replacement)
    );

  for (const CompiledNormalizationStep& step : steps) {
    if (!isValidUtf8(step.name))
      throw std::invalid_argument(
          std::format("normalization step has a name {:?} that is not valid UTF-8", step.name)
      );

    if (!std::ranges::all_of(
            step.codePointCombiningClasses,
            isUtf8EncodableCodePoint,
            &CodePointCombiningClass::codePoint
        ) ||
        std::ranges::contains(
            step.codePointCombiningClasses, 0, &CodePointCombiningClass::combiningClass
        ) ||
        std::ranges::adjacent_find(
            step.codePointCombiningClasses,
            std::ranges::greater_equal{},
            &CodePointCombiningClass::codePoint
        ) != step.codePointCombiningClasses.end())
      throw std::invalid_argument(
          std::format("normalization step {:?} has inconsistent combining classes", step.name)
      );

    if (!std::ranges::all_of(
            step.codePointCompositions,
            isUtf8EncodableCodePoint,
            &CodePointComposition::firstCodePoint
        ) ||
        !std::ranges::all_of(
            step.codePointCompositions,
            isUtf8EncodableCodePoint,
            &CodePointComposition::secondCodePoint
        ) ||
        !std::ranges::all_of(
            step.codePointCompositions,
            isUtf8EncodableCodePoint,
            &CodePointComposition::composedCodePoint
        ) ||
        std::ranges::adjacent_find(
            step.codePointCompositions, std::ranges::greater_equal{}, getSecondAndFirstCodePoints
        ) != step.codePointCompositions.end())
      throw std::invalid_argument(
          std::format("normalization step {:?} has inconsistent compositions", step.name)
      );

    if (step.trieUnits.empty()) {
      if (!step.outputs.empty() || !step.outputOffsets.empty())
        throw std::invalid_argument(
            std::format("normalization step {:?} has outputs but no trie", step.name)
        );

      continue;
    }

    if (step.outputOffsets.size() < 2 ||
        step.outputOffsets.front() != 0 ||
        step.outputOffsets.back() != step.outputs.size() ||
        !std::ranges::is_sorted(step.outputOffsets))
      throw std::invalid_argument(
          std::format("normalization step {:?} has inconsistent output offsets", step.name)
      );

    for (size_t ruleIndex = 0; ruleIndex + 1 < step.outputOffsets.size(); ++ruleIndex)
      if (const auto output = getRuleOutput(step, ruleIndex); !isValidUtf8(output))
        throw std::invalid_argument(
            std::format(
                "normalization step {:?} has a rule output {:?} that is not valid UTF-8",
                step.name,
                output
            )
        );

    if (!isValidTrie(step.trieUnits, step.outputOffsets.size() - 1))
      throw std::invalid_argument(
          std::format("normalization step {:?} has a malformed trie", step.name)
      );
  }
}

std::string_view wdym::Normalizer::normalize(std::string_view text, std::string& buffer) const {
  const auto* invalidUtf8Replacement = std::get_if<std::string>(&invalidUtf8Fallback);
  std::string_view normalizedText =
      invalidUtf8Replacement != nullptr &&
              tryReplacingInvalidUtf8(
                  text, *invalidUtf8Replacement, invalidUtf8ReplacementUnit, buffer
              )
          ? std::string_view(buffer)
          : text;
  std::string stepOutputBuffer;

  for (const CompiledNormalizationStep& step : steps) {
    if (tryReplacingRuleMatches(normalizedText, step, stepOutputBuffer)) {
      buffer.swap(stepOutputBuffer);
      normalizedText = buffer;
    }

    if (tryOrderingAndComposingCharacters(normalizedText, step, stepOutputBuffer)) {
      buffer.swap(stepOutputBuffer);
      normalizedText = buffer;
    }
  }

  return normalizedText;
}

wdym::NormalizationStep wdym::NormalizationStep::getNfd() {
  return getDecompositionStep("NFD", CANONICAL_DECOMPOSITIONS);
}

wdym::NormalizationStep wdym::NormalizationStep::getNfc() {
  NormalizationStep step = getDecompositionStep("NFC", CANONICAL_DECOMPOSITIONS);
  addCompositions(step);
  return step;
}

wdym::NormalizationStep wdym::NormalizationStep::getNfkd() {
  return getDecompositionStep("NFKD", COMPATIBILITY_DECOMPOSITIONS);
}

wdym::NormalizationStep wdym::NormalizationStep::getNfkc() {
  NormalizationStep step = getDecompositionStep("NFKC", COMPATIBILITY_DECOMPOSITIONS);
  addCompositions(step);
  return step;
}

wdym::NormalizationStep wdym::NormalizationStep::getLowercase() {
  NormalizationStep step{.name = "lowercase"};

  for (const auto& [codePoint, lowercase] : LOWERCASE_MAPPINGS)
    step.rules.push_back(
        {.input = getTextOfCodePoint(codePoint), .output = getTextOfCodePoints(lowercase)}
    );

  return step;
}

wdym::NormalizationStep wdym::NormalizationStep::getNonspacingMarkRemoval() {
  NormalizationStep step{.name = "nonspacing mark removal"};

  for (const char32_t codePoint : NONSPACING_MARKS)
    step.rules.push_back({.input = getTextOfCodePoint(codePoint), .output = ""});

  return step;
}
