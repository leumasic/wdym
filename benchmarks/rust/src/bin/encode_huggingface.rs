use std::time::Instant;

use tokenizers::Tokenizer;

fn main() {
    let arguments: Vec<String> = std::env::args().collect();
    if arguments.len() != 5 {
        eprintln!("usage: encode_huggingface <tokenizer.json> <test file> <model> <repeats>");
        std::process::exit(1);
    }

    let tokenizer = Tokenizer::from_file(&arguments[1]).unwrap();
    let text = std::fs::read_to_string(&arguments[2]).unwrap();
    let lines: Vec<&str> = text.strip_suffix('\n').unwrap_or(&text).split('\n').collect();
    let model = &arguments[3];
    let repeats: usize = arguments[4].parse().unwrap();

    tokenizers::parallelism::set_parallelism(false);

    let byte_count: usize = lines.iter().map(|line| line.len()).sum();
    let mut best_seconds = f64::INFINITY;
    let mut token_count: usize = 0;

    for _ in 0..repeats {
        let start = Instant::now();
        token_count = lines
            .iter()
            .map(|line| tokenizer.encode_fast(*line, false).unwrap().len())
            .sum();
        best_seconds = best_seconds.min(start.elapsed().as_secs_f64());
    }

    println!(
        r#"{{"benchmark": "encode", "api": "rust", "library": "huggingface", "model": "{}", "cache": true, "tokens": {}, "megabytes_per_second": {}}}"#,
        model,
        token_count,
        byte_count as f64 / best_seconds / 1e6
    );
}
