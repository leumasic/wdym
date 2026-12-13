#!/usr/bin/env python3
import argparse
import json
import pathlib

import wdym

from model_sources import MODEL_SOURCES, ModelSource, download, download_repository_file


def import_tokenizer(source: ModelSource, cache_directory: pathlib.Path) -> wdym.BytePairEncoding:
    model_path = download_repository_file(source.repository, source.filename, cache_directory)

    if source.file_format == "huggingface":
        return wdym.BytePairEncoding.load_hugging_face(model_path)
    elif source.file_format == "sentencepiece":
        additional_markup_token_to_token_id: dict[str, int] = {}
        if source.added_tokens_filename is not None:
            added_tokens_path = download_repository_file(
                source.repository, source.added_tokens_filename, cache_directory
            )
            additional_markup_token_to_token_id = json.loads(
                added_tokens_path.read_text(encoding="utf-8")
            )

        return wdym.BytePairEncoding.load_sentencepiece(
            model_path,
            wdym.SentencePieceImportOptions(
                additional_markup_token_to_token_id=additional_markup_token_to_token_id
            ),
        )
    else:
        raise ValueError(f"{source.name} has the unsupported file format {source.file_format!r}")


def convert_model(
    source: ModelSource, output_directory: pathlib.Path, cache_directory: pathlib.Path
) -> dict[str, str]:
    tokenizer_filename = f"{source.name}.wdym"
    license_filename = f"{source.name}-{source.license_suffix}"
    notice_filename = f"{source.name}-NOTICE.txt"

    import_tokenizer(source, cache_directory).save(output_directory / tokenizer_filename)
    download(source.license_url, output_directory / license_filename)
    (output_directory / notice_filename).write_text(
        f"{source.notice}\n\n"
        f"{tokenizer_filename} is a modified file: {source.source_url} converted into wdym's "
        "tokenizer file format.\n",
        encoding="utf-8",
    )

    return {
        "name": source.name,
        "displayName": source.display_name,
        "file": tokenizer_filename,
        "startToken": source.start_token,
        "licenseName": source.license_name,
        "licenseFile": license_filename,
        "noticeFile": notice_filename,
        "sourceUrl": source.source_url,
    }


def main() -> None:
    names = [source.name for source in MODEL_SOURCES]
    parser = argparse.ArgumentParser(
        description="Convert published tokenizer files into wdym tokenizer files."
    )
    parser.add_argument("output_directory", type=pathlib.Path)
    parser.add_argument("--cache", type=pathlib.Path, default=pathlib.Path(".model-cache"))
    parser.add_argument("--models", nargs="+", choices=names, default=names)
    arguments = parser.parse_args()

    arguments.output_directory.mkdir(parents=True, exist_ok=True)
    model_descriptions = []
    for source in MODEL_SOURCES:
        if source.name not in arguments.models:
            continue

        model_descriptions.append(convert_model(source, arguments.output_directory, arguments.cache))
        print(f"converted {source.display_name}")

    (arguments.output_directory / "models.json").write_text(
        json.dumps(model_descriptions, indent=2) + "\n", encoding="utf-8"
    )


if __name__ == "__main__":
    main()
