# Changelog

Every version of VitaStream, the newest first. Those of the two apps it comes from are in their own repositories:
[VitaMoon](https://github.com/LouisF37/VitaMoon/blob/main/CHANGELOG.md),
[VitaPlay](https://github.com/LouisF37/Vitaki-VitaRPS5).

<!-- versions -->
- **0.1** "First light": [0.1.0-beta.1](#010-beta1-first-light-2026-12-26)
<!-- /versions -->

## 0.1.0-beta.1 "First light" (2026-12-26)

The foundations: VitaMoon 2.0.0-rc.3 and VitaPlay's engine (branch `vitaplay-0.1`) in one app. Checked on a PC and in an
emulator, not on a Vita yet.

### One app

- **Its own app**: title ID `VSTRM0001`, folder `ux0:data/vitastream`, next to VitaMoon and VitaPlay.
- **The first start copies what is there**: VitaMoon's settings, PCs, games, sessions and last session of each game;
  VitaPlay's consoles, settings, button layouts, sign-in and sessions (VitaRPS5's, without VitaPlay). Both are only read.
- **Without either**, it asks what to play on first: a PC, or a PS5.
- **One engine at a time**. A game of the PC in pause ends its stream before a PS5 starts; it stays open on the PC.

### The PS5 in VitaMoon's interface

- **Games**: the console played last has its card beside the last game of the PC.
- **PS5**, a new section: the state of each console, its options, adding one in two steps, the PlayStation account.
- **Connecting**: three steps and the moon that fills; the wake-up, the way taken and the wait for a busy console are said.
  When it fails: one piece of advice, and how each way went.
- **Over the game**: the statistics, the alerts, the microphone and the menu in the same look as the PC's.
- **Sessions**: the games of the PS5 among those of the PC, with the same rating.
- **Settings**: a tab for the PS5. What concerns only the PC is now in its own tab.
- **The logs of the PS5** go to a phone through a QR code (*Settings, PS5, Logs on a phone*).

### Look

- **Seven themes**: the five skies, then *Light thread* (VitaPlay) and *Waves* (VitaRPS5), each in five colours.
- **A logo**: VitaMoon's disc, VitaPlay's play sign and its wave.

### Under the hood

- The PS5 engine is built with its own options and joined into one object that only shows the calls of
  `ps5/api/ps5_engine.h`: nothing of it can meet the PC's engine by accident.
- The heap is 80 MB: the PS5 engine was measured with 64, the PC's with 32.
- A finished session of the PS5 is let go before a game of the PC, and a connection waits by itself for the last session to
  close.
