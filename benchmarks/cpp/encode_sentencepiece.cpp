#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "sentencepiece_processor.h"

using Clock = std::chrono::steady_clock;

std::vector<std::string> readLines(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  std::vector<std::string> lines;

  for (std::string line; std::getline(file, line);)
    lines.push_back(line);

  return lines;
}

int main(int argc, char** argv) {
  if (argc != 5) {
    std::cerr << "usage: encode_sentencepiece <model> <test file> <model name> <repeats>\n";
    return 1;
  }

  sentencepiece::SentencePieceProcessor processor;
  if (const auto status = processor.Load(argv[1]); !status.ok()) {
    std::cerr << "could not load " << argv[1] << ": " << status.ToString() << "\n";
    return 1;
  }

  const std::vector<std::string> lines = readLines(argv[2]);
  const std::string model = argv[3];
  const int repeats = std::stoi(argv[4]);

  std::size_t byteCount = 0;
  for (const std::string& line : lines)
    byteCount += line.size();

  double bestSeconds = std::numeric_limits<double>::infinity();
  std::size_t tokenCount = 0;
  std::vector<int> tokenIds;

  for (int repeat = 0; repeat < repeats; ++repeat) {
    tokenCount = 0;

    const auto start = Clock::now();
    for (const std::string& line : lines) {
      processor.Encode(line, &tokenIds).IgnoreError();
      tokenCount += tokenIds.size();
    }

    bestSeconds =
        std::min(bestSeconds, std::chrono::duration<double>(Clock::now() - start).count());
  }

  std::cout << R"({"benchmark": "encode", "api": "c++", "library": "sentencepiece", "model": ")"
            << model << R"(", "cache": false, "tokens": )" << tokenCount
            << R"(, "megabytes_per_second": )" << byteCount / bestSeconds / 1e6 << "}\n";
}
