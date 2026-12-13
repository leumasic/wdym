<h1 align="center">What Do You Mean (wdym)</h1>

<p align="center">A C++ tokenizer library with bindings for several languages.</p>

<p align="center">
  <a href="https://leumasic.github.io/wdym/">Playground</a> ·
  <a href="bindings/python/README.md">Python</a> ·
  <a href="bindings/typescript/README.md">Node.js</a> ·
  <a href="#c">C++</a>
</p>

> ⚠️ The library is in early stages of development and likely to have breaking API changes.

## Features

- ⚡ Fast training and encoding
- 🧩 Custom text normalization driven by replacement rules
- 🛡️ Markup tokens kept separate from text, so user input can't inject them
- 🔌 Bindings for Python and Node.js

## Getting started

- [Python](bindings/python/README.md)
- [Node.js](bindings/typescript/README.md)

### C++

> [!NOTE]
> **Requirement**: C++26 (GCC 16 or newer) and CMake 4.5 or newer.

Add wdym to your CMake project:

```cmake
include(FetchContent)
FetchContent_Declare(wdym
  GIT_REPOSITORY https://github.com/leumasic/wdym.git
  GIT_TAG        master
)
FetchContent_MakeAvailable(wdym)

target_link_libraries(your_target PRIVATE wdym::wdym) # replace your_target
```

```cpp
import std;
import wdym;

using wdym::BytePairEncoding;

int main() {
  const std::vector<std::string> texts = {"hello world", "the quick brown fox"};
  const auto tokenizer = BytePairEncoding::train(texts, {.maxVocabularySize = 300});

  // Alternatively, train the tokenizer from a list of files
  const auto tokenizerTrainedFromFiles =
      BytePairEncoding::trainFromFiles({"first.txt", "second.txt"}, {.maxVocabularySize = 300});

  const std::vector<std::uint32_t> tokenIds = tokenizer.encode("hello world");
  std::println("{} {}", tokenIds, tokenizer.decode(tokenIds));

  tokenizer.save("tokenizer.wdym");
  const auto loadedTokenizer = BytePairEncoding::load("tokenizer.wdym");
}
```

## Documentation

TBD

## Benchmarks

Encoding speed in MB/s on a single thread over 5 MB of English text from [FineWeb](https://huggingface.co/datasets/HuggingFaceFW/fineweb):

| Model | wdym (no cache) | SentencePiece Lite (no cache) | SentencePiece | Hugging Face tokenizers (cache) | tiktoken-rs | bpe-openai |
|---|---|---|---|---|---|---|
| Llama 2 | 64.7 | 46.1 | 8.2 | 7.8 | – | – |
| Gemma 3 | 87.8 | 72.8 | 7.4 | 6.9 | – | – |
| Gemma 4 | 108.1 | – | – | 6.9 | – | – |
| GPT-2 | 56.5 | – | – | 6.3 | 31.8 | 53.6 |
| Llama 3.1 | 55.3 | – | – | 7.2 | 36.9 | – |
| Qwen 3 | 48.2 | – | – | 5.1 | – | – |
| DeepSeek V3 | 47.0 | – | – | 5.5 | – | – |
| gpt-oss | 54.5 | – | – | 7.0 | 41.1 | 50.7 |

See [benchmarks](benchmarks/README.md) for more details and how to run them yourself.

## Building from source

> [!NOTE]
> GCC >= 16 and CMake >= 4.5 and Ninja.

Configure, build and test the library with the `dev` preset:

```sh
cmake --workflow --preset dev
```

For a ready-made environment, the `.dev` folder has a container image with these tools installed, along with a compose file.

## Roadmap

### Tokenizers

- [ ] Adding more tokenizers (e.g. Unigram and WordPiece)
- [ ] Adding more segmentation methods (e.g. longest prefix, fewest tokens). See "Greed is All You Need" (Uzan et al.)
- [ ] Extending trained tokenizers by training on more data
- [ ] BPE-dropout

### Encoding and decoding

- [ ] Token offsets for spans of original text where each token came from
  - This will simplify token span identification in the playground app
- [x] Opt-in recognition of markup tokens written in plain text when encoding
- [x] Character classes, such as digits or punctuation, that training never merges across
- [x] Settings for repeated and leading word delimiters
- [x] Built-in normalization rules, such as NFKC and case folding
- [x] Looking up a token's text from its ID

### Bindings

- [ ] Python: pickling, word cache and NumPy arrays
- [x] Bindings for other JavaScript runtimes (e.g. Bun, Deno)
- [ ] C API

## License

wdym is released under the [Apache License 2.0](LICENSE).
