import std;
import wdym;

using Clock = std::chrono::steady_clock;

std::vector<std::string> readLines(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  std::vector<std::string> lines;

  for (std::string line; std::getline(file, line);)
    lines.push_back(line);

  return lines;
}

int main(int argc, char** argv) {
  if (argc != 6) {
    std::println(
        std::cerr,
        "usage: encode_wdym <huggingface|sentencepiece> <tokenizer> <test file> <model> <repeats>"
    );
    return 1;
  }

  const auto tokenizer = std::string_view(argv[1]) == "huggingface"
                             ? wdym::BytePairEncoding::loadHuggingFace(argv[2])
                             : wdym::BytePairEncoding::loadSentencePiece(argv[2]);
  const std::vector<std::string> lines = readLines(argv[3]);
  const std::string_view model = argv[4];
  const int repeats = std::stoi(argv[5]);

  std::size_t byteCount = 0;
  for (const std::string& line : lines)
    byteCount += line.size();

  const auto printResult = [&](bool useCache, std::size_t tokenCount, double bestSeconds) {
    std::println(
        R"({{"benchmark": "encode", "api": "c++", "library": "wdym", "model": "{}", "cache": {}, "tokens": {}, "megabytes_per_second": {}}})",
        model,
        useCache,
        tokenCount,
        byteCount / bestSeconds / 1e6
    );
  };

  const auto benchmarkEncoding = [&](bool useCache) {
    double bestSeconds = std::numeric_limits<double>::infinity();
    std::size_t tokenCount = 0;
    std::vector<std::uint32_t> tokenIds;

    for (int repeat = 0; repeat < repeats; ++repeat) {
      wdym::BytePairEncoding::WordCache cache;
      tokenCount = 0;

      const auto start = Clock::now();
      for (const std::string& line : lines) {
        tokenIds.clear();
        if (useCache)
          tokenizer.encode(line, tokenIds, cache);
        else
          tokenizer.encode(line, tokenIds);

        tokenCount += tokenIds.size();
      }

      bestSeconds =
          std::min(bestSeconds, std::chrono::duration<double>(Clock::now() - start).count());
    }

    printResult(useCache, tokenCount, bestSeconds);
  };

  benchmarkEncoding(false);
  benchmarkEncoding(true);
}
