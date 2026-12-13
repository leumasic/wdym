module;

#include "tokenizer_generated.h"

module wdym:tokenizer_file;

import std.compat;
import :normalization;

namespace wdym {
static_assert(
    std::endian::native == std::endian::little,
    "FlatBuffers vectors are read in place, which requires a little-endian machine"
);

std::string_view toStringView(const flatbuffers::String* text) {
  return text == nullptr ? std::string_view() : text->string_view();
}

std::string_view toStringView(const flatbuffers::Vector<uint8_t>* bytes) {
  return bytes == nullptr
             ? std::string_view()
             : std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size());
}

std::span<const uint32_t> toSpan(const flatbuffers::Vector<uint32_t>* values) {
  return values == nullptr ? std::span<const uint32_t>()
                           : std::span<const uint32_t>(values->data(), values->size());
}

std::vector<std::byte> finishTokenizerFile(
    flatbuffers::FlatBufferBuilder& builder,
    const Normalizer& normalizer,
    schema::Model modelType,
    flatbuffers::Offset<void> model
) {
  std::vector<flatbuffers::Offset<schema::NormalizationStep>> normalizationSteps;
  for (const CompiledNormalizationStep& step : normalizer.steps) {
    std::vector<schema::CodePointCombiningClass> codePointCombiningClasses;
    for (const CodePointCombiningClass& codePointCombiningClass : step.codePointCombiningClasses)
      codePointCombiningClasses.emplace_back(
          codePointCombiningClass.codePoint, codePointCombiningClass.combiningClass
      );

    std::vector<schema::CodePointComposition> codePointCompositions;
    for (const CodePointComposition& codePointComposition : step.codePointCompositions)
      codePointCompositions.emplace_back(
          codePointComposition.firstCodePoint,
          codePointComposition.secondCodePoint,
          codePointComposition.composedCodePoint
      );

    normalizationSteps.push_back(
        schema::CreateNormalizationStep(
            builder,
            builder.CreateString(step.name),
            builder.CreateVector(step.trieUnits),
            builder.CreateString(step.outputs),
            builder.CreateVector(step.outputOffsets),
            builder.CreateVectorOfStructs(codePointCombiningClasses),
            builder.CreateVectorOfStructs(codePointCompositions)
        )
    );
  }

  flatbuffers::Offset<flatbuffers::String> invalidUtf8Replacement;
  if (const auto* replacement = std::get_if<std::string>(&normalizer.invalidUtf8Fallback))
    invalidUtf8Replacement = builder.CreateString(*replacement);

  const auto normalizerTable = schema::CreateNormalizer(
      builder,
      invalidUtf8Replacement,
      builder.CreateVector(normalizationSteps),
      static_cast<schema::InvalidUtf8ReplacementUnit>(normalizer.invalidUtf8ReplacementUnit)
  );
  schema::FinishTokenizerBuffer(
      builder, schema::CreateTokenizer(builder, normalizerTable, modelType, model)
  );

  const auto* buffer = reinterpret_cast<const std::byte*>(builder.GetBufferPointer());
  return std::vector<std::byte>(buffer, buffer + builder.GetSize());
}

const schema::Tokenizer& getVerifiedTokenizerFile(std::span<const std::byte> alignedBytes) {
  const auto* buffer = reinterpret_cast<const uint8_t*>(alignedBytes.data());
  if (alignedBytes.size() < 2 * sizeof(flatbuffers::uoffset_t) ||
      !schema::TokenizerBufferHasIdentifier(buffer))
    throw std::invalid_argument("the bytes are not a wdym tokenizer file");

  flatbuffers::Verifier verifier(buffer, alignedBytes.size());
  if (!schema::VerifyTokenizerBuffer(verifier))
    throw std::invalid_argument("the tokenizer file is corrupted");

  return *schema::GetTokenizer(buffer);
}

InvalidUtf8ReplacementUnit toInvalidUtf8ReplacementUnit(schema::InvalidUtf8ReplacementUnit unit) {
  if (unit > schema::InvalidUtf8ReplacementUnit::MAX)
    throw std::invalid_argument("the tokenizer file has an unknown invalidUtf8ReplacementUnit");

  return static_cast<InvalidUtf8ReplacementUnit>(unit);
}

Normalizer readNormalizer(const schema::Tokenizer& tokenizer) {
  std::vector<CompiledNormalizationStep> normalizationSteps;
  InvalidUtf8Fallback invalidUtf8Fallback = KeepInvalidUtf8{};
  InvalidUtf8ReplacementUnit invalidUtf8ReplacementUnit =
      InvalidUtf8ReplacementUnit::InvalidSequence;

  if (const schema::Normalizer* normalizerTable = tokenizer.normalizer()) {
    if (const flatbuffers::String* replacement = normalizerTable->invalid_utf8_fallback())
      invalidUtf8Fallback = std::string(replacement->string_view());

    invalidUtf8ReplacementUnit =
        toInvalidUtf8ReplacementUnit(normalizerTable->invalid_utf8_replacement_unit());

    if (normalizerTable->steps() != nullptr)
      for (const schema::NormalizationStep* step : *normalizerTable->steps()) {
        std::vector<CodePointCombiningClass> codePointCombiningClasses;
        if (step->code_point_combining_classes() != nullptr)
          for (
              const schema::CodePointCombiningClass* codePointCombiningClass :
              *step->code_point_combining_classes()
          )
            codePointCombiningClasses.push_back({
                .codePoint = codePointCombiningClass->code_point(),
                .combiningClass = codePointCombiningClass->combining_class(),
            });

        std::vector<CodePointComposition> codePointCompositions;
        if (step->code_point_compositions() != nullptr)
          for (
              const schema::CodePointComposition* codePointComposition :
              *step->code_point_compositions()
          )
            codePointCompositions.push_back({
                .firstCodePoint = codePointComposition->first_code_point(),
                .secondCodePoint = codePointComposition->second_code_point(),
                .composedCodePoint = codePointComposition->composed_code_point(),
            });

        normalizationSteps.push_back({
            .name = std::string(toStringView(step->name())),
            .trieUnits = std::ranges::to<std::vector>(toSpan(step->trie_units())),
            .outputs = std::string(toStringView(step->outputs())),
            .outputOffsets = std::ranges::to<std::vector>(toSpan(step->output_offsets())),
            .codePointCombiningClasses = std::move(codePointCombiningClasses),
            .codePointCompositions = std::move(codePointCompositions),
        });
      }
  }

  return Normalizer(
      std::move(normalizationSteps), std::move(invalidUtf8Fallback), invalidUtf8ReplacementUnit
  );
}
}  // namespace wdym
