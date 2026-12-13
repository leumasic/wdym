import json
import sys

COLUMNS = [
    ("wdym (no cache)", "wdym", False),
    ("wdym (cache)", "wdym", True),
    ("SentencePiece Lite (no cache)", "sentencepiece-lite", False),
    ("SentencePiece Lite (cache)", "sentencepiece-lite", True),
    ("SentencePiece", "sentencepiece", False),
    ("Hugging Face tokenizers (cache)", "huggingface", True),
    ("tiktoken-rs", "tiktoken-rs", False),
    ("bpe-openai", "bpe-openai", False),
]

with open(sys.argv[1]) as file:
    results = [json.loads(line) for line in file if line.strip()]

models = list(dict.fromkeys(result["model"] for result in results))
throughputs = {
    (result["model"], result["library"], result["cache"]): result["megabytes_per_second"]
    for result in results
}

print("| Model | " + " | ".join(name for name, _, _ in COLUMNS) + " |")
print("|---" * (len(COLUMNS) + 1) + "|")
for model in models:
    cells = [
        f"{throughputs[key]:.1f}" if (key := (model, library, cache)) in throughputs else "–"
        for _, library, cache in COLUMNS
    ]
    print(f"| {model} | " + " | ".join(cells) + " |")

for model in models:
    library_to_token_count = {
        result["library"]: result["tokens"] for result in results if result["model"] == model
    }
    if len(set(library_to_token_count.values())) > 1:
        print(f"\nToken counts differ on {model}: {library_to_token_count}")
