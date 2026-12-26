# The VitaStream guide

VitaStream shows on the PS Vita the games of a PC running [Sunshine](https://app.lizardbyte.dev/Sunshine) and those of a PS5 or
a PS4, at home or over the Internet. This guide describes version **0.1.0-beta.1**. The installed version shows at the bottom left
when the menu is selected, and in *Help > About*.

En français : [GUIDE-FR.md](GUIDE-FR.md) · The journey, version after version: [HISTORY.md](HISTORY.md)

- [Install](#install) · [Add a PC](#add-a-pc) · [Add a PS5](#add-a-ps5) · [Buttons](#buttons)
- [The six sections](#the-six-sections) · [During the game](#during-the-game) · [Settings](#settings)
- [Playing away](#playing-away) · [When something is wrong](#when-something-is-wrong)

## Install

Copy `vitastream-v<version>.vpk` to the Vita and install it with VitaShell. VitaStream has its own bubble and its own folder
(`ux0:data/vitastream`): it installs next to VitaMoon and VitaPlay without changing them.

**On its first start** it copies what it finds: VitaMoon's PCs, games, settings and sessions; VitaPlay's consoles, settings, button
layouts, PlayStation sign-in and sessions (or VitaRPS5's). Nothing has to be paired again. The copy is made once: what you change
later in one app does not change in the other.

**Do not give anyone the whole folder `ux0:data/vitastream`**: it holds the keys with which the Vita connects to your PCs and your
consoles. The report of a session and the logs of the PS5 do not.

## Add a PC

Install Sunshine on the PC and leave it running. On the Vita, *PC > Add a PC*: VitaStream finds the PC, shows a code to type in
Sunshine's page (`https://<address of the PC>:47990`, *PIN* tab), then tests the connection. The games shown are those that Sunshine
publishes: its page, *Applications*, *Add New*.

## Add a PS5

1. **On the console**: *Settings > System > Remote Play*, turn it on. To wake it up from the Vita: *System > Power Saving > Features
   Available in Rest Mode*, *Stay Connected to the Internet* and turning on from the network.
2. **On the Vita**: *PS5 > Add a PS5*. Choose the console, or type its address.
3. **The code**: on the console, *Remote Play > Link Device*. Type its eight digits.

The console wants to know which account pairs: the Vita must be signed in to the same PlayStation account, in its own settings.
Otherwise, type the account's number in *Settings > PS5 > Account and network*. A PS4 is added the same way.

## Buttons

| Button | Effect |
|---|---|
| Arrows | move |
| ✕ | open, choose |
| ○ | go back; from a section, to the menu |
| △ | the options of what is selected |
| L, R | change tab (Settings) |

Everything also works by touch: a first touch selects, a second one opens.

## The six sections

**Games.** The large card goes on with the last game of the PC; beside it, the PS5 played last, one press away. Below, all the
games of the PC.

**PC.** Your PCs and their state. △: wake up, test the connection, *At home* or *Away*, change the address, rename, forget.

**PS5.** Your consoles: *Powered on*, *Rest mode*, *Away* or *Not here*. ✕ connects, and wakes the console up if needed. △: choose the way
(home network, direct link, PlayStation), the address of your box, rename, pair again, forget.

**Sessions.** The games of the PC and of the PS5 in one list, with the same rating, the figures and one piece of advice. △ on a
game of the PC: its report on a phone. △ on a game of the PS5: the logs on a phone.

One engine runs at a time. Starting a PS5 while a game of the PC is paused ends its stream, after a question; the game stays open on
the PC.

## During the game

| | Game of the PC | PS5 |
|---|---|---|
| In-game menu | **L + R + SELECT**, or three fingers on the screen | **L + R + START**, or three fingers on the screen |
| Pause | **START + L + R** | |
| Keyboard | **START + left** | opens when the PS5 waits for a text (test option) |
| Mute the microphone | | hold **L + R + SELECT**, or touch its icon |

The PS5's menu: resume, the PS button, the touch pad, the display, the statistics, *Full quality again* (restarts the connection
when the PS5 has lowered its bitrate), the tests, leave the game (two presses).

## Settings

| Tab | What is there |
|---|---|
| **General** | language, statistics, connection warning, confirm with circle: for both |
| **PC** | connection, reconnection, display, resolution, pictures a second, bitrate, go on after a loss, fill the screen |
| **PC controls** | the controller the PC sees, touch screen, rear pad, corners, motion sensors, keyboard |
| **PS5** | profile, resolution, bitrates, display, connect at launch; then *Buttons and microphone*, *Account and network*, *When the Wi-Fi fails*, *Test options* |
| **Look** | seven themes, colour, text size, sky, transitions, sounds |
| **Advanced** | what to touch only for a precise reason, for the PC |

**The themes**: VitaMoon's five skies, *Light thread* (VitaPlay) and *Waves* (VitaRPS5). These two come in Ocean, Ember, Orchid, Moss and
Graphite.

## Playing away

**The PC.** Open Sunshine's ports on your box, towards the PC: TCP 47984, 47989, 48010 and UDP 47998 to 48000. Never 47990, its settings
page. Play once at home: the address of the box is kept. The PC cannot be woken up from the Internet.

**The PS5, through PlayStation.** *PS5 > PlayStation account*: you sign in once, on a phone, and the password never goes through the Vita.
Nothing to open on the box.

**The PS5, by the direct link.** Often quicker. Open on the box, towards the console: TCP 9295 and UDP 9296, 9297, 9302, 9303. VitaStream
tries this way first.

## When something is wrong

| What you see | What to try |
|---|---|
| Stutter or stops | the session says what to try. On the Vita, turn off Wi-Fi power saving and Bluetooth; come closer to the box |
| The PS5 is *Not here* | is it on or in rest mode, on the same network? otherwise, *Add a PS5 > Type its address* |
| "already used from afar" | wait a minute: the console has not let the last session go |
| The PC does not appear | is Sunshine running? same network? otherwise, type its address |

**To report a problem.** Game of the PC: *Sessions*, △, *Report on a phone*. PS5: *Sessions*, △, *Logs on a phone*. The phone, on the same
Wi-Fi, reads the code and downloads a file without address or password. They are also in `ux0:data/vitastream/logs`, `stats` and
`ps5/logs`.
