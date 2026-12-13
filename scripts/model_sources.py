import dataclasses
import pathlib
import urllib.request

APACHE_LICENSE_URL = "https://www.apache.org/licenses/LICENSE-2.0.txt"


@dataclasses.dataclass(frozen=True)
class ModelSource:
    name: str
    display_name: str
    file_format: str
    repository: str
    filename: str
    start_token: str
    license_name: str
    license_url: str
    license_suffix: str
    notice: str
    added_tokens_filename: str | None = None

    @property
    def source_url(self) -> str:
        return f"https://huggingface.co/{self.repository}/blob/main/{self.filename}"


MODEL_SOURCES = [
    ModelSource(
        name="llama-2",
        display_name="Llama 2",
        file_format="sentencepiece",
        repository="TinyLlama/TinyLlama-1.1B-Chat-v1.0",
        filename="tokenizer.model",
        start_token="<s>",
        license_name="Llama 2 Community License",
        license_url="https://raw.githubusercontent.com/meta-llama/llama/main/LICENSE",
        license_suffix="LICENSE.txt",
        notice=(
            "Llama 2 is licensed under the LLAMA 2 Community License, "
            "Copyright (c) Meta Platforms, Inc. All Rights Reserved."
        ),
    ),
    ModelSource(
        name="mistral-7b-v0.1",
        display_name="Mistral 7B v0.1",
        file_format="sentencepiece",
        repository="mistralai/Mistral-7B-v0.1",
        filename="tokenizer.model",
        start_token="<s>",
        license_name="Apache License 2.0",
        license_url=APACHE_LICENSE_URL,
        license_suffix="LICENSE.txt",
        notice="Mistral 7B v0.1 by Mistral AI is licensed under the Apache License 2.0.",
    ),
    ModelSource(
        name="mistral-7b-v0.3",
        display_name="Mistral 7B v0.3",
        file_format="sentencepiece",
        repository="mistralai/Mistral-7B-Instruct-v0.3",
        filename="tokenizer.model.v3",
        start_token="<s>",
        license_name="Apache License 2.0",
        license_url=APACHE_LICENSE_URL,
        license_suffix="LICENSE.txt",
        notice="Mistral 7B v0.3 by Mistral AI is licensed under the Apache License 2.0.",
    ),
    ModelSource(
        name="phi-3",
        display_name="Phi-3 mini",
        file_format="sentencepiece",
        repository="microsoft/Phi-3-mini-4k-instruct",
        filename="tokenizer.model",
        added_tokens_filename="added_tokens.json",
        start_token="<s>",
        license_name="MIT License",
        license_url="https://huggingface.co/microsoft/Phi-3-mini-4k-instruct/resolve/main/LICENSE",
        license_suffix="LICENSE.txt",
        notice="Phi-3 by Microsoft is licensed under the MIT License.",
    ),
    ModelSource(
        name="gemma-3",
        display_name="Gemma 3",
        file_format="sentencepiece",
        repository="unsloth/gemma-3-1b-it",
        filename="tokenizer.model",
        added_tokens_filename="added_tokens.json",
        start_token="<bos>",
        license_name="Gemma Terms of Use",
        license_url="https://ai.google.dev/gemma/terms",
        license_suffix="TERMS.html",
        notice=(
            "Gemma is provided under and subject to the Gemma Terms of Use found at "
            "gemma.ai/resources/terms\n"
            "This file is subject to the use restrictions in Section 3.2 of those terms, which "
            "apply to your use and distribution of it."
        ),
    ),
    ModelSource(
        name="gemma-4",
        display_name="Gemma 4",
        file_format="huggingface",
        repository="google/gemma-4-E2B-it",
        filename="tokenizer.json",
        start_token="<bos>",
        license_name="Apache License 2.0",
        license_url=APACHE_LICENSE_URL,
        license_suffix="LICENSE.txt",
        notice="Gemma 4 by Google is licensed under the Apache License 2.0.",
    ),
]


def download(url: str, path: pathlib.Path) -> pathlib.Path:
    if path.exists():
        return path

    path.parent.mkdir(parents=True, exist_ok=True)
    request = urllib.request.Request(url, headers={"User-Agent": "wdym-model-download"})
    with urllib.request.urlopen(request) as response:
        partial_path = path.with_name(path.name + ".partial")
        partial_path.write_bytes(response.read())
        partial_path.replace(path)

    return path


def download_repository_file(
    repository: str, filename: str, cache_directory: pathlib.Path
) -> pathlib.Path:
    return download(
        f"https://huggingface.co/{repository}/resolve/main/{filename}",
        cache_directory / repository.replace("/", "--") / filename,
    )
