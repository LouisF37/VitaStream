<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/vitastream-logo-dark.svg">
    <img src="docs/assets/vitastream-logo-light.svg" alt="VitaStream" width="320">
  </picture>

  <h3>The games of your PC and of your PS5, on the PS Vita, in one app</h3>

  [![Platform](https://img.shields.io/badge/platform-PS%20Vita%20%7C%20PS%20TV-1B4A8F)](#requirements)
  [![License: AGPL v3](https://img.shields.io/badge/license-AGPLv3-blue.svg)](#licence)
</div>

---

VitaStream brings together two apps: [VitaMoon](https://github.com/LouisF37/VitaMoon), a Moonlight client that plays the
games of a PC running [Sunshine](https://github.com/LizardByte/Sunshine), and
[VitaPlay](https://github.com/LouisF37/Vitaki-VitaRPS5), a remote play client for the PS5 and the PS4 that comes from
VitaRPS5. One interface, VitaMoon's; two streaming engines, taken as they are.

**This is a first beta.** It lays the foundations: it was checked on a PC and in an emulator, and has not run on a real
Vita yet. VitaMoon and VitaPlay stay installed next to it, untouched.

En français : [le guide](docs/GUIDE-FR.md).

<div align="center">
  <img src="docs/screenshots/games.png" alt="Games: the last game of the PC, and the PS5 beside it" width="48%"/>
  <img src="docs/screenshots/ps5.png" alt="PS5: the state of each console, one press to play" width="48%"/>
  <img src="docs/screenshots/sessions.png" alt="Sessions: the games of the PC and of the PS5 in one list" width="48%"/>
  <img src="docs/screenshots/settings.png" alt="Settings: a tab for the PC, one for the PS5" width="48%"/>
  <img src="docs/screenshots/waves.png" alt="The theme Waves" width="48%"/>
  <img src="docs/screenshots/light.png" alt="The theme Light thread" width="48%"/>
</div>

<sub>Rendered on a PC by `tools/ui-preview` with sample data: the names, addresses and figures are made up.</sub>

## What it does

- **Games**: the last game of the PC and the PS5, each one press away, then all the games of the PC.
- **PC**: everything of VitaMoon 2.0.0-rc.3.
- **PS5**: everything of VitaPlay's streaming: at home, by a direct link or through PlayStation; wake-up from rest mode;
  the microphone, the motion sensors, three button layouts; the test options and the automatic test.
- **Sessions**: both in one list, with the same rating.
- **Seven themes**: VitaMoon's five skies, VitaPlay's *Light thread* and VitaRPS5's *Waves*, these two in five colours.
- **English, French, Spanish.**

One engine runs at a time: the PS5's search stops while a game of the PC is played, and the other way round.

## Requirements

- A PS Vita or PS TV that can install homebrew `.vpk` files (VitaShell).
- For the PC: Sunshine. For the console: a PS5 or a PS4 with Remote Play turned on.

## Install

Copy the `.vpk` to the Vita and install it with VitaShell. VitaStream has its own title ID (`VSTRM0001`) and data folder
(`ux0:data/vitastream`).

On its first start it copies the settings, the PCs, the games and the sessions of VitaMoon, then the consoles, the settings
and the sessions of VitaPlay (or of VitaRPS5). Nothing has to be paired again. Both folders are only read.

## More

- [The guide](docs/GUIDE.md) · [en français](docs/GUIDE-FR.md)
- [How the code works](docs/design/architecture.md), [building it](docs/BUILDING.md)
- [What each version changed](CHANGELOG.md) · [the journey](docs/HISTORY.md) · [en français](docs/HISTORIQUE.md)

## Origins

- The PC side: VitaMoon, from [vita-moonlight](https://github.com/xyzz/vita-moonlight) (xyzz), itself from Moonlight Embedded
  (Iwan Timmer), with [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c).
- The PS5 side: VitaPlay, from VitaRPS5 (Mauricio), from Vitaki, from [Chiaki](https://git.sr.ht/~thestr4ng3r/chiaki) (Florian
  Maerkl) and chiaki-ng.
- Ideas from juanjsebgarcia, dubleyu, NowaLone and alex4580 ([what was taken](docs/design/pc/forks.md)).

## Licence

VitaStream as a whole is under the [GNU Affero General Public License, version 3](LICENSE): the PS5 engine (`ps5/`) is, with
Chiaki's exception for OpenSSL ([its text](ps5/LICENSES/AGPL-3.0-only-OpenSSL.txt)). The files that come from VitaMoon stay under
the [GNU General Public License, version 3 or later](LICENSE.GPL-3.0), which allows this combination (section 13). The fonts and
the libraries keep their own licences.

Not affiliated with Moonlight, Sunshine, NVIDIA or Sony Interactive Entertainment.
