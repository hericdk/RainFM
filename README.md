# RainFM

A free, open firmware for the M-VAVE FM-1. Current version: **0.5**, based on **SLOOP 2.8.5**. The screens on the device are in Portuguese.

- **Play it in the browser and install it over USB:** https://hericdk.github.io/RainFM/
- **Firmware file:** [`release/rainfm-0.5.fwsc`](release/rainfm-0.5.fwsc)
- **Licence:** GPL-3.0-only, like SLOOP and Felucca

![RainFM's opening screen](media/abertura.gif)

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

<table>
<tr>
<td width="33%" valign="top"><img src="media/abertura.gif" width="100%" alt="abertura"><br>The opening changes every time you switch it on</td>
<td width="33%" valign="top"><img src="media/criador.gif" width="100%" alt="criador"><br>The creator builds tunes in 45 styles</td>
<td width="33%" valign="top"><img src="media/mesa.gif" width="100%" alt="mesa"><br>The mixer: it rains harder on the louder track</td>
</tr>
</table>

Two sounds can share one track, one for each hand. To hear a finished tune: press HOME twice, then PLAY twice.

## Each kind of sound has its own drawing

There are 190 sounds. Here are eight, recorded from the real firmware. The voice says "chuva", Portuguese for rain: [hear it](https://hericdk.github.io/RainFM/#ouvir).

<table>
<tr>
<td width="25%" valign="top"><img src="media/voz.gif" width="100%" alt="voz"><br>FALA: spell on the keys and it says the word. Here, “chuva”, Portuguese for rain</td>
<td width="25%" valign="top"><img src="media/piano.gif" width="100%" alt="piano"><br>PIANO: the instrument, with the strings that sound</td>
<td width="25%" valign="top"><img src="media/violao.gif" width="100%" alt="violao"><br>VIOLAO: a guitar, each string shakes on its note</td>
<td width="25%" valign="top"><img src="media/sanfona.gif" width="100%" alt="sanfona"><br>SANF CHEIA: an accordion, the bellows open and close</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/lencol.gif" width="100%" alt="lencol"><br>808 BOOM: the sheet sinks where the bass lands</td>
<td width="25%" valign="top"><img src="media/areia.gif" width="100%" alt="areia"><br>STEEL PAN: sand on a plate, each note makes a figure</td>
<td width="25%" valign="top"><img src="media/globo.gif" width="100%" alt="globo"><br>WARM PAD: a globe that ripples</td>
<td width="25%" valign="top"><img src="media/mar.gif" width="100%" alt="mar"><br>OCEAN: the sea and the moon</td>
</tr>
</table>

## The effects

Press FX to go from one screen to the next.

<table>
<tr>
<td width="25%" valign="top"><img src="media/vcf.gif" width="100%" alt="vcf"><br>VCF: the filter. Muffles, or takes out the bass</td>
<td width="25%" valign="top"><img src="media/dly.gif" width="100%" alt="dly"><br>DLY: an echo for the whole song, in time</td>
<td width="25%" valign="top"><img src="media/orbita.gif" width="100%" alt="orbita"><br>ÓRBITA: grains of the sound, circling. Styles: grain, mosaic, reverse and cloud</td>
<td width="25%" valign="top"><img src="media/eclipse.gif" width="100%" alt="eclipse"><br>ECLIPSE: old-record dust, a dip on every kick and a filter, on the whole song</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/efeitos.gif" width="100%" alt="efeitos"><br>EFEITOS: reverb, chorus, echo and drive for the track</td>
<td width="25%" valign="top"><img src="media/sala.gif" width="100%" alt="sala"><br>SALA E CORO: the size of the room and the swirl of the chorus</td>
<td width="25%" valign="top"><img src="media/pedal.gif" width="100%" alt="pedal"><br>PEDAL: soft, hard, fold, fuzz, crush, phaser, flanger or chorus</td>
<td width="25%" valign="top"><img src="media/mistura.gif" width="100%" alt="mistura"><br>MISTURA: how much of the pedal you hear</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/textura.gif" width="100%" alt="textura"><br>TEXTURA: a background of rain, wind, waves, vinyl, tape or radio</td>
<td width="25%" valign="top"><img src="media/fatiador.gif" width="100%" alt="fatiador"><br>FATIADOR: chops or stutters the sound in time</td>
</tr>
</table>

### 27 touch effects

Hold FX and a key. The effect lasts while the key is down, on the whole song. Also with FX, OCT− throws everything into the reverb and OCT+ into the echo.

| Key | What it does |
|---|---|
| **LOOP 4, 8, 16, 32, 8T** | repeat a piece, long to short |
| **GAGUEJA** | stutter |
| **AVESSO** | plays backwards |
| **FREIO** | the tape stops |
| **VOLTA** | rewinds |
| **METADE** | half speed |
| **GRAVES** | keeps only the lows |
| **AGUDOS** | keeps only the highs |
| **−GRAVE, −MÉDIO, −AGUDO** | cut the lows, mids or highs |
| **RÁDIO** | an old telephone |
| **8 BITS** | an old video game |
| **LATA** | metallic, stepped |
| **PICOTA** | a gate, in time |
| **ECO** | repeats and fades |
| **ONDULA** | wobbles the pitch |
| **OCT+** | one octave up |
| **FLANGER** | a plane flying by |
| **LADOS** | moves side to side |
| **CONGELA** | freezes a moment |
| **MONO** | everything in the middle |
| **SOME** | fades the music out |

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
