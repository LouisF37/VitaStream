# How VitaStream is built

VitaStream is VitaMoon with a second engine. Two projects meet in one program, and the rule is that neither engine changes how it
streams: three months of measurements were made with each, and they stay valid only if the code that streams stays the same.

```
src/              the app: menus, themes, settings, translations (from VitaMoon)
src/gui/ps5_*.c   the screens and the drawing of the PS5
src/, libgamestream/, third_party/moonlight-common-c/   the PC engine (VitaMoon 2.0.0-rc.3)
ps5/              the PS5 engine (VitaPlay, branch vitaplay-0.1): Chiaki, the decoder, the display, the network
ps5/api/ps5_engine.h   the only door between the two
```

- The PC side: [pc/architecture.md](pc/architecture.md), [pc/streaming.md](pc/streaming.md),
  [pc/performance.md](pc/performance.md), [pc/hardware.md](pc/hardware.md), [pc/forks.md](pc/forks.md).
- The PS5 side: [architecture](../../ps5/docs/architecture.md), [streaming](../../ps5/docs/streaming.md),
  [playing through PlayStation](../../ps5/docs/psn.md).

## One object, one door

Both projects have a `config.c`, a `video.c`, an `audio.c`, and functions with the same names. Rather than renaming, the PS5 engine is
built apart, with its own options, and joined with its libraries into one object (`ps5/vita/join.cmake`); every symbol that is not in
`ps5_engine.h` then becomes local. Two versions of a library live side by side without meeting. The engine asks the app for one thing
only: vita2d.

The engine gives facts and never a sentence or a drawing: states, figures, a reason why it stopped. The app has the words, in three
languages, and the look. A message of the engine that has no words in the app shows as a fact with its number, not in English.

## One engine at a time

The decoder, the audio port, the display and the threads' cores are the same hardware. So:

- before a game of the PC, `ps5_rest()` ends a finished session of the PS5 and stops the search for consoles; `ps5_wake()` starts it again;
- before a PS5, a paused game of the PC has its stream closed (after a question). The game stays open on the PC;
- a connection waits, up to 25 seconds, for the last session to close.

`tools/ui-preview/journeys.c` checks it (`j_ps5_while_paused`).

## Memory

The heap is 80 MB (`_newlib_heap_size_user`, `src/main.c`). VitaPlay asked for 64, VitaMoon for 32; both are never in use together, but
the menus and covers stay loaded during a session.

## What is saved, and where

| In `ux0:data/vitastream` | |
|---|---|
| `vitastream.conf` | the settings, in VitaMoon's format |
| a folder for each PC | its address, its keys, its games |
| `stats/`, `logs/` | the sessions of the PC and the app's logs |
| `ps5/chiaki.toml`, `ps5/sessions.txt`, `ps5/logs/` | the settings and the consoles of the PS5 engine, its sessions, its logs, in VitaPlay's formats |

The formats are the two apps' own, so the first start only copies files (`src/import.c`), and never writes in their folders. The settings
both sides have (language, statistics, connection warning, confirm button) are the app's; it hands them to the engine.

## Later

In the order in which they are worth it, each behind its own measurements: one decoder and one display for both; one writer for the
sessions; one library of networking. Nothing of it is needed for the app to work.
