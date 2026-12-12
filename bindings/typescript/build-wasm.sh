#!/usr/bin/env bash
set -euo pipefail

typescript_dir=$(cd "$(dirname "$0")" && pwd)
repository_dir=$(cd "$typescript_dir/../.." && pwd)
build_dir=$repository_dir/build/wasm

# Generate typescript types
cmake -S "$repository_dir" -B "$build_dir/native" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DWDYM_GENERATE_TYPESCRIPT_TYPES=ON -DWDYM_BUILD_TESTS=OFF
cmake --build "$build_dir/native" --target wdym_bindings flatc

# Apply patches
rm -rf "$build_dir/sources"
mkdir -p "$build_dir/sources/bindings/typescript"
cp -r "$repository_dir/CMakeLists.txt" "$repository_dir/src" "$build_dir/sources/"
cp "$typescript_dir/CMakeLists.txt" "$typescript_dir/wdym_binding.cpp" "$build_dir/sources/bindings/typescript/"
for patch_file in "$typescript_dir"/patches/*.patch; do
  patch -d "$build_dir/sources" -p1 --forward --fuzz=0 <"$patch_file"
done

# Generate wasm
emcmake cmake -S "$build_dir/sources" -B "$build_dir/emscripten" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DWDYM_BUILD_WASM=ON \
  -DWDYM_BUILD_TESTS=OFF \
  -DWDYM_FLATC="$build_dir/native/_deps/flatbuffers-build/flatc" \
  -DWDYM_BINDINGS_GENERATED_DIR="$build_dir/native/bindings" \
  -DFETCHCONTENT_SOURCE_DIR_UNORDERED_DENSE="$build_dir/native/_deps/unordered_dense-src" \
  -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON="$build_dir/native/_deps/nlohmann_json-src" \
  -DFETCHCONTENT_SOURCE_DIR_DARTS_CLONE="$build_dir/native/_deps/darts_clone-src" \
  -DFETCHCONTENT_SOURCE_DIR_FLATBUFFERS="$build_dir/native/_deps/flatbuffers-src" \
  -DFETCHCONTENT_SOURCE_DIR_PCRE2="$build_dir/native/_deps/pcre2-src" \
  -DCMAKE_CXX_FLAGS=-fwasm-exceptions \
  -DCMAKE_EXE_LINKER_FLAGS=-fwasm-exceptions \
  -DCMAKE_CXX_STDLIB_MODULES_JSON="$(em-config CACHE)/sysroot/lib/wasm32-emscripten/libc++.modules.json"
cmake --build "$build_dir/emscripten" --target wdym_wasm

rm -rf "$typescript_dir/wasm"
mkdir -p "$typescript_dir/wasm"
cp "$build_dir/emscripten/wasm/wdym.mjs" "$build_dir/emscripten/wasm/wdym.wasm" "$typescript_dir/wasm/"
