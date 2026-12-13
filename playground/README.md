# Playground

A static web app that showcases popular tokenizers using wdym compiled to WebAssembly.

[![wdym playground](screenshot.png)](https://leumasic.github.io/wdym/)

**[Playground Hosted on Github Pages](https://leumasic.github.io/wdym/)**

## Running Locally

From the repository root

```sh
# Build the WebAssembly module into bindings/typescript/wasm
podman build -t wdym-wasm bindings/typescript
podman run --rm -v "$PWD":/workspace wdym-wasm

# Convert the published tokenizers (needs the wdym Python package)
python scripts/convert_models.py playground/public/models

cd playground
pnpm install
pnpm dev
```

