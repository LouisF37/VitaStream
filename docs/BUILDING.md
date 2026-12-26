# Building

## What is needed

[VitaSDK](https://vitasdk.org) with vdpm's bootstrap, its libraries, then two more that it does not package:

```sh
git clone --depth 1 https://github.com/vitasdk/vdpm.git && cd vdpm
./bootstrap-vitasdk.sh --install-dir /usr/local/vitasdk
export VITASDK=/usr/local/vitasdk PATH="$VITASDK/bin:$PATH"
vdpm install zlib bzip2 expat openssl curl opus libpng libjpeg-turbo freetype libvita2d
```

On the computer: CMake, `protoc` (`protobuf-compiler` on Ubuntu), Python 3 with `protobuf` and `grpcio-tools` (they write the
messages of the PS5 at build time).

## Build the VPK

```sh
git clone --recurse-submodules <this repository> VitaStream && cd VitaStream
tools/dev/ps5_libs.sh          # once: json-c and miniupnpc, for the PS5 engine
cmake -S . -B build
cmake --build build -j
```

The result is `build/vitastream.vpk`, and `build/vitastream.elf` with the debug symbols, for crash dumps. The menu shows the
version at the bottom left; the first lines of the logs say the build (`branch-commit`).

The build has two parts: the PS5 engine (`ps5/`), with its own options, joined into one object, `ps5_engine.o`; then the app and
the PC engine, linked with it ([design/architecture.md](design/architecture.md)).

## Checking without a Vita

| Command | What it does |
|---|---|
| `tools/tests/run.sh [folder]` | the logic, built for the PC with AddressSanitizer and UBSan; the translations; the documents |
| `tools/ui-preview/run.sh [folder]` | draws every screen in three languages and two text sizes, reports the text that does not fit, and plays journeys through the real menus against an imitation of Sunshine and of a PS5 |
| `python3 tools/dev/private_check.py` | looks for names, addresses and keys in what is about to be published. Before every push |

The real app also starts in the emulator [Vita3K](https://vita3k.org): menus, settings, copying from VitaMoon and VitaPlay. A stream
does not: only a Vita says anything about the picture, the delay and the sound.

## Developer scripts (`tools/dev`)

Set the Vita's address in `VITA_IP` or in `tools/dev/vita_ip.txt` (not committed).

| Script | Use |
|---|---|
| `ps5_libs.sh` | builds json-c and miniupnpc in the SDK |
| `deploy-vpk.sh`, `deploy-eboot.sh` | send the VPK, or only the program, to the Vita |
| `crash-dump.sh` | fetches the newest `psp2core` dump and decodes it against `build/vitastream.elf` |
| `history.py` | writes the history pages from `docs/history/versions.json`, and checks them |

## Translations

The texts are written in English in the sources (`N_("...")`, `tr("...")`); their French and Spanish are in the table of
`src/i18n.c`. `python3 tools/i18n/check.py`, run by the tests, fails on a text without a translation.

## Images

`tools/art/make_brand.py` draws the logo and the images made from it; `tools/art/make_icons.py` the menu icons;
`tools/make_background.py` the five skies.
