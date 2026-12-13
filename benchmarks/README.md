# Benchmarks

We measure here the encoding throughput of wdym against popular tokenization libraries on 5 MB of English text from [FineWeb](https://huggingface.co/datasets/HuggingFaceFW/fineweb). Namely,

| Library | Version | Language |
|---|---|---|
| wdym | commit `a9f4391` | C++ |
| [SentencePiece](https://github.com/google/sentencepiece) | commit `a28cbf0` | C++ |
| [SentencePiece Lite](https://github.com/google/sentencepiece/tree/master/lite) | commit `a28cbf0` | C++ |
| [Hugging Face tokenizers](https://github.com/huggingface/tokenizers) | 0.23.2 | Rust |
| [tiktoken-rs](https://github.com/zurawiki/tiktoken-rs) | 0.12.1 | Rust |
| [bpe-openai](https://github.com/github/rust-gems/tree/main/crates/bpe-openai) | 0.3.2 | Rust |

## Results

Each line of text in the corpus is encoded individually and sequentially on a single thread. Throughput is in MB/s and the recorded statistic is the fastest of 5 passes.

| Model | wdym (no cache) | wdym (cache) | SentencePiece Lite (no cache) | SentencePiece Lite (cache) | SentencePiece | Hugging Face tokenizers (cache) | tiktoken-rs | bpe-openai |
|---|---|---|---|---|---|---|---|---|
| GPT-2 | 56.5 | 59.7 | – | – | – | 6.3 | 31.8 | 53.6 |
| Llama 3.1 | 55.3 | 57.6 | – | – | – | 7.2 | 36.9 | – |
| Qwen 3 | 48.2 | 49.8 | – | – | – | 5.1 | – | – |
| DeepSeek V3 | 47.0 | 48.9 | – | – | – | 5.5 | – | – |
| gpt-oss | 54.5 | 56.6 | – | – | – | 7.0 | 41.1 | 50.7 |
| Llama 2 | 64.7 | 87.3 | 46.1 | 69.3 | 8.2 | 7.8 | – | – |
| Gemma 3 | 87.8 | 91.9 | 72.8 | 87.3 | 7.4 | 6.9 | – | – |
| Gemma 4 | 108.1 | 114.8 | – | – | – | 6.9 | – | – |

All libraries produce the same tokens.

## Running

From the repository root

```sh
podman build -t wdym-benchmarks -f benchmarks/Dockerfile benchmarks
podman run --rm -v "$PWD":/workspace wdym-benchmarks benchmarks/run.sh
```
