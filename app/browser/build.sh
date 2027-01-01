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

# Use the same yyjson revision and options as the desktop song reader.
yyjson=${YYJSON_SOURCE:-"$out/yyjson"}
revision=6447536015f3d600f3d65323b10976103b337ca7
if [[ ! -d "$yyjson" ]]; then
    git init -q "$yyjson"
    git -C "$yyjson" fetch --depth=1 https://github.com/ibireme/yyjson.git "$revision"
    git -C "$yyjson" checkout -q --detach FETCH_HEAD
fi
test "$(git -C "$yyjson" rev-parse HEAD)" = "$revision"

# LLVM 22 defaults to legacy catches. The Emscripten runtime uses try_table throughout.
flags=(--target=wasm32-unknown-emscripten --sysroot="$sys" -isystem "$sys/include/compat"
       -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false -ffp-contract=off -ffunction-sections -fdata-sections
       -I. -Iapp -Iexternal/JUCE/modules -DNDEBUG -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
       -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0 -DJUCE_MODAL_LOOPS_PERMITTED=0 -DJUCE_STRICT_REFCOUNTEDPOINTER=1)
cp LICENSE "$out/site/LICENSE.txt"
cp NOTICE "$out/site/NOTICE.txt"
python3 app/about/third_party_notices.py --app RibBit --juce external/JUCE \
    --modules juce_audio_basics juce_core juce_data_structures juce_events juce_graphics juce_gui_basics \
    --library "yyjson 0.13.0" MIT https://github.com/ibireme/yyjson "$yyjson" \
    --output "$out/site/THIRD-PARTY-NOTICES.txt"
python3 app/browser/assets.py "$out/assets" "$out/site"
version=${ICONSEQUENCE_BUILD_VERSION:-$(<cmake/VERSION)}
[[ $version =~ ^[0-9A-Za-z.-]+$ ]] || { echo "Invalid ICONSEQUENCE_BUILD_VERSION" >&2; exit 1; }
cmake -Dgit=git -Dsource="$PWD" -Dversion="$version" -Doutput="$out/assets/BuildInfo.h" -P app/about/write_build_info.cmake
flags+=("-DICONSEQUENCE_VERSION=\"$version\"" -I"$out/assets" '-DICONSEQUENCE_PRODUCT_NAME="RibBit"')
"$llvm/bin/clang++" -std=c++20 "${flags[@]}" -Wno-c23-extensions -c "$out/assets/assets.cpp" -o "$out/objects/assets.o"
flags+=(-I"$yyjson/src" -DYYJSON_DISABLE_FILE=1 -DYYJSON_DISABLE_UTILS=1
        -DYYJSON_DISABLE_INCR_READER=1 -DYYJSON_DISABLE_NON_STANDARD=1)
"$llvm/bin/clang" "${flags[@]}" -O2 -c "$yyjson/src/yyjson.c" -o "$out/objects/yyjson.o"
objects=("$out/objects/assets.o" "$out/objects/yyjson.o")
while read -r file; do
    object="$out/objects/${file//\//_}.o"
    objects+=("$object")
    echo "$file"
    compiler=("$llvm/bin/clang++" -std=c++20)
    case "$file" in
        *.c) compiler=("$llvm/bin/clang");;
    esac
    case "$file" in
        core/*|synth/*|export/*|app/browser/surface.cpp) compiler+=(-O1);;
        app/browser/graphics.cpp|*/juce_graphics_libpng.c) compiler+=(-O2 -mllvm -wasm-enable-sjlj);;
        app/browser/core.cpp|*/juce_gui_basics_[34].cpp) compiler+=(-O2);;
        app/browser/platform.cpp|app/app_mixer.cpp|app/app_synth.cpp) compiler+=(-O2);;
    esac
    "${compiler[@]}" "${flags[@]}" -c "$file" -o "$object"
done < "$out/sources"

"$ld" --no-entry --export=__wasm_call_ctors --export-memory --export=malloc --export=free \
    -z stack-size=4194304 --initial-memory=268435456 --strip-debug "${objects[@]}" \
    -L"$sys/lib/wasm32-emscripten" -lc++-wasmexcept -lc++abi-wasmexcept -lunwind-wasmexcept \
    -lc -ldlmalloc -lcompiler_rt-wasmsjlj -lstandalonewasm -o "$out/site/grid.wasm"
cp app/browser/site/* "$out/site/"
