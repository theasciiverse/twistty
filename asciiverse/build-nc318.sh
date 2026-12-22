#!/bin/sh
# Builds ./twistty (./twistty.exe on Windows) on macOS and Windows, called
# by asciiverse/build.sh there; XaoS's recipe (theasciiverse/xaos-terminal,
# asciiverse/build.sh). notcurses-core 3.0.18 is compiled from its sources
# with asciiverse/nc318/include/ in place of its CMake and linked in
# statically.
#   CC_ARCH=arm64 sh asciiverse/build.sh     (or x86_64) on macOS: the
#       system's ncurses, zlib and iconv; GNU libunistring from source
#   sh asciiverse/build.sh   in an MSYS2 UCRT64 or CLANGARM64 shell: MSYS2's
#       static ncurses, zlib, libunistring and libiconv
#       (.github/workflows/release.yml installs them)
set -eu
NOTCURSES=3.0.18
NOTCURSES_COMMIT=9a508f418cd4f45327acb8e2a5fdc4708476f24b
UNISTRING=1.3
UNISTRING_SHA256=8ea8ccf86c09dd801c8cac19878e804e54f707cf69884371130d20bde68386b7

windows=""
case "${MSYSTEM:-}" in UCRT64|MINGW64|CLANG64|CLANGARM64) windows=1 ;; esac
root=$(cd "$(dirname "$0")/.." && pwd)
deps="$root/av-build"
prefix="$deps/prefix"
mkdir -p "$deps" "$prefix/lib" "$prefix/include"
jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
cc=${CC:-cc}
cflags="-O3 -ffast-math${CC_ARCH:+ -arch $CC_ARCH}"
host=""
if [ "$(uname)" = Darwin ]; then
  case "${CC_ARCH:-$(uname -m)}" in
    arm64) host=aarch64-apple-darwin ;;
    *) host=x86_64-apple-darwin ;;
  esac
fi
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

lic="$deps/licenses"
rm -rf "$lic" && mkdir -p "$lic"

if [ -z "$windows" ] && [ ! -f "$prefix/lib/libunistring.a" ]; then
  t="$deps/libunistring-$UNISTRING.tar.gz"
  [ -f "$t" ] || curl -sfL -o "$t" "https://ftp.gnu.org/gnu/libunistring/libunistring-$UNISTRING.tar.gz"
  [ "$(sha256 "$t")" = "$UNISTRING_SHA256" ] || { echo "libunistring: wrong sha256" >&2; exit 1; }
  rm -rf "$deps/libunistring-$UNISTRING" && tar -xzf "$t" -C "$deps"
  (cd "$deps/libunistring-$UNISTRING" && CFLAGS="-O2${CC_ARCH:+ -arch $CC_ARCH}" ./configure -q \
     --disable-shared --prefix="$prefix" ${host:+--host=$host} >/dev/null &&
     make -s -j "$jobs" >/dev/null && make -s install >/dev/null)
fi

nc="$deps/notcurses-$NOTCURSES"
if [ ! -d "$nc" ]; then
  git -c advice.detachedHead=false clone -q --depth 1 -b "v$NOTCURSES" https://github.com/dankamongmen/notcurses "$nc"
  [ "$(git -C "$nc" rev-parse HEAD)" = "$NOTCURSES_COMMIT" ] || { echo "notcurses: wrong commit" >&2; exit 1; }
  for p in "$root"/asciiverse/nc318/patches/notcurses-*.patch; do git -C "$nc" apply "$p"; done
fi
rm -rf "$deps/nc-obj" && mkdir -p "$deps/nc-obj"
ncdefs=""
[ -n "$windows" ] && ncdefs="-DNCURSES_STATIC -I$MINGW_PREFIX/include/ncursesw"
for f in "$nc"/src/lib/*.c "$nc"/src/compat/compat.c; do
  # shellcheck disable=SC2086
  "$cc" $cflags -std=gnu2x -w -DNDEBUG $ncdefs -I"$root/asciiverse/nc318/include/notcurses" \
    -I"$nc/include" -I"$nc/src" -I"$prefix/include" -c "$f" -o "$deps/nc-obj/$(basename "$f" .c).o"
done
rm -f "$prefix/lib/libnotcurses-core318.a"
ar rc "$prefix/lib/libnotcurses-core318.a" "$deps"/nc-obj/*.o
ranlib "$prefix/lib/libnotcurses-core318.a"

cp "$nc/COPYRIGHT" "$lic/notcurses.txt"
if [ -n "$windows" ]; then
  exe=twistty.exe
  libs="-lnotcurses-core318 -lncursesw -lunistring -liconv -lz -lm -lpthread -lws2_32 -lwsock32 -lsecur32"
  static="-static" defs="-DNCURSES_STATIC"
  for p in ncurses libunistring libiconv zlib; do
    d="$MINGW_PREFIX/share/licenses/$p"
    [ -d "$d" ] || continue
    find "$d" -type f | while read -r f; do
      cp "$f" "$lic/$p-$(basename "$f").txt"
    done
  done
else
  exe=twistty
  libs="-lnotcurses-core318 -lncurses -lunistring -liconv -lz -lm -lpthread"
  static="" defs=""
  cp "$deps/libunistring-$UNISTRING/COPYING.LIB" "$lic/libunistring-LGPL-3.0.txt"
  cp "$deps/libunistring-$UNISTRING/COPYING" "$lic/libunistring-GPL-3.0.txt"
fi
cd "$root"
rm -f "$exe"
# shellcheck disable=SC2086
"$cc" $cflags -Wall $defs -I"$prefix/include" -I"$nc/include" \
  3d.c CAM-curses-ascii-matcher/CAM.c menu.c $static -L"$prefix/lib" $libs -o "$exe"
if command -v strip >/dev/null; then strip "$exe"; else llvm-strip "$exe"; fi
if [ "$(uname)" = Darwin ]; then
  otool -L "$exe"
  if otool -L "$exe" | tail -n +2 | grep -v -E "^\s*/(usr/lib|System/Library)/"; then
    echo "$exe links a library outside the system" >&2; exit 1
  fi
fi
echo "built $exe"
