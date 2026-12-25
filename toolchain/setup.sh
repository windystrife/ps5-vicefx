#!/bin/bash
# Fetch and prepare the local toolchain under toolchain/ (everything it downloads or builds is git-ignored):
#   ps5-payload-sdk/   ps5-payload-dev SDK v0.50 - the loader payload (native/one/build.sh), with the startup code
#                      of a later commit: v0.50's __kernel_init stops at firmware 14.22
#   sdk285/            ps5-payload-dev SDK v0.42 + link stubs for libSceAgc / libSceAgcDriver - the module
#   bin/ps5-native-tool  the module's SCE link step (native/tool)
# Needs: curl, git, make, unzip, clang/clang++ (the x86_64-sie-ps5 target), ld.lld. Safe to run again.
set -euo pipefail
TC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ "$(uname -s)" = "Darwin" ] && command -v brew >/dev/null 2>&1; then
  LLVM_P="$(brew --prefix llvm 2>/dev/null || true)"
  LLD_P="$(brew --prefix lld 2>/dev/null || true)"
  [ -d "$LLVM_P/bin" ] && export PATH="$LLVM_P/bin:$PATH"
  [ -d "$LLD_P/bin" ] && export PATH="$LLD_P/bin:$PATH"
fi
CLANG_BIN="${PS5_CLANG:-$(command -v clang)}"
CLANGXX_BIN="${CXX:-$(command -v clang++)}"
LLD_BIN="${LLD:-$(command -v ld.lld)}"
REL=https://github.com/ps5-payload-dev/sdk/releases/download
fetch() { # <version> <dir>
  [ -d "$TC/$2" ] && return 0
  mkdir -p "$TC/dl" "$TC/tmp-$2"
  curl -fsSL -o "$TC/dl/sdk-$1.zip" "$REL/$1/ps5-payload-sdk.zip"
  unzip -q "$TC/dl/sdk-$1.zip" -d "$TC/tmp-$2"
  mv "$TC/tmp-$2/ps5-payload-sdk" "$TC/$2"
  rmdir "$TC/tmp-$2"
}
fetch v0.50 ps5-payload-sdk
fetch v0.42 sdk285
# The SDK's startup code ends the program on a firmware it does not know. v0.50 knows up to 14.22 and dies before
# main() on 14.23, 14.40 and 14.42; the startup code from this commit (2026-12-17, "Added 14.42 Support") knows them.
# Build only crt over the v0.50 one. Once an SDK release carries 14.42, the zip alone is enough again.
# (Same approach as theghostonline1's PR #35; kept to crt only so the rest of the v0.50 toolchain is unchanged.)
SDK_CRT_COMMIT=dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0
if [ "$(cat "$TC/ps5-payload-sdk/crt-commit" 2>/dev/null)" != "$SDK_CRT_COMMIT" ]; then
  LLVM_CONFIG_BIN="${LLVM_CONFIG:-$(dirname "$(readlink -f "$CLANG_BIN")")/llvm-config}"
  rm -rf "$TC/tmp-sdk-crt" && git init -q "$TC/tmp-sdk-crt"
  git -C "$TC/tmp-sdk-crt" fetch -q --depth 1 https://github.com/ps5-payload-dev/sdk "$SDK_CRT_COMMIT"
  git -C "$TC/tmp-sdk-crt" checkout -q FETCH_HEAD
  make -s -C "$TC/tmp-sdk-crt/crt" LLVM_CONFIG="$LLVM_CONFIG_BIN" DESTDIR="$TC/ps5-payload-sdk" install > /dev/null
  echo "$SDK_CRT_COMMIT" > "$TC/ps5-payload-sdk/crt-commit"
  rm -rf "$TC/tmp-sdk-crt"
fi
# link stubs: the SDK has none for the two AGC libraries. They carry only the export names and the SONAME the SCE
# link step reads (toolchain/stubs/*.txt: what the driver archives and the module import); never deployed.
mkdir -p "$TC/dl"
for lib in libSceAgc libSceAgcDriver; do
  src="$TC/dl/stub-$lib.c"
  obj="$TC/dl/stub-$lib.o"
  sed 's/.*/__attribute__((visibility("default"))) void &(void){}/' "$TC/stubs/$lib.txt" > "$src"
  # -fno-visibility-from-dllstorageclass: the PS5 target otherwise hides every symbol not marked dllexport (clang 18:
  # stubs with no exports, every AGC call undefined at the module link)
  "$CLANG_BIN" --target=x86_64-sie-ps5 -fPIC -fvisibility=default -fno-visibility-from-dllstorageclass -c -o "$obj" "$src"
  "$LLD_BIN" -m elf_x86_64 --shared -soname="$lib.sprx" --hash-style=both -o "$TC/sdk285/target/lib/$lib.so" "$obj"
  rm -f "$src" "$obj"
done
mkdir -p "$TC/bin"
"$CLANGXX_BIN" -O2 -std=c++20 "$TC"/../native/tool/*.cpp -lz -o "$TC/bin/ps5-native-tool"
echo "toolchain ready: $TC (source toolchain/env.sh, or run toolchain/build-all.sh)"
