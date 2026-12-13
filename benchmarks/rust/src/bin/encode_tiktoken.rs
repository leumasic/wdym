use std::time::Instant;

use base64::Engine;
use base64::engine::general_purpose::STANDARD as BASE64;
use tiktoken_rs::{CoreBPE, Rank};

fn get_pattern(encoding_name: &str) -> &'static str {
    match encoding_name {
        "r50k_base" => {
            r"'(?:[sdmt]|ll|ve|re)| ?\p{L}++| ?\p{N}++| ?[^\s\p{L}\p{N}]++|\s++$|\s+(?!\S)|\s"
        }
        "llama3" => {
            r"(?i:'s|'t|'re|'ve|'m|'ll|'d)|[^\r\n\p{L}\p{N}]?\p{L}+|\p{N}{1,3}| ?[^\s\p{L}\p{N}]+[\r\n]*|\s*[\r\n]+|\s+(?!\S)|\s+"
        }
        "o200k_base" => tiktoken_rs::O200K_BASE_PAT_STR,
        _ => panic!("unknown encoding {encoding_name}"),
    }
}

fn load_tokenizer(vocabulary_path: &str, encoding_name: &str) -> CoreBPE {
    let vocabulary_text = std::fs::read_to_string(vocabulary_path).unwrap();
    let token_to_rank = vocabulary_text
        .lines()
        .map(|line| {
            let (token, rank) = line.split_once(' ').unwrap();
            (BASE64.decode(token).unwrap(), rank.parse::<Rank>().unwrap())
        })
        .collect();
    CoreBPE::new(token_to_rank, Default::default(), get_pattern(encoding_name)).unwrap()
}

fn main() {
    let arguments: Vec<String> = std::env::args().collect();
    if arguments.len() != 6 {
        eprintln!(
            "usage: encode_tiktoken <tiktoken file> <r50k_base|llama3|o200k_base> <test file> <model> <repeats>"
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
            .map(|line| tokenizer.encode_ordinary(line).len())
            .sum();
        best_seconds = best_seconds.min(start.elapsed().as_secs_f64());
    }

    println!(
        r#"{{"benchmark": "encode", "api": "rust", "library": "tiktoken-rs", "model": "{}", "cache": false, "tokens": {}, "megabytes_per_second": {}}}"#,
        model,
        token_count,
        byte_count as f64 / best_seconds / 1e6
    );
}
