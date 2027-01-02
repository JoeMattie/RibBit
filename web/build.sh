#!/bin/sh
# LLVM 22, wasm-ld and CMake 3.25+. Pass a dedicated build directory outside the checkout.
set -eu
src=$(cd "$(dirname "$0")" && pwd)
mkdir -p "${1:?Usage: web/build.sh BUILD_DIRECTORY}"
out=$(cd "$1" && pwd)
export LLVM=${LLVM:-$(dirname "$(dirname "$(command -v clang++)")")}
export WASM_LD=${WASM_LD:-$(command -v wasm-ld)}
export WASI_DEPS="$out/deps"
: "${WASM_LD:?Set WASM_LD to the path of wasm-ld}"

mkdir -p "$WASI_DEPS/resource"
cd "$WASI_DEPS"
fetch() {
    if [ ! -f "$1.tar.gz" ]; then
        curl -fsSL "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-32/$1.tar.gz" -o "$1.part"
        mv "$1.part" "$1.tar.gz"
    fi
    printf '%s  %s.tar.gz\n' "$2" "$1" | shasum -a 256 -c -
    if [ ! -d "$1" ]; then tar xzf "$1.tar.gz"; fi
}
fetch wasi-sysroot-32.0 f2537f6e5804f7f24e32dd140e9371e9670a9fd2646b6a813ddb896b29954b12
fetch libclang_rt-32.0 e42ba168766a4a1161d44b740d22c336b39424190ca7a672acbd8b71b8d4372a
ln -sfn "$("$LLVM/bin/clang++" -print-resource-dir)/include" resource/include
ln -sfn ../libclang_rt-32.0 resource/lib

cmake -S "$src" -B "$out/build" -DCMAKE_TOOLCHAIN_FILE="$src/wasi.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build "$out/build" --parallel 3
mkdir -p "$out/dist"
cp "$out/build/engine.wasm" "$out/dist/"
for file in "$src"/index.html "$src"/*.js "$src"/*.css; do
    if [ -f "$file" ]; then cp "$file" "$out/dist/"; fi
done
cp "$src/manifest.webmanifest" "$src"/../app/browser/site/ribbit-*.png "$out/dist/"
