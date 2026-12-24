# RainFM

A free, open firmware for the M-VAVE FM-1. Current version: **0.5**, based on **SLOOP 2.8.5**. The screens on the device are in Portuguese.

- **Play it in the browser and install it over USB:** https://hericdk.github.io/RainFM/
- **Firmware file:** [`release/rainfm-0.5.fwsc`](release/rainfm-0.5.fwsc)
- **Licence:** GPL-3.0-only, like SLOOP and Felucca

![RainFM's opening screen](media/abertura.png)

## Install

1. Back up your music first, with the editor of the firmware that is on the device.
2. Connect the FM-1 to the computer with a USB data cable, no hub.
3. Open [the page](https://hericdk.github.io/RainFM/) in Chrome or Edge, press **Instalar o RainFM** (Install RainFM) and allow MIDI access.

It takes about 2 minutes. Do not unplug or switch off while it writes: the screen may go black.

Or from a terminal, on macOS, with this repository on your computer:

```bash
cd firmware && python3 tools/fm1_install.py ../release/rainfm-0.5.fwsc
```

**For the FM-1 only. At your own risk, no warranty.** Version 0.5 was installed on a single FM-1, with the command-line tool. The web page uses the same update process, but it has not been tested on a real FM-1 yet.

If something goes wrong:

- **The cable came out while writing:** plug it back in and press Install again. It carries on.
- **It does not start properly:** switch off, hold **OCT−** alone, switch on, and install again.
- **The screen says CHIP DESCONHECIDO** (unknown chip): do not install.

## What is in it

- 190 sounds, with drawings that answer the keys
- A creator that builds tunes in 45 styles: forró, samba, house, drill and others
- A mixer where it rains harder on the louder track
- ÓRBITA, grains of the sound circling in a ring, and ECLIPSE, one effect for the whole song
- Two sounds on one track, one for each hand
- An opening that changes every time you switch it on

To hear a finished tune: press HOME twice, then PLAY twice.

## What is in this repository

| Folder | What |
|---|---|
| `firmware/` | the complete source of the firmware ([how to build](firmware/BUILDING.md)) |
| `release/` | the file to install |
| `sim/` | the FM-1 in the browser: the same firmware, compiled to WebAssembly |
| `install/` | the USB installer of the page |
| `web/gerador/` | the styles of the creator, which the build turns into C |

Built from this source, the package is identical to the one in `release/`:

```
sha256  97439910d687c95a587367f271959d4cdecbd84f06451c284fd588ee9254c998
```

## Credits

- **RainFM:** [hericdk](https://github.com/hericdk)
- **[SLOOP](https://github.com/isod89/sloop-fm1)**, by isod89, the firmware it is built on
- **[Felucca](https://github.com/hugelton/Felucca)**, by Leo Kuroshita (Hügelton Instruments), where SLOOP comes from
- **Recordings, font and libraries:** see [CREDITS.md](CREDITS.md)

If you use this code, keep the licence and these credits.

M-VAVE and FM-1 are trademarks of their owners. RainFM is not affiliated with them.
