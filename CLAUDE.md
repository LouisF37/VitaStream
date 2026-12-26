# VitaStream

One PS Vita app with two streaming engines: a PC running Sunshine (from VitaMoon) and a PS5 or PS4 (from VitaPlay). Start with
[docs/design/architecture.md](docs/design/architecture.md) and [docs/BUILDING.md](docs/BUILDING.md).

## Rules

- **Neither engine changes how it streams** without a measurement on a real Vita that says why: they carry three months of tests.
  Working in the preview or in an emulator is not a measurement; say which one was used.
- **One door**: the app calls the PS5 engine only through `ps5/api/ps5_engine.h`. The engine gives facts; words (three languages) and
  drawing are the app's.
- **One engine at a time**: `ps5_rest()` before a game of the PC, the PC's stream closed before a PS5.
- **VitaMoon and VitaPlay are never written to**: `src/import.c` only reads their folders.
- **Nothing private**: the repository, its history and its builds are public. No name of a person, place, console or network, no
  address, no hour of a session, in files, commits or screenshots: made-up values. A public address is masked in the logs. Run
  `python3 tools/dev/private_check.py` before every push.
- **Never rewrite the history or force a push** without the maintainer's explicit agreement.
- Everything works by touch and with the buttons. No allocation for each picture. No closed dependency.
- Code, comments and logs in English. A log format of the PS5 engine has no `%zu`, `%jd` or `%td`.

## Before saying that something works

1. `tools/tests/run.sh`: logic, translations, documents.
2. `tools/ui-preview/run.sh`: every screen, three languages, two sizes, and the journeys. Look at the pictures of what changed.
3. The VPK builds without a warning in `src/`.

What only a Vita shows (picture, delay, sound, Wi-Fi, sleep) is written as "not tried on a Vita" until it is.

## Versions

The version is in `CMakeLists.txt`; what it brings in `CHANGELOG.md` and `docs/history/versions.json`; then
`python3 tools/dev/history.py`. Screenshots of the documents come from `tools/ui-preview` with its sample data.
