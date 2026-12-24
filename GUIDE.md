# RainFM 1.22: install, go back, use

> **The first part is only for the M-VAVE FM-1.** Never install an FM-1 file on a SMK-37 or on any other device. The SMK-37 PRO has its own file and its own section, [at the end](#smk-37-pro).

RainFM 1.22 comes in two files that differ only in the text on the screen. The sounds are the same, and so are the songs, the settings and the sound numbers. You can change from one language to the other whenever you like: install the other file on top.

| File | Screen language |
|---|---|
| `../release/rainfm-1.22-fm1-en.fwsc` | English |
| `../release/rainfm-1.22-fm1-pt.fwsc` | Portuguese |

Third-party firmware is at your own risk and comes with no warranty.

## Before you start

You need:

- the FM-1 with a charged battery;
- a USB **data** cable, plugged straight into the Mac, without a hub;
- only the FM-1 connected. Unplug every other MIDI device, above all a SMK-37 or a second FM-1;
- the FM-1 web editor and all music software closed. Only one program at a time can talk to it.

You can also install from [the web page](https://hericdk.github.io/RainFM/), in Chrome or Edge. The commands below are for a Mac. [Download this repository](https://github.com/hericdk/RainFM/archive/refs/heads/main.zip), open **Terminal** in its folder and paste the commands one at a time. After the first one, leave out `cd firmware &&`. The backup program writes its messages in Portuguese; the ones that matter are translated below.

Check that the Mac sees the FM-1. This only asks for its name and changes nothing:

```bash
cd firmware && python3 tools/fm1_install.py --info
```

| Answer | What it is |
|---|---|
| `FM-1_015` or `FM-1_016` | factory firmware |
| `FM-1_9` and two more digits | Sloop, RainFM or another firmware of the same family |
| `FM-1_` and another number | firmware by someone else |
| `FM-1_000` | rescue mode |
| `ota-FM-1_900` | a half-finished installation, waiting for you to complete it |
| `FM-1 not found` | change the cable, close the other programs and try again |

## 1. Make a backup

Installing does not erase your songs. The backup is there in case something goes wrong. Stop the song and do not touch the FM-1 while it runs:

```bash
cd firmware && python3 tools/chuvafm_copia.py guardar
```

It ends with a list of what was saved and the name of the file, inside `RainFM-backups`, in your home folder. Backups made with RainFM 0.5 also work with 1.22, in both languages.

**Saved:** the current song, parts A to D, the song order, your sounds, FM6 sounds, SYN kits, slots USR1 to USR4, MIDI, colors and settings. **Not saved:** the HOME KNOBS choice and songs imported for the FM1 Quest games.

The backup works with Sloop 2.4 or newer, RainFM and the other firmwares of the family. With factory firmware or firmware by someone else it stops and says so.

**To put a backup back.** This replaces everything on the device. The program asks you to type `SIM` (yes), and first makes a backup of what was there:

```bash
cd firmware && python3 tools/chuvafm_copia.py devolver ~/RainFM-backups/FILE-NAME.json
```

When it ends, wait 30 seconds before turning the FM-1 off. If the cable came loose, run the same command again.

## 2. Test the way out

Do this with Sloop or one of our firmwares on the device. It does not work with factory firmware or firmware by someone else.

1. Turn the FM-1 off. Hold **OCT-** and turn it on. A rescue screen should appear.
2. With the cable connected, run the `--info` command. It should answer `FM-1_000`.
3. Turn it off and on again as usual.

If this does not work, stop here.

## 3. Install

```bash
cd firmware && python3 tools/fm1_install.py ../release/rainfm-1.22-fm1-en.fwsc
```

1. The program shows the file and the device, and asks `Install?`. Type `y` and press Enter.
2. `checking the package`: nothing has been changed yet.
3. `switching to update mode`: the FM-1 restarts.
4. `writing` goes up to 100%. It can take 2 minutes, and the screen may freeze or go black. **Do not unplug it or turn it off.**
5. `restarting`, then `done`.

Then unplug the USB cable and plug it back in once, so the Mac finds the audio input again.

**How to know it worked**

- When it turns on, the name **RainFM** appears over a train at night, in the rain. The scene is different each time.
- Hold HOME, turn SELECT to **SYS** and turn KNOB 3 (**ABOUT**) to the right. It should say VERSION **1.22**.
- Your parts and sounds are still there. Save a part, turn it off and on, and see that it stays.

RainFM 0.5, 1.0, 1.1, 1.2, 1.21 and 1.22 and some versions of Sloop answer `FM-1_900` to `--info`, so check the version on the screen.

## 4. Go back to Sloop

Make another backup and install Sloop from [its own page](https://isod89.github.io/sloop-fm1/).

Your songs stay. Sounds that exist only in RainFM (piano, strings, accordion, winds, brass and the new kits) play with another sound in Sloop. RainFM 0.5 is still on [its release page](https://github.com/hericdk/RainFM/releases/tag/v0.5), but it can freeze in SPEECH when many letters are played very fast.

The memory chip in newer FM-1 units (UC25HQ80) needs RainFM or Sloop 2.8.5. Older files are refused by the installer.

## 5. If something goes wrong

| What happened | What to do |
|---|---|
| The cable came out during `checking` | nothing was changed: install again |
| The cable came out during `writing` | the screen stays black. This is expected, and your songs are safe. Plug it in and run the same command until it says `done` |
| Black screen, or it does not start | run `--info`. With `ota-FM-1_900`, install again. With no answer, use rescue mode |
| Red screen with FELUCCA CRASH | take a photo. It restarts by itself in 10 seconds |
| UPDATE MODE (UBOOT) | a developer mode, opened by holding OCT- and OCT+ for 5 seconds. Turn it off and on |
| UNKNOWN CHIP | do not try to install |

**Rescue mode:** turn it off, hold only **OCT-**, turn it on, wait for **USB RESCUE** and let go. Connect the cable and install RainFM or Sloop. There is no sound and no backup in this mode. To leave without installing, turn it off and on.

| Message from the backup program | What to do |
|---|---|
| não achei o FM-1 | FM-1 not found: change the cable, close the other programs |
| há mais de um FM-1 ligado | more than one FM-1: leave only one connected |
| a música está tocando | the song is playing: press PLAY to stop |
| o aparelho parou de responder | it stopped answering: unplug, plug in, run again |
| arquivo estragado | broken file: use another backup; nothing was written |

# How to use it

## The three HOME screens

| Press HOME | Screen | Knobs 1 to 4 |
|---|---|---|
| after power on, or from any other button | **1. Main:** the four tracks. The blue one is selected | EFFECT · CHORD · FAVORITE · VOLUME, or the set you choose |
| again | **2. Sound:** pick the track sound | EFFECT · CHORD · FAVORITE · VOLUME |
| again | **3. Song maker** | RANDOM · KEY · VARY · TEMPO |

- **ALGORITHM** changes the track: three for notes, one for drums.
- **PRESETS** changes the track sound almost anywhere. On the drums, it changes the kit. In SEQ, on the notes, it zooms.
- **SELECT** changes the tempo on the main screen and the sound group on the sound screen.
- **EFFECT:** to the left, DARK (the filter closes). To the right, REV (more reverb). In the middle, NORMAL.
- **CHORD:** one key plays a chord in the track's scale. **FAVORITE:** to the right adds the sound to your favorites (up to 20), to the left removes it. Before switching off, stop the song and wait about 5 seconds, so that they are saved. **VOLUME:** the track volume.
- On the drums, knobs 2 and 3 are **RATCHET** (each hit plays 2, 3 or 4 times) and **REPEAT** (hold a key and it repeats).
- Hold **SEL** on the sound screen: PRESETS jumps between groups and ALGORITHM between engines.
- **OCT-** and **OCT+** move the keyboard. Both together go back to the middle.
- A blue strip above the tracks says what is changing the notes you play, such as TRIAD or RIGHT HAND.

CHORD, RATCHET, REPEAT, TRANSP, STRUM and HANDS change only what you play now, not what is already recorded. While you record, the notes are recorded as you hear them.

**To change the four HOME knobs:** hold HOME, turn SELECT to **PLAY** and turn KNOB 1.

| Set | Knobs 1 to 4 |
|---|---|
| PLAY | EFFECT, CHORD, FAVORITE, VOLUME |
| TRACK | FILTER, DELAY, REVERB, FLT ENV |
| RHYTHM | SWING, LENGTH, GATE, ENERGY |
| CUSTOM | the ones you choose. Turn each knob to the function you want and press HOME |

## The song maker

1. Press **HOME** until the third screen. A style is ready.
2. Turn **SELECT** to pick one of the 45 styles, or **SING**, the last one on the list.
3. Press **PLAY**. It always asks for a second press (PRESS PLAY AGAIN), and warns you if your tracks will be cleared.

| Label | Styles |
|---|---|
| NORTHEAST | FORRÓ, XOTE, XAXADO, ARRASTA-PÉ, PISEIRO, MARACATU, FREVO |
| BAHIA | AXÉ, IJEXÁ |
| SAMBA | SAMBA, SAMBA-ENREDO, PAGODE |
| BOSSA + MPB | BOSSA, MPB |
| SERTANEJO | SERTANEJO, TECNOBREGA |
| ROCK + POP | ROCK BR, POP ROCK, MATH ROCK, K-POP |
| STREET | FUNK BR, HIP-HOP, TRAP, REGGAE |
| LATIN | REGGAETON, CUMBIA, CUMBIA COL., SALSA, SON CUBANO |
| ELECTRONIC | DISCO, HOUSE, DEEP HOUSE, DANCE, PROGRESSIVE, TRANCE, TECHNO, DUBSTEP |
| DRUM AND BASS | DRUM+BASS, LIQUID DNB, JUNGLE |
| CHILL AND 80S | LO-FI, ANIME, CITY POP, SYNTH POP, SYNTHWAVE |
| (the style drawn) | SING |

Brazilian styles keep their own names. NORTHEAST and BAHIA are regions of Brazil.

**SING** is the only creation that sings. A face sings made-up syllables in time with the music, alone or with a choir, in phrases with pauses, and the words show on the screen. RANDOM draws the style (the blue label above the name, one of 12), the words and whether there is a choir. KEY, VARY and TEMPO work as in the others, and VARY also changes the words.

| Control | What it does |
|---|---|
| REC (press) | another song in the same style |
| REC (hold 2 seconds) | clears the selected track, which becomes yours. EDIT + OCT- brings it back |
| RANDOM | the song number. The same number always gives the same song |
| KEY | changes the key |
| VARY | how much the song changes by itself on each pass: NOTHING, LITTLE, MID, LOTS or ALL. Last comes **JAM**: play one track, and bass, chords and lead answer in the scale and in time. What your key changed shows in blue. Each key remakes the next bar (half a bar in some styles). A locked track does not answer |
| TEMPO | 40 to 240 |
| Keys | your note plays at once and joins the selected track, at the nearest beat, in blue. It takes the place of the note that was there. Keys pressed together become a chord, and drums add up |
| ALGORITHM, PRESETS | pick a track, change its sound |
| SEL | locks the track, so it no longer changes |
| OCT-, OCT+ | move the track music by an octave |
| Hold EDIT + OCT- | removes your notes. Again: brings back what was there |
| HOME | back to the main screen. The song stays on the tracks and keeps playing. Come back and it is the same song |

## Save and load

| How | What happens |
|---|---|
| Hold **SAVE** + white key **5, 6, 7 or 8** | saves to part A, B, C or D, even while playing |
| Hold **SAVE** + white key **1, 2, 3 or 4** | plays part A, B, C or D |
| Hold **SAVE** + white key **9 or 10** | the song breaks down or builds up |
| Press **SAVE** | the parts. SELECT picks the PART; KNOB 2 ERASE, KNOB 3 LOAD, KNOB 4 SAVE |

When the screen says AGAIN, turn the knob once more. Press SAVE again for the song order, **MY SOUNDS** (32 slots for the sounds you made) and TOOLS: **CLEAR** (the track notes), **RESET** (the factory sound) and **NEW** (start from zero).

## Play, record, undo

- **PLAY** starts the song. A second press stops it and cuts notes, delay and reverb.
- **Hold PLAY for 1 second:** OVERDUBS. OCT- undoes the last recording and OCT+ redoes it, up to 6 steps. Knobs 1 to 4 mute each track.
- **REC** gets ready. Play a note and it starts. New notes add to the old ones. Press REC again to stop.
- **Hold REC for 2 seconds:** clears the track. EDIT + OCT- brings it back.

| REC knob | What it sets |
|---|---|
| 1, LENGTH | FREE, or 1 to 4 bars. FREE appears only when the tracks are empty: the tempo follows you |
| 2, CLICK | the metronome |
| 3, START | on your first NOTE, or after a COUNT-IN: press PLAY, 4 clicks, and it records |
| 4, TIMING | ON GRID pulls the notes into time; FREE keeps them as you played |

## The pages of each button

Press the same button again, or turn SELECT, to change pages. The label in the corner says what the page changes: **ALL** (the whole song), **TRACK**, **LEFT** or **RIGHT** (one hand of a split track) or **ON PLAY** (only while the song plays). A blue mark means a page you have changed.

| Button | Pages |
|---|---|
| FX | VCO (the heart of the sound) · VCF (FILTER, RESO, ENV, LFO) · DLY (TIME, FEEDBACK, TONE, MIX) · ORBIT, grains of the whole song (STYLE, ROCKS, FEEDBACK, MIX) · ECLIPSE, the whole song (DUST, DUCK, FILTER, ROLL) · EFFECTS (REVERB, CHORUS, DELAY, DRIVE) · REVERB + CHORUS (SIZE, DAMP, RATE, DEPTH) · PEDAL (TYPE, A, B, C) · MIX (WET) · TEXTURE (SOURCE, VOLUME, TONE, MOVEMENT) · SLICER (MODE, PATTERN, RATE, DEPTH) |
| FX, on the drums | the first page is VOLUME, REVERB, DELAY, FILTER |
| SEL | KEY, SCALE, GUIDE, CHORD · VCO · TRANSP, STRUM, SMOOTH, VOICES |
| ENV | ATTACK, DECAY, SUSTAIN, RELEASE · PITCH, SHAPE, SYNC |
| LFO | RATE, SYNC, WAVE, FADE IN · PHASE, TRIGGER, POLARITY · PITCH, PAN, SHAPE, VOLUME |
| EDIT | the sound, in two pages · its own filter (ANALOG only) · GLIDE, MODE, PRIORITY · ALLOC, WIDTH, PAN, MUTE. On the drums: the kit and each drum |
| GLO | the mixer (TRACK 1, 2, 3, DRUMS) · TEMPO, SWING, CLICK, TUNE · SPLIT, L, R, SPLIT AT |
| SAVE | parts · song order · my sounds · tools |
| ARP | MODE, ORDER, OCTAVE, RATE · TEMPO, GATE, SWING, PATTERN |
| SEQ | notes · notes, wider · LENGTH, RATE, SWING, GATE · GRID, AMOUNT. On the drums: the grid |

**TEXTURE** sources: RAIN, WIND, WAVES, VINYL, TAPE and RADIO. They play whenever they are on, even with the song stopped.

**Split a track** (GLO, page 3): SPLIT turns it on, **L** and **R** pick the sound of each hand, and SPLIT AT is the key where they part. ALGORITHM moves between the two hands. One track can be split at a time.

## Hold a button

The screen shows what each key does while you hold it.

| Hold | And |
|---|---|
| **FX** | press a key: an effect while the key is down (LOOP, STUTTER, REVERSE, BRAKE, RADIO, GATE...). OCT- throws the sound into the reverb and OCT+ into the delay |
| **SEL** | press a key: it sets the song key. Knobs: CHORD, SCALE, GUIDE, TRANSP |
| **EDIT** | press a key: erases that note. EDIT + FX clears the effect; keep FX down for 1 second for all of them. EDIT + SEL, ENV or LFO goes back to the saved sound. EDIT + OCT- undoes |
| **GLO** | white keys 1 to 4 mute, 5 to 8 solo. Knobs: the volumes. The last white key taps the tempo |
| **ARP** | hold a key: the note repeats |
| **SEQ** | the white keys are steps. On the drums, black keys pick the drum. Hold a step to adjust it |
| **HOME** | turn SELECT: the visuals, 3D GLOBE and 3D RAIN. Hold it alone: the menu |

**Hands free:** hold FX, SEL, EDIT, GLO, SAVE, ARP or SEQ and press HOME. The screen stays locked open. HOME unlocks it.

## The voices

- **CHOIR** adds up to three singers to each note. With it on, up to 3 notes play together.
- **SPEECH:** each key says a syllable. With **LETTER** on KEY, the note picks the vowel and the octave picks the consonant.
- **LETTER on ABC:** each key is a letter, from A to Ç, 27 keys. Play one letter after another and the FM-1 says the word. The voice speaks with **Portuguese** sounds: it is the same voice in both language files.
- **PITCH on KEY:** the key sets the note. Fixed on a note, the keys change only the syllable.

## Menu and help

Hold **HOME** until the menu opens. SELECT changes the section, knobs 1 to 4 change the boxes below, PRESETS moves between them and OCT+ edits or opens. **OCT-** closes it and saves the settings.

| Section | Options |
|---|---|
| SCREEN | HELP · VISUALS · KNOB SPEED (fast turns move further) · START SOUND (rain at power on) |
| LIGHTS | BUTTONS (OFF, LOW, MID, HIGH) · KEYS (OFF, C KEYS, WHITE, ALL) · NOTES |
| AUDIO | LOW CUT (for the small speaker) · USB AUDIO (MASTER or FULL) · USB RATE (AUTO, 44.1, 48; applies at the next start) · RESO (the track filter sings) |
| PLAY | HOME KNOBS · STEP ADVANCE (in SEQ, a note goes to the next step) · PREVIEW (hear the drum you pick) |
| MIDI | CLOCK · CHANNEL (one for each track) · RULES (what goes in and out) · MIDI REMOTE (effects and buttons over MIDI) |
| SYS | DUAL CORE (applies at the next start) · SETUP (teaches it every button and knob) · ABOUT |

**HELP** is the first option. Press any button or turn any knob to see what it does; press it again for its next page. SELECT goes through all the pages in order. OCT- goes back to the menu and HOME exits.

## Sound names in the two languages

Only the name changes. The place in the list, the MIDI number and your songs stay the same.

| Portuguese | English | Portuguese | English |
|---|---|---|---|
| VIOLAO | ACOUSTIC GTR | METAIS SALSA | SALSA BRASS |
| VIOLAO 7C | 7-STRING GTR | METAIS CAI | BRASS FALL |
| VIOLAO RIT | RHYTHM GTR | NAIPE SAX | SAX SECTION |
| VIOLA | 10-STR VIOLA | SAX SOLO | SOLO SAX |
| CAVACO | CAVAQUINHO | CLARIN CHORO | CHORO CLARIN |
| TRES CUB | CUBAN TRES | TROMPETE | TRUMPET |
| SANFONA | ACCORDION | FLAUTA | FLUTE |
| SANF CHEIA | FULL ACCORDN | PIFANO | PIFANO FLUTE |
| SANF BAIXO | ACCORDN BASS | CLARINETE | CLARINET |
| ACORD CUMBIA | CUMBIA ACCRD | SAX FINO | REAL SAX |
| ESCALETA | MELODICA | CLARIN FINO | REAL CLARIN |
| CORO ELAS | WOMEN CHOIR | TROMP FINO | REAL TRUMPET |
| CORO GRAVE | LOW CHOIR | CELOS FINO | REAL CELLOS |
| SUSSURRO | WHISPER | TEMPESTADE | STORM |
| FALA | SPEECH | VENTO | WIND |

There are 190 sounds and 39 drum kits on the FM-1, and 186 sounds and 34 kits on the SMK-37 PRO, which has no USR1 to USR4 in its lists.

## What has been proven and what has not

- **RainFM 1.22 was tested only on the computer.** It has not been installed on any device yet.
- Installing over the cable, the backup, and earlier RainFM versions were used on a real FM-1. **The English file was tested only on the computer**, with the same code: every screen, page, value and help page, random button presses, and a comparison of the sound with the Portuguese file, sample by sample.
- Not yet proven on the device: RainFM 1.22 opening what 0.5 saved (it does on the computer), favorites staying after switching off, rescue with OCT-, putting a backup back, returning to Sloop from RainFM 1.22, and pulling the cable out for real during an installation.

So make the backup and test the way out before you install.

# SMK-37 PRO

RainFM 1.22 for the M-VAVE SMK-37 PRO is a separate file. It shares the sounds, the song maker and the pages of the FM-1 version, and adds the pads, the extra knobs, the faders and the wheels.

> The FM-1 file and the SMK-37 PRO file are not interchangeable. Always use the programs named `smk37_` below: they refuse a file or a device of the wrong model before sending anything.

## Install it

Stop the song, connect only the SMK-37 PRO, and close every other program that uses MIDI. Run one line at a time:

```bash
cd firmware
python3 tools/smk37_instala.py --info
python3 tools/smk37_copia.py guardar
python3 tools/smk37_instala.py ../release/rainfm-1.22-smk37-en.fwsc
```

1. `--info` only asks for the name. The answer has to start with `SMK-37 Pro`.
2. `guardar` makes the backup. It works with RainFM, SLOOP PRO and Snoop37.
3. The last line installs, after you type `y`. Do not unplug it or turn it off while it is `writing`.

The Portuguese file is `../release/rainfm-1.22-smk37-pt.fwsc`. You can change from one to the other.

**To go back to SLOOP PRO:** make another backup and install its file with the program its author recommends.

**If it does not start:** turn it off, hold only **OCT-** and turn it on. When **USB RESCUE** appears, install again. Two failed starts in a row also open the rescue screen.

## The buttons

The name printed on the keyboard is the one that counts.

| Button | Press | Hold |
|---|---|---|
| PATCH (HOME on the FM-1) | the main screen; again, the next HOME | the menu |
| PARA (EDIT, ENV, LFO) | the sound; again, ENV; again, LFO | + pad: erases what was recorded with that drum. + CHORD: the saved ENV. + NOTE REPEAT: the saved LFO |
| SCALE (SEL) | key and scale | a key or pad sets the song key |
| CHORD | the next chord: triad, 7th, 9th, sus4, 5th, off | chords only while it is down |
| ARP | the arpeggio page | the key or the pad repeats in time |
| NOTE REPEAT | on; again, off | keys and pads repeat while it is down. K1: the speed |
| GLOBE (GLO) | the mixer, then its other pages, then the menu | mute, solo, fill and tap tempo on the keys and pads |
| BT (SAVE) | save and load. RainFM has no Bluetooth | parts A to D |
| FX | the effects | an effect on each key and pad. + PATCH: the screen stays locked |
| SEQ | the notes of the sequence | the pads are steps 1 to 16 |
| SEQ PLAY, SEQ REC | play and record, as on the FM-1 | as on the FM-1 |
| < and > | the previous and the next page; on the HOME screens, the previous and the next HOME | |
| KNOB BANK | bank 2 of K5 to K8 (lit) | + < or >: the pad bank, A to D |
| FADER BANK | bank 2 of the faders (lit) | + < or >: the pad bank, A to D |

## Knobs, faders, wheels and keys

| Control | At first | Bank 2 |
|---|---|---|
| K1 to K4 | the four values at the bottom of the screen (knobs 1 to 4 of the FM-1) | the same |
| K5 | PAGE (SELECT on the FM-1) | tempo |
| K6 | SOUND (PRESETS) | filter of the whole song |
| K7 | TRACK (ALGORITHM) | track delay |
| K8 | MAIN VOL, the volume of everything | track reverb |
| Faders 1 to 4 | volume of tracks 1, 2, 3 and the drums | track filter, delay, reverb, filter of the whole song |
| Left wheel | PITCH BEND, 2 semitones each way | |
| Right wheel | vibrato | |

- A fader takes over only when it passes the current value. Until then the screen says UP TO or DOWN TO.
- In the menu, in HELP and in the song maker, K5, K6 and K7 always do PAGE, SOUND and TRACK.
- There are 37 keys, from C to C, with velocity. The 27 in the middle are those of the FM-1, and the 5 at each end continue the same scale. While you hold FX, SEQ, GLOBE or BT, the ends do nothing. In LETTER on ABC, they are silent.

## The pads

| Bank | At first |
|---|---|
| A | the 16 drums, with the force of your hit. The kick is at the bottom left |
| B | 16 effects, active while the pad is down |
| C | top row: mute tracks 1 to 4, and parts A to D. Bottom row: pick track 1 to 4, fill, tap tempo, throw to delay, throw to reverb |
| D | 16 notes of the selected track |

While the song plays, the pads show the beat. Touch one and it sounds at once, and the pad colors come back. Two seconds after the last touch, the beat returns.

## The CONTROLS screen

This is the fourth HOME: from the main screen, press PATCH three times. Here you choose what each pad, knob, fader and wheel does.

1. Touch a pad, turn K5 to K8, move a fader or a wheel. The one you picked turns blue.
2. Turn **K1 to K4** to change what the screen shows.
3. Press **PATCH** to leave. The choices belong to the keyboard, not to the song, and are saved when you leave, once the song is stopped. Wait 10 seconds before turning it off.

| Pad TYPE | What it does |
|---|---|
| EMPTY | nothing |
| DRUM | one of the 16 drums |
| NOTE | a note with its own sound, kept in the pad, with or without EFFECTS |
| TRACK | plays a note on a track |
| SET SOUND | changes the sound of the track |
| FUNCTION | effects, mute, solo, parts, play, undo and others |

**To keep a note on a pad:** hold the pad and play a key. The pad keeps the sound of the track and the note, even if you change the track sound later. Up to 8 different sounds fit on the pads. This keeps the sound and the note, not an audio recording.

**COLOR:** 11 colors, BY TYPE or OFF.

**Press PARA on this screen for the settings:**

| Setting | Options |
|---|---|
| LIGHT (K1) | TEMPO (the beat), TRACKS or STILL |
| LEVEL | how bright the pads are |
| VELOCITY | OFF: every hit has the same volume. LIGHT, NORMAL or FIRM: how hard you have to hit |
| FACTORY | THIS, 16 PADS or everything. Press OCT+ to confirm |

**Bank 2:** on this screen, press KNOB BANK or FADER BANK. The title says BANK 2, and K1 changes what the control does.

**FX + left wheel:** hold FX and push the wheel up for LOOP 8 or down for BRAKE. It stops when the wheel comes back. To change them, move the wheel on this screen and turn K2 or K3.

**Clear effects:** hold PARA and press FX. For every effect of the track, hold both for 1 second. PARA + OCT- brings them back.

**Recording:** with REC on, DRUM, NOTE and TRACK pads are recorded. SET SOUND and FUNCTION pads are not.

## What has been proven on the SMK-37 PRO

Everything above was tested on the computer, with the same code that goes into the file. On 2026-12-24 the Portuguese file was installed over the cable on one real SMK-37 PRO, coming from SLOOP PRO 2.8.4: it started, kept the song and the settings, and its screens and health readings were checked over USB. The English file has not run on a real one yet. Check these by hand after installing: the 16 pads, softly and hard; the 37 keys; the 8 knobs, 4 faders and 2 wheels; the color of each pad; and whether a changed pad is still there after turning it off and on.
