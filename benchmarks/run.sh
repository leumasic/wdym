#!/usr/bin/env bash
set -euo pipefail

benchmarks_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repository_directory="$(dirname "$benchmarks_directory")"
data_directory="$benchmarks_directory/data"
models_directory="$benchmarks_directory/models"
results_directory="$benchmarks_directory/results"
build_directory=/tmp/wdym-benchmarks-build
sentencepiece_directory=/opt/sentencepiece/build/src
lite_directory=/opt/sentencepiece/build/lite
rust_benchmarks_directory=/opt/rust_benchmarks/target/release

repeats="${REPEATS:-5}"
cpu="${CPU:-2}"
export CMAKE_BUILD_PARALLEL_LEVEL="${JOBS:-12}"

mkdir -p "$models_directory" "$results_directory"
results="$results_directory/results.jsonl"
: > "$results"

cmake -S "$benchmarks_directory/cpp" -B "$build_directory" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build_directory" --target encode_wdym

if [[ ! -f "$data_directory/test.txt" ]]; then
  python3 "$benchmarks_directory/fetch_fineweb.py" "$data_directory"
fi

test_file="$data_directory/test.txt"

taskset -c -p "$cpu" $$ > /dev/null

while IFS='|' read -r model huggingface_tokenizer sentencepiece_model \
    tiktoken_vocabulary tiktoken_encoding tiktoken_has_unbuildable_tokens; do
  if [[ -n "$sentencepiece_model" ]]; then
    "$build_directory/encode_wdym" sentencepiece "$sentencepiece_model" \
      "$test_file" "$model" "$repeats" | tee -a "$results"
    "$sentencepiece_directory/encode_sentencepiece" "$sentencepiece_model" \
      "$test_file" "$model" "$repeats" | tee -a "$results"

    lite_model="$sentencepiece_model.spm.fb"
    "$lite_directory/spm_to_fb" --model "$sentencepiece_model" --output "$lite_model"
    "$lite_directory/encode_lite" "$lite_model" \
      "$test_file" "$model" "$repeats" | tee -a "$results"
  else
    "$build_directory/encode_wdym" huggingface "$huggingface_tokenizer" \
      "$test_file" "$model" "$repeats" | tee -a "$results"
  fi

  "$rust_benchmarks_directory/encode_huggingface" "$huggingface_tokenizer" \
    "$test_file" "$model" "$repeats" | tee -a "$results"

  if [[ -n "$tiktoken_vocabulary" ]]; then
    "$rust_benchmarks_directory/encode_tiktoken" "$tiktoken_vocabulary" "$tiktoken_encoding" \
      "$test_file" "$model" "$repeats" | tee -a "$results"
  fi

  if [[ "$tiktoken_has_unbuildable_tokens" == false ]]; then
    "$rust_benchmarks_directory/encode_bpe_openai" "$tiktoken_vocabulary" "$tiktoken_encoding" \
      "$test_file" "$model" "$repeats" | tee -a "$results"
  fi
done < <(python3 "$benchmarks_directory/fetch_tokenizers.py" "$models_directory")

{
  echo "date: $(date -u +%F)"
  echo "cpu: $(lscpu | sed -n 's/^Model name: *//p')"
  echo "memory: $(awk '/^MemTotal:/ {printf "%.0f GB", $2 / 1048576}' /proc/meminfo)"
  echo "kernel: $(uname -r)"
  echo "cpu frequency governor: $(cat "/sys/devices/system/cpu/cpu$cpu/cpufreq/scaling_governor" 2>/dev/null || echo unknown)"
  echo "pinned to cpu: $cpu"
  echo "compiler: $(g++ --version | head -1)"
  echo "rust: $(rustc --version)"
  echo "hugging face tokenizers: $(sed -n 's/^tokenizers = "=\(.*\)"$/\1/p' /opt/rust_benchmarks/Cargo.toml)"
  echo "tiktoken-rs: $(sed -n 's/^tiktoken-rs = "=\(.*\)"$/\1/p' /opt/rust_benchmarks/Cargo.toml)"
  echo "bpe-openai: $(sed -n 's/^bpe-openai = "=\(.*\)"$/\1/p' /opt/rust_benchmarks/Cargo.toml)"
  echo "wdym commit: $(git -C "$repository_directory" rev-parse --short HEAD)$(git -C "$repository_directory" diff --quiet HEAD || echo ' with uncommitted changes')"
  echo "sentencepiece commit: $(git -C /opt/sentencepiece rev-parse --short HEAD)"
  echo "repeats: $repeats"
} > "$results_directory/environment.txt"

python3 "$benchmarks_directory/summarize.py" "$results" > "$results_directory/results.md"
cat "$results_directory/environment.txt" "$results_directory/results.md"
