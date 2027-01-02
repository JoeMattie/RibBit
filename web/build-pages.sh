#!/bin/bash
# Run from the extracted revision, with its pinned JUCE checkout in external/JUCE.
set -euo pipefail
mkdir -p "${1:?Usage: web/build-pages.sh BUILD_DIRECTORY}"
out=$(cd "$1" && pwd)
web/build.sh "$out/classic"
mkdir -p "$out/dist/classic"
cp "$out/classic/dist/"* "$out/dist/classic/"

# Use the prebuilt Emscripten headers, runtime libraries and notices. Both
# platforms compile with LLVM 22, using the same wasm exception ABI.
archive="$out/emscripten-4.0.23.tar.xz"
if [[ ! -f "$archive" ]]; then
    curl -fsSL https://storage.googleapis.com/webassembly/emscripten-releases-builds/linux/aaa43392544d695232b70eda706d751f18980c2a/wasm-binaries.tar.xz -o "$archive.part"
    mv "$archive.part" "$archive"
fi
echo "5f1565fe45a1223cedf3b0300f5089c2c64954d2895b2aaedc85043c719be965  $archive" | shasum -a 256 -c -
tar -xJf "$archive" -C "$out" install/emscripten/cache/sysroot \
    install/emscripten/LICENSE install/emscripten/system/lib/libc/musl/COPYRIGHT
emscripten="$out/install/emscripten"
export EM_SYSROOT="$emscripten/cache/sysroot"
app/browser/build.sh "$out/browser"
cp "$out/browser/site/"* "$out/dist/"

{
    printf '\nEmscripten\n\n'
    cat "$emscripten/LICENSE"
    printf '\nmusl\n\n'
    cat "$emscripten/system/lib/libc/musl/COPYRIGHT"
} >> "$out/dist/THIRD-PARTY-NOTICES.txt"
python3 web/tests/runtime_notices.py "$out/dist" "$emscripten"
python3 web/tests/home_screen.py "$out/dist"
