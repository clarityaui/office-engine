# office-engine

LibreOffice 26.8.3.1 built for WebAssembly, as [Clarity AUI](https://github.com/clarityaui/releases)'s Preview runs it to
draw and edit Word files, sheets and decks: threads on, no Qt, Writer, Calc and Impress in one module, and a small bridge
that runs every LibreOfficeKit call on a thread of the engine's own.

This repository is the engine's source as built. `build.sh` builds it from The Document Foundation's source tarball, and
`clarity-bridge.cxx` is the bridge it appends to LibreOffice's `desktop/source/lib/init.cxx`. Each built engine is a
release.

## The releases

A release holds the six files Clarity ships in its `office-engine` folder:

| File | What it is |
| --- | --- |
| `soffice.js`, `soffice.wasm`, `soffice.data`, `soffice.data.js.metadata` | the engine |
| `LICENSE`, `NOTICE` | the licence and notices LibreOffice writes for what this build includes: MPL 2.0, and those of the libraries and fonts inside it |

A release is named after the LibreOffice version and eight hex of a SHA-256 over every file's name and hash, as in
`v26.8.3.1-33a6c623`, so a rebuilt engine is always a new release. Clarity pins each file by its SHA-256 and size and
takes no other bytes.

## Building it

On Linux (Ubuntu 24.04) with LibreOffice's build dependencies and Emscripten 4.0.10 active:

```bash
source ~/emsdk/emsdk_env.sh
bash build.sh libreoffice-26.8.3.1.tar.xz ~/lowa ~/lowa/out
```

`build.sh` checks the tarball against its SHA-256
(`83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28`) and the toolchain's version, builds, checks that the
engine exports the bridge and carries no Qt, and copies the six files into the out folder. A first build takes about an
hour on 16 cores and 8 GB of disk; LibreOffice fetches its third-party tarballs into the work folder.

## The kit bridge

`clarity-bridge.cxx` is appended to `desktop/source/lib/init.cxx`, and its four functions are exported:

| Export | What it does |
| --- | --- |
| `_clarity_kit_start()` | starts the kit thread; the page hears `Module.clarityKitReady()` once it runs |
| `_clarity_kit_post(job)` | runs one kit call on the kit thread; the page hears `Module.clarityDone(job)` |
| `_clarity_callback_ptr()` | the kit callback that hands each event to `Module.clarityCallback(type, payload, view)` on the page's thread |
| `_clarity_hook_ptr()` | `libreofficekit_hook_2`, for the first job |

A job is fourteen 32-bit words: `[0]` a function of the engine's table, `[1]` the argument count (low byte) and which
arguments are 64-bit (one bit each from bit 8), `[2..11]` the arguments, `[12]` the result, `[13]` 1 when the call threw.

Every kit call goes through the kit thread. The page's thread is the one that hands threads to the engine, so a call that
waited there for the office's loop could wait for a thread nobody hands out; on the kit thread, a start that stalls leaves
the page free to say so.

## Licence

The build script and the bridge are under the Mozilla Public License 2.0 ([LICENSE](LICENSE)); the bridge becomes part of
`desktop/source/lib/init.cxx`, a LibreOffice file under the same licence. The engine in each release is LibreOffice's,
under MPL 2.0 and the licences its `LICENSE` and `NOTICE` name.
