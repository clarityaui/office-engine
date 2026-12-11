#!/bin/bash
# Builds the office engine Preview draws documents with: LibreOffice for WebAssembly, with threads and without Qt, Writer,
# Calc and Impress in one module, and Clarity's kit bridge (clarity-bridge.cxx) built into the kit's start file.
#
#   build.sh <libreoffice-26.8.3.1.tar.xz> <work folder> <out folder>
#
# Runs on Linux (Ubuntu 24.04) with LibreOffice's build dependencies and Emscripten 4.0.10 active (emsdk_env.sh sourced).
# The tarball is checked against TDF's SHA-256. The four files Preview serves land in <out folder> with the engine's own
# LICENSE and NOTICE, which LibreOffice writes for what this build includes; resources/office-engine is where the package
# takes them from, and engine.cjs --pin pins them (engine.json).
set -euo pipefail
TARBALL=$1
WORK=$2
OUT=$3
HERE=$(cd "$(dirname "$0")" && pwd)
VERSION=26.8.3.1
SOURCE_SHA256=83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28
EMSCRIPTEN=4.0.10
[ "$(basename "$TARBALL")" = "libreoffice-$VERSION.tar.xz" ] || { echo "the tarball is not libreoffice-$VERSION.tar.xz"; exit 2; }

# A Windows PATH appended by WSL carries a mingw64 entry, which LibreOffice's configure reads as a build driven from Windows.
PATH=$(printf '%s' "$PATH" | tr ':' '\n' | grep -v '^/mnt/' | paste -sd:)
export PATH
[ "$(emcc -dumpversion)" = "$EMSCRIPTEN" ] || { echo "Emscripten $EMSCRIPTEN is not the active toolchain"; exit 2; }
echo "$SOURCE_SHA256  $TARBALL" | sha256sum -c -

mkdir -p "$WORK/tarballs" "$OUT"
LO=$WORK/libreoffice-$VERSION
[ -d "$LO" ] || tar xf "$TARBALL" -C "$WORK"
cd "$LO"

# --disable-emscripten-proxy-to-pthread keeps the engine's main on the page's thread; the bridge gives the kit a thread of
# its own instead, so no call from the page waits on its own thread for the office's loop.
cat > autogen.input <<EOF
--host=wasm32-local-emscripten
--disable-gui
--disable-gen
--disable-scripting
--disable-debug
--enable-sal-log
--disable-crashdump
--disable-pdfimport
--without-java
--without-help
--with-package-format=emscripten
--with-wasm-module=calc impress writer
--with-external-tar=$WORK/tarballs
--disable-emscripten-proxy-to-pthread
EOF

INIT=desktop/source/lib/init.cxx
EXPORTS=desktop/util/Executable_soffice_bin-emscripten-exports
[ -f "$INIT.orig" ] || cp "$INIT" "$INIT.orig"
[ -f "$EXPORTS.orig" ] || cp "$EXPORTS" "$EXPORTS.orig"
{ cat "$INIT.orig"; printf '\n'; tr -d '\r' < "$HERE/clarity-bridge.cxx"; } > "$INIT"
{ cat "$EXPORTS.orig"; printf '_clarity_kit_start\n_clarity_kit_post\n_clarity_callback_ptr\n_clarity_hook_ptr\n'; } > "$EXPORTS"

./autogen.sh
make

cd instdir/program
for mark in _clarity_kit_start _clarity_kit_post _clarity_callback_ptr _clarity_hook_ptr; do
  grep -q "$mark" soffice.js || { echo "the engine does not export $mark"; exit 1; }
done
qt=$(strings -n 6 soffice.wasm | grep -cE 'QWasm|qt_soffice|This program uses Qt|QObject' || true)
[ "$qt" = 0 ] || { echo "the engine carries Qt ($qt marks)"; exit 1; }
cp soffice.js soffice.wasm soffice.data soffice.data.js.metadata "$OUT/"
cp ../LICENSE ../NOTICE "$OUT/"
ls -la "$OUT"
