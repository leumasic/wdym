# What Do You Mean (wdym)

wdym is a library of fast subword tokenizers for language models.

> ⚠️ The library is in early stages of development and likely to have breaking API changes.

## Installation

Install [`@leumasic/wdym`](https://www.npmjs.com/package/@leumasic/wdym) from npm:

```sh
npm install @leumasic/wdym
```

> [!NOTE]
> **Requirement**: Node.js 20 or newer, or a browser. The package is WebAssembly, so it runs on any
> system.

## Usage

The package includes TypeScript declarations.

```js
import { BytePairEncoding } from "@leumasic/wdym";

const tokenizer = await BytePairEncoding.train({
  sentenceIterator: ["hello world", "the quick brown fox"],
  maxVocabularySize: 300,
});

const tokenIds = tokenizer.encode("hello world");
console.log(tokenIds, tokenizer.decode(tokenIds));

const bytes = tokenizer.toBytes();
const loaded = BytePairEncoding.fromBytes(bytes);
```

A tokenizer's memory lives in WebAssembly, so free it with `delete()` when you're done with it.
With `using`, that happens at the end of the scope:

```js
{
  using tokenizer = BytePairEncoding.fromBytes(bytes);
  tokenizer.encode("hello world");
}
```
