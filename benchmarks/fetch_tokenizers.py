import dataclasses
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "scripts"))

from model_sources import download, download_repository_file


@dataclasses.dataclass(frozen=True)
class TiktokenEncoding:
    name: str
    vocabulary_url: str
    has_unbuildable_tokens: bool = False


@dataclasses.dataclass(frozen=True)
class BenchmarkModel:
    name: str
    repository: str
    sentencepiece_filename: str | None = None
    tiktoken_encoding: TiktokenEncoding | None = None


BENCHMARK_MODELS = [
    BenchmarkModel(
        name="GPT-2",
        repository="openai-community/gpt2",
        tiktoken_encoding=TiktokenEncoding(
            name="r50k_base",
            vocabulary_url="https://openaipublic.blob.core.windows.net/encodings/r50k_base.tiktoken",
        ),
    ),
    BenchmarkModel(
        name="Llama 3.1",
        repository="unsloth/Meta-Llama-3.1-8B-Instruct",
        tiktoken_encoding=TiktokenEncoding(
            name="llama3",
            vocabulary_url=(
                "https://huggingface.co/NousResearch/Meta-Llama-3.1-8B-Instruct/resolve/main/original/tokenizer.model"
            ),
            has_unbuildable_tokens=True,
        ),
    ),
    BenchmarkModel(name="Qwen 3", repository="Qwen/Qwen3-8B"),
    BenchmarkModel(name="DeepSeek V3", repository="deepseek-ai/DeepSeek-V3"),
    BenchmarkModel(
        name="gpt-oss",
        repository="openai/gpt-oss-20b",
        tiktoken_encoding=TiktokenEncoding(
            name="o200k_base",
            vocabulary_url="https://openaipublic.blob.core.windows.net/encodings/o200k_base.tiktoken",
        ),
    ),
    BenchmarkModel(
        name="Llama 2",
        repository="TinyLlama/TinyLlama-1.1B-Chat-v1.0",
        sentencepiece_filename="tokenizer.model",
    ),
    BenchmarkModel(
        name="Gemma 3", repository="unsloth/gemma-3-1b-it", sentencepiece_filename="tokenizer.model"
    ),
    BenchmarkModel(name="Gemma 4", repository="google/gemma-4-E2B-it"),
]


def main() -> None:
    cache_directory = pathlib.Path(sys.argv[1])

    for model in BENCHMARK_MODELS:
        huggingface_path = download_repository_file(
            model.repository, "tokenizer.json", cache_directory
        )
        sentencepiece_path = (
            download_repository_file(model.repository, model.sentencepiece_filename, cache_directory)
            if model.sentencepiece_filename is not None
            else ""
        )
        tiktoken_encoding = model.tiktoken_encoding
        tiktoken_fields = (
            [
                download(
                    tiktoken_encoding.vocabulary_url,
                    cache_directory / "tiktoken" / f"{tiktoken_encoding.name}.tiktoken",
                ),
                tiktoken_encoding.name,
                str(tiktoken_encoding.has_unbuildable_tokens).lower(),
            ]
            if tiktoken_encoding is not None
            else ["", "", ""]
        )
        print(
            "|".join(map(str, [model.name, huggingface_path, sentencepiece_path, *tiktoken_fields]))
        )


if __name__ == "__main__":
    main()
