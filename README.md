# RainFM

A free, open firmware for the M-VAVE **FM-1** and **SMK-37 PRO**. Current version: **1.0**, based on **SLOOP 2.8.5**, with the screens in **English** or **Portuguese**.

- **Play the FM-1 in the browser, and install it over USB:** https://hericdk.github.io/RainFM/
- **How to use it:** [GUIDE.md](GUIDE.md). The SMK-37 PRO buttons in Portuguese: [GUIA-SMK-37-PRO.md](GUIA-SMK-37-PRO.md)
- **Licence:** GPL-3.0-only, like SLOOP and Felucca

![RainFM's opening screen](media/en/abertura.gif)

## Which file

| Device | Screens in English | Screens in Portuguese |
|---|---|---|
| FM-1 | [`rainfm-1.0-fm1-en.fwsc`](release/rainfm-1.0-fm1-en.fwsc) | [`rainfm-1.0-fm1-pt.fwsc`](release/rainfm-1.0-fm1-pt.fwsc) |
| SMK-37 PRO | [`rainfm-1.0-smk37-en.fwsc`](release/rainfm-1.0-smk37-en.fwsc) | [`rainfm-1.0-smk37-pt.fwsc`](release/rainfm-1.0-smk37-pt.fwsc) |

The sounds and the songs are the same in both languages. **The files of the two devices are not interchangeable.**

### What has been tested

| File | On a real device |
|---|---|
| SMK-37 PRO, Portuguese | installed on one unit, on 2026-12-24. It started and kept the song. Not tested by hand yet |
| SMK-37 PRO, English | no, only on the computer |
| FM-1, Portuguese and English | no, only on the computer. Version 0.5 was installed on one FM-1 |

Third-party firmware is **at your own risk, with no warranty**.

## Install on the FM-1

1. Back up your music first, with the editor of the firmware that is on the device.
2. Connect the FM-1 to the computer with a USB data cable, no hub.
3. Open [the page](https://hericdk.github.io/RainFM/) in Chrome or Edge, pick the language of the screens, press **Install RainFM** and allow MIDI access.

It takes about 2 minutes. Do not unplug or switch off while it writes: the screen may go black.

Or from a terminal, on macOS, with this repository on your computer:

```bash
cd firmware && python3 tools/fm1_install.py ../release/rainfm-1.0-fm1-en.fwsc
```

The web page uses the same update process as the command-line tool, but it has not been tested on a real FM-1 yet.

If something goes wrong:

- **The cable came out while writing:** plug it back in and press Install again. It carries on.
- **It does not start properly:** switch off, hold **OCT−** alone, switch on, and install again.
- **The screen says UNKNOWN CHIP** (CHIP DESCONHECIDO): do not install.

## Install on the SMK-37 PRO

Only from a terminal, on macOS. The web page does not install on it. Connect only the SMK-37 PRO and run one line at a time:

```bash
cd firmware
python3 tools/smk37_instala.py --info
python3 tools/smk37_copia.py guardar
python3 tools/smk37_instala.py ../release/rainfm-1.0-smk37-en.fwsc
```

The first command checks the device, the second makes a backup, the third installs. The programs refuse the wrong file or device before sending anything. Their messages are partly in Portuguese. More in [the guide](GUIDE.md#smk-37-pro).

<table>
<tr>
<td width="50%" valign="top"><img src="media/en/smk-controles.gif" width="100%" alt="The CONTROLS screen"><br>CONTROLS: pick a pad, a knob or a fader and change what it does</td>
<td width="50%" valign="top"><img src="media/en/smk-toque.gif" width="100%" alt="The touch effects"><br>Hold FX: each key and each pad becomes an effect</td>
</tr>
</table>

## New in 1.0

- The SMK-37 PRO version, with pads, extra knobs, faders and wheels, and a screen to choose what each one does
- Screens in English
- Fixed: SPEECH could freeze the device when many letters were played very fast in ABC mode

## What is in it

<table>
<tr>
<td width="33%" valign="top"><img src="media/en/abertura.gif" width="100%" alt="abertura"><br>The opening changes every time you switch it on</td>
<td width="33%" valign="top"><img src="media/en/criador.gif" width="100%" alt="criador"><br>The creator builds tunes in 45 styles</td>
<td width="33%" valign="top"><img src="media/en/mesa.gif" width="100%" alt="mesa"><br>The mixer: it rains harder on the louder track</td>
</tr>
</table>

Two sounds can share one track, one for each hand. To hear a finished tune: press HOME twice, then PLAY twice.

## Each kind of sound has its own drawing

There are 190 sounds. Here are eight, recorded from the real firmware. The voice says "chuva", Portuguese for rain: [hear it](https://hericdk.github.io/RainFM/#ouvir).

<table>
<tr>
<td width="25%" valign="top"><img src="media/en/voz.gif" width="100%" alt="voz"><br>SPEECH: spell on the keys and it says the word. Here, “chuva”, Portuguese for rain</td>
<td width="25%" valign="top"><img src="media/en/piano.gif" width="100%" alt="piano"><br>PIANO: the instrument, with the strings that sound</td>
<td width="25%" valign="top"><img src="media/en/violao.gif" width="100%" alt="violao"><br>ACOUSTIC GTR: each string shakes on its note</td>
<td width="25%" valign="top"><img src="media/en/sanfona.gif" width="100%" alt="sanfona"><br>FULL ACCORDN: the bellows open and close</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/en/lencol.gif" width="100%" alt="lencol"><br>808 BOOM: the sheet sinks where the bass lands</td>
<td width="25%" valign="top"><img src="media/en/areia.gif" width="100%" alt="areia"><br>STEEL PAN: sand on a plate, each note makes a figure</td>
<td width="25%" valign="top"><img src="media/en/globo.gif" width="100%" alt="globo"><br>WARM PAD: a globe that ripples</td>
<td width="25%" valign="top"><img src="media/en/mar.gif" width="100%" alt="mar"><br>OCEAN: the sea and the moon</td>
</tr>
</table>

## The effects

Press FX to go from one screen to the next.

<table>
<tr>
<td width="25%" valign="top"><img src="media/en/vcf.gif" width="100%" alt="vcf"><br>VCF: the filter. Muffles, or takes out the bass</td>
<td width="25%" valign="top"><img src="media/en/dly.gif" width="100%" alt="dly"><br>DLY: an echo for the whole song, in time</td>
<td width="25%" valign="top"><img src="media/en/orbita.gif" width="100%" alt="orbita"><br>ORBIT: grains of the sound, circling. Styles: grain, mosaic, reverse and cloud</td>
<td width="25%" valign="top"><img src="media/en/eclipse.gif" width="100%" alt="eclipse"><br>ECLIPSE: old-record dust, a dip on every kick and a filter, on the whole song</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/en/efeitos.gif" width="100%" alt="efeitos"><br>EFFECTS: reverb, chorus, delay and drive for the track</td>
<td width="25%" valign="top"><img src="media/en/sala.gif" width="100%" alt="sala"><br>REVERB + CHORUS: the size of the room and the swirl of the chorus</td>
<td width="25%" valign="top"><img src="media/en/pedal.gif" width="100%" alt="pedal"><br>PEDAL: soft, hard, fold, fuzz, crush, phaser, flanger or chorus</td>
<td width="25%" valign="top"><img src="media/en/mistura.gif" width="100%" alt="mistura"><br>MIX: how much of the pedal you hear</td>
</tr>
<tr>
<td width="25%" valign="top"><img src="media/en/textura.gif" width="100%" alt="textura"><br>TEXTURE: a background of rain, wind, waves, vinyl, tape or radio</td>
<td width="25%" valign="top"><img src="media/en/fatiador.gif" width="100%" alt="fatiador"><br>SLICER: chops or stutters the sound in time</td>
</tr>
</table>

### 27 touch effects

Hold FX and a key. The effect lasts while the key is down, on the whole song. Also with FX, OCT− throws everything into the reverb and OCT+ into the delay.

| Key | What it does |
|---|---|
| **LOOP 4, 8, 16, 32, 8T** | repeat a piece, long to short |
| **STUTTER** | the song stutters |
| **REVERSE** | plays backwards |
| **BRAKE** | the tape stops |
| **REWIND** | the tape rewinds |
| **HALF** | half speed |
| **LOWS** | keeps only the lows |
| **HIGHS** | keeps only the highs |
| **−LOW, −MID, −HIGH** | cut a part of the sound |
| **RADIO** | an old telephone |
| **8 BIT** | an old video game |
| **ALIAS** | metallic, stepped |
| **GATE** | on and off, in time |
| **DELAY** | repeats and fades |
| **WOBBLE** | wobbles the pitch |
| **OCT+** | one octave up |
| **FLANGER** | a plane flying by |
| **AUTOPAN** | moves side to side |
| **FREEZE** | holds a moment |
| **MONO** | everything in the middle |
| **FADE** | fades the music out |

## What is in this repository

| Folder | What |
|---|---|
| `firmware/` | the complete source of the firmware ([how to build](firmware/BUILDING.md)) |
| `release/` | the four files to install |
| `sim/` | the FM-1 in the browser: the same firmware, compiled to WebAssembly |
| `install/` | the USB installer of the page |
| `web/gerador/` | the styles of the creator, which the build turns into C |

All four files come from this one source. Built from it on 2026-12-24 (UTC), they are identical to the ones in `release/`; the build date is inside the file, so on another day the sha256 changes.

```
c034d50f8de65b996ec2a1b7e6d697b4d1e03a3f7ac9a3cb532aef78986af409  rainfm-1.0-fm1-en.fwsc
c8c48930ab4f5661076c6356e35dbe08450067009ae58f29bbc8f43b36783816  rainfm-1.0-fm1-pt.fwsc
d8b41b3ea2e2cc7e273b6f4a13c0e764119b5978d65bd5808d413d66f62963f1  rainfm-1.0-smk37-en.fwsc
e81cb5e9b2c531d0239c206d0b5932044603a80ccf344ac0b09132b9bb701b9e  rainfm-1.0-smk37-pt.fwsc
```

## Credits

- **RainFM:** [hericdk](https://github.com/hericdk)
- **[SLOOP](https://github.com/isod89/sloop-fm1)**, by isod89, the firmware it is built on
- **[Felucca](https://github.com/hugelton/Felucca)**, by Leo Kuroshita (Hügelton Instruments), where SLOOP comes from
- **[Snoop37](https://github.com/genkigenki/sloop-fm1)**, by M. Geisler (genkigenki), which the SMK-37 PRO version draws on
- **Recordings, font and libraries:** see [CREDITS.md](CREDITS.md)

If you use this code, keep the licence and these credits.

M-VAVE, FM-1 and SMK-37 are trademarks of their owners. RainFM is not affiliated with them.
