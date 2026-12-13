use std::time::Instant;

use bpe::byte_pair_encoding::{BytePairEncoding, find_hash_factor_for_dictionary, read_tiktoken};
use bpe_openai::Tokenizer;

fn get_patterns(encoding_name: &str) -> [(&'static str, bool); 3] {
    let pattern = match encoding_name {
        "r50k_base" => r"'(?:[sdmt]|ll|ve|re)| ?\p{L}+| ?\p{N}+| ?[^\s\p{L}\p{N}]+|\s+$",
        "o200k_base" => concat!(
            r"[^\r\n\p{L}\p{N}]?[\p{Lu}\p{Lt}\p{Lm}\p{Lo}\p{M}]*[\p{Ll}\p{Lm}\p{Lo}\p{M}]+(?i:'s|'t|'re|'ve|'m|'ll|'d)?",
            r"|[^\r\n\p{L}\p{N}]?[\p{Lu}\p{Lt}\p{Lm}\p{Lo}\p{M}]+[\p{Ll}\p{Lm}\p{Lo}\p{M}]*(?i:'s|'t|'re|'ve|'m|'ll|'d)?",
            r"|\p{N}{1,3}| ?[^\s\p{L}\p{N}]+[\r\n/]*|\s*[\r\n]+|\s+$"
        ),
        _ => panic!("unknown encoding {encoding_name}"),
    };
    [(pattern, false), (r"\s+\s", true), (r"\s+", false)]
}

fn load_tokenizer(vocabulary_path: &str, encoding_name: &str) -> Tokenizer {
    let tokens = read_tiktoken(&std::fs::read_to_string(vocabulary_path).unwrap()).unwrap();
    let hash_factor = find_hash_factor_for_dictionary(tokens.clone());
    let byte_pair_encoding = BytePairEncoding::from_dictionary(tokens, Some(hash_factor));
    Tokenizer::new_lookahead(byte_pair_encoding, &get_patterns(encoding_name), false).unwrap()
}

fn main() {
    let arguments: Vec<String> = std::env::args().collect();
    if arguments.len() != 6 {
        eprintln!(
            "usage: encode_bpe_openai <tiktoken file> <r50k_base|o200k_base> <test file> <model> <repeats>"
        );
        std::process::exit(1);
    }

    let text = std::fs::read_to_string(&arguments[3]).unwrap();
    let lines: Vec<&str> = text.strip_suffix('\n').unwrap_or(&text).split('\n').collect();
    let model = &arguments[4];
    let repeats: usize = arguments[5].parse().unwrap();
    let tokenizer = load_tokenizer(&arguments[1], &arguments[2]);

    let byte_count: usize = lines.iter().map(|line| line.len()).sum();
    let mut best_seconds = f64::INFINITY;
    let mut token_count: usize = 0;

    for _ in 0..repeats {
        let start = Instant::now();
        token_count = lines
            .iter()
            .map(|line| tokenizer.encode(line).len())
            .sum();
        best_seconds = best_seconds.min(start.elapsed().as_secs_f64());
    }

    println!(
        r#"{{"benchmark": "encode", "api": "rust", "library": "bpe-openai", "model": "{}", "cache": false, "tokens": {}, "megabytes_per_second": {}}}"#,
        model,
        token_count,
        byte_count as f64 / best_seconds / 1e6
    );
}
