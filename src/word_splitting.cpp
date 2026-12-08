module;

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

module wdym;

import std;
import :utf8;
import :word_splitting;

struct wdym::WordPattern::CompiledPattern {
  std::unique_ptr<pcre2_code, decltype(&pcre2_code_free)> code;
};

namespace {
std::string getErrorMessage(int errorCode) {
  std::array<PCRE2_UCHAR, 256> message{};
  pcre2_get_error_message(errorCode, message.data(), message.size());
  return reinterpret_cast<const char*>(message.data());
}

pcre2_match_data* getThreadMatchData() {
  thread_local const std::unique_ptr<pcre2_match_data, decltype(&pcre2_match_data_free)> matchData(
      pcre2_match_data_create(1, nullptr), &pcre2_match_data_free
  );
  return matchData.get();
}
}  // namespace

wdym::WordPattern::WordPattern(const std::string& pattern) {
  int errorCode = 0;
  PCRE2_SIZE errorOffset = 0;
  // https://github.com/PCRE2Project/pcre2/blob/pcre2-10.49/doc/html/pcre2_compile.html
  pcre2_code* code = pcre2_compile(
      reinterpret_cast<PCRE2_SPTR>(pattern.data()),
      pattern.size(),
      PCRE2_UTF | PCRE2_UCP | PCRE2_MATCH_INVALID_UTF,
      &errorCode,
      &errorOffset,
      nullptr
  );
  if (code == nullptr)
    throw std::invalid_argument(
        std::format(
            "the word pattern {:?} is invalid at byte {}: {}",
            pattern,
            errorOffset,
            getErrorMessage(errorCode)
        )
    );

  pcre2_jit_compile(code, PCRE2_JIT_COMPLETE);
  compiledPattern_ = std::make_shared<const CompiledPattern>(
      std::unique_ptr<pcre2_code, decltype(&pcre2_code_free)>(code, &pcre2_code_free)
  );
}

std::optional<wdym::PatternMatch> wdym::WordPattern::getNextMatch(
    std::string_view text,
    size_t searchStart
) const {
  pcre2_match_data* matchData = getThreadMatchData();
  const auto* subject = reinterpret_cast<PCRE2_SPTR>(text.data());

  while (searchStart < text.size()) {
    int result = pcre2_match(
        compiledPattern_->code.get(), subject, text.size(), searchStart, 0, matchData, nullptr
    );
    if (result == PCRE2_ERROR_JIT_STACKLIMIT)
      result = pcre2_match(
          compiledPattern_->code.get(),
          subject,
          text.size(),
          searchStart,
          PCRE2_NO_JIT,
          matchData,
          nullptr
      );

    if (result == PCRE2_ERROR_NOMATCH)
      return std::nullopt;

    if (result < 0)
      throw std::runtime_error(std::format("a word pattern failed: {}", getErrorMessage(result)));

    const PCRE2_SIZE* matchBounds = pcre2_get_ovector_pointer(matchData);
    if (matchBounds[1] > matchBounds[0])
      return PatternMatch{.start = matchBounds[0], .end = matchBounds[1]};

    if (matchBounds[1] == text.size())
      return std::nullopt;

    searchStart = matchBounds[1] + getNextCharacter(text.substr(matchBounds[1])).size();
  }

  return std::nullopt;
}
