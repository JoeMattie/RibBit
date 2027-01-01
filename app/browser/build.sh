#!/bin/bash
# From the repository root, pass a dedicated output directory outside the checkout.
# LLVM 22, wasm-ld, and the prebuilt cache/sysroot from Emscripten 4.0.23.
set -eu
out=${1:?Usage: app/browser/build.sh OUTPUT}
sys=${EM_SYSROOT:?Set EM_SYSROOT to Emscripten 4.0.23 cache/sysroot}
llvm=${LLVM:-/opt/homebrew/opt/llvm@22}
ld=${WASM_LD:-wasm-ld}
mkdir -p "$out/objects" "$out/site"
cmake -Doutput="$out/sources" -P app/browser/sources.cmake

# LLVM 22 defaults to legacy catches. The Emscripten runtime uses try_table throughout.
flags=(--target=wasm32-unknown-emscripten --sysroot="$sys" -isystem "$sys/include/compat"
       -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false -ffp-contract=off -ffunction-sections -fdata-sections
       -I. -Iapp -Iexternal/JUCE/modules -DNDEBUG -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
       -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0 -DJUCE_MODAL_LOOPS_PERMITTED=0 -DJUCE_STRICT_REFCOUNTEDPOINTER=1)
objects=()
while read -r file; do
    object="$out/objects/${file//\//_}.o"
    objects+=("$object")
    echo "$file"
    compiler=("$llvm/bin/clang++" -std=c++20)
    case "$file" in
        *.c) compiler=("$llvm/bin/clang");;
    esac
    case "$file" in
        core/*|synth/*) compiler+=(-O1);;
        app/browser/graphics.cpp|*/juce_graphics_libpng.c) compiler+=(-mllvm -wasm-enable-sjlj);;
    esac
    "${compiler[@]}" "${flags[@]}" -c "$file" -o "$object"
done < "$out/sources"

"$ld" --no-entry --export=__wasm_call_ctors --export-memory --export=malloc --export=free \
    -z stack-size=4194304 --initial-memory=268435456 --strip-debug "${objects[@]}" \
    -L"$sys/lib/wasm32-emscripten" -lc++-wasmexcept -lc++abi-wasmexcept -lunwind-wasmexcept \
    -lc -ldlmalloc -lcompiler_rt-wasmsjlj -lstandalonewasm -o "$out/site/grid.wasm"
cp app/browser/site/* "$out/site/"
cp LICENSE "$out/site/LICENSE.txt"
cp NOTICE "$out/site/NOTICE.txt"
python3 app/about/third_party_notices.py --app RibBit --juce external/JUCE \
    --modules juce_core juce_data_structures juce_events juce_graphics juce_gui_basics \
    --output "$out/site/THIRD-PARTY-NOTICES.txt"
