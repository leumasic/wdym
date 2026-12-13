#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include "cached_sentencepiece_lite.h"
#include "sentencepiece_lite.h"

using Clock = std::chrono::steady_clock;
using sentencepiece::lite::CachedSentencePieceLite;
using sentencepiece::lite::SentencePieceLiteProcessor;
using sentencepiece::lite::StatusCode;
using sentencepiece::lite::TokenCache;

std::vector<std::string> readLines(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  std::vector<std::string> lines;

  for (std::string line; std::getline(file, line);)
    lines.push_back(line);

  return lines;
}

int main(int argc, char** argv) {
  if (argc != 5) {
    std::cerr << "usage: encode_lite <model.spm.fb> <test file> <model> <repeats>\n";
    return 1;
  }

  std::ifstream modelFile(argv[1], std::ios::binary);
  const std::string model((std::istreambuf_iterator<char>(modelFile)), std::istreambuf_iterator<char>());
  const SentencePieceLiteProcessor processor(model);
  if (processor.status() != StatusCode::kOk) {
    std::cerr << "could not load " << argv[1] << "\n";
    return 1;
  }

  const std::vector<std::string> lines = readLines(argv[2]);
  const std::string modelName = argv[3];
  const int repeats = std::stoi(argv[4]);

  std::size_t byteCount = 0;
  for (const std::string& line : lines)
    byteCount += line.size();

  const auto benchmarkEncoding = [&](bool useCache) {
    double bestSeconds = std::numeric_limits<double>::infinity();
    std::size_t tokenCount = 0;
    std::vector<int> tokenIds;

    for (int repeat = 0; repeat < repeats; ++repeat) {
      TokenCache cache;
      tokenCount = 0;

      const auto start = Clock::now();
      for (const std::string& line : lines) {
        tokenIds.clear();
        if (useCache)
          CachedSentencePieceLite::Encode(processor, cache, line, &tokenIds);
        else
          processor.Encode(line, &tokenIds);

        tokenCount += tokenIds.size();
      }

      bestSeconds =
          std::min(bestSeconds, std::chrono::duration<double>(Clock::now() - start).count());
    }

    std::cout << R"({"benchmark": "encode", "api": "c++", "library": "sentencepiece-lite", "model": ")"
              << modelName << R"(", "cache": )" << (useCache ? "true" : "false")
              << R"(, "tokens": )" << tokenCount << R"(, "megabytes_per_second": )"
              << byteCount / bestSeconds / 1e6 << "}\n";
  };

  benchmarkEncoding(false);
  benchmarkEncoding(true);
}
