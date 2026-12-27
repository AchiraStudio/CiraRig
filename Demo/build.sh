#!/bin/sh
# Compiles the solver headers to WebAssembly and writes Demo/index.html.
# Needs clang and lld (wasm-ld).
set -e
cd "$(dirname "$0")"
out="$(mktemp)"
clang++ --target=wasm32 -O2 -std=c++20 -nostdlib -nostdinc -fno-exceptions -fno-rtti \
	-fno-builtin-memcpy -fno-builtin-memset -isystem shim -I ../Source/CiraRig/Public -Wall \
	-Wl,--no-entry -Wl,--strip-all -Wl,--allow-undefined -Wl,--export=__wasm_call_ctors demo.cpp -o "$out"
{ sed '/@WASM@/,$d' page.html; printf 'const WASM="%s";\n' "$(base64 < "$out" | tr -d '\n')"; sed '1,/@WASM@/d' page.html; } > index.html
rm "$out"
