# RainFM

A free, open firmware for the M-VAVE **FM-1** and **SMK-37 PRO**. Current version: **1.22**, based on **SLOOP 2.8.5**, with the screens in **English** or **Portuguese**.

- **Play the FM-1 in the browser, and install on either device over USB:** https://hericdk.github.io/RainFM/
- **How to use it:** [GUIDE.md](GUIDE.md). The SMK-37 PRO buttons in Portuguese: [GUIA-SMK-37-PRO.md](GUIA-SMK-37-PRO.md)
- **Licence:** GPL-3.0-only, like SLOOP and Felucca

![RainFM's opening screen](media/en/abertura.gif)

## Which file

| Device | Screens in English | Screens in Portuguese |
|---|---|---|
| FM-1 | [`rainfm-1.22-fm1-en.fwsc`](release/rainfm-1.22-fm1-en.fwsc) | [`rainfm-1.22-fm1-pt.fwsc`](release/rainfm-1.22-fm1-pt.fwsc) |
| SMK-37 PRO | [`rainfm-1.22-smk37-en.fwsc`](release/rainfm-1.22-smk37-en.fwsc) | [`rainfm-1.22-smk37-pt.fwsc`](release/rainfm-1.22-smk37-pt.fwsc) |

The sounds and the songs are the same in both languages. **The files of the two devices are not interchangeable.**

### What has been tested

Version 1.22 passed the tests on the computer and has not been installed on any device yet.

| File | On a real device |
|---|---|
| SMK-37 PRO, Portuguese | not yet, only on the computer. Version 1.1 was installed on one unit, coming from SLOOP PRO, with the terminal installer. Coming from its stock firmware has not been tested |
| SMK-37 PRO, English | no, only on the computer |
| FM-1, Portuguese and English | no, only on the computer. Version 0.5 was installed on one FM-1 |

Installing from the web page has only been tested with simulated devices.

The page counts visits and clicks with Google Analytics, without ads. It only stores cookies if you accept them.

Third-party firmware is **at your own risk, with no warranty**.

## Install

1. Back up your music first, with the editor of the firmware that is on the device.
2. Connect the device to the computer with a USB data cable, no hub.
3. Open [the page](https://hericdk.github.io/RainFM/) in Chrome or Edge and pick the language of the firmware.
4. Press the button of your device, **FM-1** or **SMK-37 PRO**, and allow MIDI access.

It takes about 2 minutes. Do not unplug or switch off while it writes: the screen may go black. Each button refuses the other device before sending anything.

If something goes wrong:

- **The cable came out while writing:** plug it back in and press the same button again. It carries on.
- **It does not start properly:** switch off, hold **OCT−** alone, switch on, and install again.
- **The FM-1 says UNKNOWN CHIP** (CHIP DESCONHECIDO): do not install.

### From a terminal, on macOS

With this repository on your computer and only the device connected:

```bash
cd firmware
python3 tools/fm1_install.py ../release/rainfm-1.22-fm1-en.fwsc
```

For the SMK-37 PRO, check the device, make a backup and install:

```bash
cd firmware
python3 tools/smk37_instala.py --info
python3 tools/smk37_copia.py guardar
python3 tools/smk37_instala.py ../release/rainfm-1.22-smk37-en.fwsc
```

The messages of the SMK-37 PRO programs are partly in Portuguese. More in [the guide](GUIDE.md).

## On the SMK-37 PRO, you choose what each control does

<table>
<tr>
<td width="50%" valign="top"><img src="media/en/smk-pads.gif" width="100%" alt="Editing the pads"><br><b>Pads:</b> 16 pads in 4 banks. Each one plays a note, a drum or an effect, changes the sound or mutes a track. Hold a pad and play a key to store a note</td>
<td width="50%" valign="top"><img src="media/en/smk-rodas.gif" width="100%" alt="Editing the wheels"><br><b>Pitch and Mod:</b> pitch bend and vibrato, or other functions. Hold FX and move PITCH to turn on an effect</td>
</tr>
<tr>
<td width="50%" valign="top"><img src="media/en/smk-knobs.gif" width="100%" alt="Editing knobs 5 to 8"><br><b>Knobs 5 to 8:</b> page, sound, track and volume, or what you use most</td>
<td width="50%" valign="top"><img src="media/en/smk-faders.gif" width="100%" alt="Editing the faders"><br><b>Faders:</b> four volumes, or filter, delay and reverb</td>
</tr>
</table>

## The song maker

It runs on RainFM's own algorithm: bass, harmony, lead and drums, composed on the spot. There are 46 creations: 45 styles and SING, the one that sings. What you get are real notes on the four tracks, so you can change the sounds, play on top and keep going.

<table>
<tr>
<td width="50%" valign="top"><img src="media/en/cria-toca.gif" width="100%" alt="The song maker playing"><br>HOME twice opens the song maker. PLAY twice plays the song</td>
<td width="50%" valign="top"><img src="media/en/cria-estilo.gif" width="100%" alt="Picking a style"><br>Pick the style with SELECT</td>
</tr>
<tr>
<td width="50%" valign="top"><img src="media/en/cria-outra.gif" width="100%" alt="Another song"><br>REC composes another song in the same style. Hold it to clear the track</td>
<td width="50%" valign="top"><img src="media/en/cria-muda.gif" width="100%" alt="Knob 3"><br>KNOB 3 sets how much the song varies. On JAM, bass, chords and lead answer what you play. What your key changed shows in blue</td>
</tr>
<tr>
<td width="50%" valign="top"><img src="media/en/cria-canta.gif" width="100%" alt="SING"><br>SING, the last one on the list: a face sings made-up syllables, alone or with a choir</td>
<td width="50%" valign="top"></td>
</tr>
</table>

## The manual is inside the device

Hold **HOME** to open the menu (**PATCH** on the SMK-37 PRO). It opens on **HELP**: press OCT+ to go in, then press any button or turn any knob to see what it does.

<img src="media/en/ajuda.gif" width="480" alt="The help screen">

## New in 1.22

- **Favorites stay after you switch off**, and there is room for 20 (it was 16). After adding one, stop the song and wait about 5 seconds before switching off
- Song maker, on JAM: only the notes your key changed show in blue
- SMK-37 PRO: the empty USR slots left the lists of sounds and kits. On the FM-1 they stay
- The ride cymbal of the recorded kits is 0.05 s shorter

## New in 1.21

All in the song maker:

- **Your note takes the place** of the one that was on that step, in every creation. Keys pressed together become a chord. On the drums, the pieces still add up
- KNOB 3: FOLLOW became **JAM**. Play one track, and bass, chords and lead answer in the scale and in time, in blue. A locked track does not answer
- **SING** now sings in phrases, with pauses

If you play nothing, the other 45 creations sound the same as in 1.2.

## New in 1.2

- Song maker: **SING**, a new creation at the end of the list, after SYNTHWAVE. A face sings made-up syllables in time with the music, alone or with a choir, and the words show on the screen. RANDOM (KNOB 1) draws the style, the words and whether there is a choir. The 45 styles did not change

## New in 1.1

- Song maker: a tap on REC composes another song, holding it clears the track. Leaving and coming back keeps the same song
- KNOB 3 in words: NOTHING, LITTLE, MID, LOTS, ALL, and FOLLOW, where bass, chords and lead follow your keys
- HELP covers every function
- SPEECH: the vowels go in the order A E I O U
- SMK-37 PRO: how hard the pads respond, a second bank of knobs and faders you can edit, and effects on the PITCH wheel with FX

## What is in it

<table>
<tr>
<td width="33%" valign="top"><img src="media/en/abertura.gif" width="100%" alt="abertura"><br>The opening changes every time you switch it on</td>
<td width="33%" valign="top"><img src="media/en/toque.gif" width="100%" alt="Touch effects"><br>Hold FX: each key becomes an effect</td>
<td width="33%" valign="top"><img src="media/en/mesa.gif" width="100%" alt="mesa"><br>The mixer: it rains harder on the louder track</td>
</tr>
</table>

Two sounds can share one track, one for each hand. 

## Each kind of sound has its own drawing

There are 190 sounds on the FM-1 and 186 on the SMK-37 PRO. Here are eight, recorded from the real firmware. The voice says "chuva", Portuguese for rain.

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
dd0e86f5a95bc60e2b6ea8f5bbec3489decd4e276fd0e425521fe7ad949c2d7a  rainfm-1.22-fm1-en.fwsc
f366d318e225d3e9fbf02e2db91c607824cafe19c0e34550c025d7d18a272be7  rainfm-1.22-fm1-pt.fwsc
35b816f39469d7dba6157b5cf1c40fc3519eede28f1548680c0405a257ebefc4  rainfm-1.22-smk37-en.fwsc
d5697c981e262e155333956e386d2c87157d41bfe626983b69dc563087e41f8d  rainfm-1.22-smk37-pt.fwsc
```

## Credits

- **RainFM:** [hericdk](https://github.com/hericdk)
- **[SLOOP](https://github.com/isod89/sloop-fm1)**, by isod89, the firmware it is built on
- **[Felucca](https://github.com/hugelton/Felucca)**, by Leo Kuroshita (Hügelton Instruments), where SLOOP comes from
- **[Snoop37](https://github.com/genkigenki/sloop-fm1)**, by M. Geisler (genkigenki), which the SMK-37 PRO version draws on
- **Recordings, font and libraries:** see [CREDITS.md](CREDITS.md)

If you use this code, keep the licence and these credits.

M-VAVE, FM-1 and SMK-37 are trademarks of their owners. RainFM is not affiliated with them.
