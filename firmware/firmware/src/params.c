/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"};
/* SLOOP 2.6, after Felucca 1.4 / 1.5 (Leo Kuroshita) ----------------------------------------------------------------
 * LFO 2. SYNC: OFF (RATE), or one cycle per note value of the tempo, longest first (LSYNC_UNITS: in core.h div_units'
 * units); TRIG: NOTE restarts it at PHS on a fresh phrase (as before), FREE never; POL: BI -1..+1 (as before), UNI 0..+1 */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32"};
static const char *const N_LTRIG[] = {"NOTE", "FREE"};
static const char *const N_LPOL[] = {"BI", "UNI"};
/* GLO > MIDI (2.6): a synth track's MIDI channel, and the other channels */
static const char *const N_SECT[] = {"A", "B", "C", "D", 0};   /* SAVE > SECTION (2.7): the slot as its section */
static const char *const N_MCH[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static const char *const N_MOTH[] = {"SEL", "OFF"};
/* GLO > TEXTURE (2.6, fx.c texture_*): the bed's sources (the user slots last), its movement's length, when it plays */
static const char *const N_TXSRC[] = {"DESLIG", "RAIN", "VENTO", "ONDAS", "VINYL", "TAPE", "RADIO"};   /* (fx.c TX_*, 0.4) */
static const char *const N_TXRATE[] = {"1BAR", "2BAR", "4BAR", "8BAR", "16BAR"};
static const char *const N_TXWHEN[] = {"PLAY", "ALWAYS"};
/* ANALOG's filter TYPE (eng_analog.c): the SVF's low-pass (as always), band-pass, high-pass output */
static const char *const N_FTYPE[] = {"LP", "BP", "HP"};
/* ENV SYNC (voice.c): ATK DEC REL as note values of the tempo, shortest first. 0..127 split evenly over these 25
 * (param_format's F_INT name list: value v is ESYNC_NAMES[v * 25 / 128]); ESYNC_UNITS: each in 1/384 of a bar of
 * 4/4 (a quarter 96), 0 = the shortest time ATK / DEC / REL 0 has. 0-terminated (param_format) */
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2 COMP", "3 COMP", "4 COMP", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }   /* (param_format's split) */
/* the INSERT's types (fx.c IT_*; append-only: stored). Its three values A B C mean what the type says (ins_desc) */
static const char *const N_ITYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR"};
/* CRUSH: BITS 1..16 and RATE (the held sample's rate) over the range in 16 even parts (0-terminated) */
static const char *const N_IBITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                      "16", 0};
static const char *const N_IRATE[] = {"689", "919", "1.1k", "1.4k", "1.8k", "2.2k", "2.8k", "3.7k", "4.4k", "5.5k",
                                      "7.4k", "8.8k", "11k", "15k", "22k", "44k", 0};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD",   /* (append-only: seq.c AM_*) */
                                       "REPEAT", "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD"};
static const char *const N_MOUT[] = {"KEYS", "SEQ"};
static const char *const N_MIN[] = {"NOTES", "CLOCK", "CH 1", "CH 2", "CH 3", "CH 4", "CH 5", "CH 6", "CH 7", "CH 8", "CH 9",
                                     "CH 10", "CH 11", "CH 12", "CH 13", "CH 14", "CH 15", "CH 16"};  /* G_ROUTE: MIDI in, notes and clock, the clock only, or (2.6) one channel only, on the selected track (seq.c) */    /* G_MIDI: what goes to MIDI OUT (seq.c seq_out_on) */
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T"};
static const char *const N_SDIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1BAR", "2BAR"};   /* core.h div_units */
static const char *const N_DLY[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/8D", "1/16D", "1/4D"};   /* core.h dly_units
                                                                          * (2.6: 1/4D, after Felucca 1.5.1) */
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_CLKOUT[] = {"OFF", "OUT"};   /* 2.7, GLO > MIDI 3 > CLOCK: OUT, the MIDI clock out */
static const char *const N_DRMAP[] = {"GM", "1-16"};   /* (2.7) GLO > MIDI 3: DR MAP */
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE"};   /* seq.c kb_map; 1 = SNAP as the old ON */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"};
static const char *const N_ORDER[] = {"NOTE", "PLAY", "SCL"};   /* SCL (chuvaFM, do winampFM): uma tecla toca a escala (seq.c
                                                                * arp_list); o Sloop lê PLAY */
static const char *const N_CLICK[] = {"OFF", "REC", "ON"};   /* G_CLOCK is the metronome (seq.c click_tick) */
static const char *const N_NOTE[] = {"DÓ", "DÓ#", "RÉ", "RÉ#", "MI", "FÁ", "FÁ#", "SOL", "SOL#", "LÁ", "LÁ#", "SI"};
static const char *const N_DASH[] = {"--"};
static const char *const N_SYNC[] = {"INT", "USB", "TRS"};   /* G_SYNC: the tempo and PLAY / STOP from (seq.c mclk) */
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_GIRE[] = {"GIRE", "GO"};
static const char *const N_SLCR[] = {"OFF", "GATE", "STUT"};             /* SL_OFF .. SL_STUT (slicer.c) */
static const char *const N_SLDIV[] = {"1/8", "1/16", "1/32", "8T", "16T", "32T"};   /* SL_DEN */
static const char *const N_CHORD[] = {"OFF", "TRIAD", "7TH", "9TH", "SUS4", "POWER"};   /* seq.c CHORD_DEG */
static const char *const N_ROLL[] = {"1/8", "1/16", "1/32", "32T", "1/64"};   /* seq.c ROLL_DEN */
static const char *const N_ENGNAME[] = {"ANALOG", "DIGITAL", "PHASE", "LOFI", "SAMPLE", "VOICE", "TRIO", "WHEEL", "GRAIN",
                                        "FM6", "PHYS", "NOISE", "PIANO", "CORDAS", "SANFON", "SOPRO", "METAIS"};

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_ED_FX] = PD("TRIM", F_INT, -64, 63, 0),   /* the sound's level trim, 1/2 dB (presets set it) */
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_SWING, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_ONOFF, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = PE("SCL", N_SCALE, 0),
    [P_QUANT] = PE("QNT", N_QUANT, 0),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_SDIV, 2),
    [P_SSWING] = PD("SWG", F_SWING, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_DIST] = PD("DST", F_PCT, 0, 127, 0),
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_ALLOC] = PE("ALLOC", N_ALLOC, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_SLCR] = PE("SLCR", N_SLCR, 0),
    [P_SLPAT] = PD("PAT", F_INT, 1, 16, 1),        /* SL_PAT[] */
    [P_SLRATE] = PE("RATE", N_SLDIV, 1),
    [P_SLDEPTH] = PD("DEPTH", F_PCT, 0, 127, 127),
    [P_CHORD] = PE("CHORD", N_CHORD, 0),
    [P_TFLT] = PD("FILT", F_FILT, -64, 63, 0),
    [P_STRUM] = PD("STRUM", F_INT, -60, 60, 0),   /* ms a note: > 0 low to high (down), < 0 high to low */
    [P_VLEAD] = PE("VLEAD", N_ONOFF, 0),
    /* 2.6, after Felucca 1.5 / 1.4. The INSERT (fx.c track_insert): TYPE OFF = as before. A B C as the editor
     * protocol names them; the device shows the type's own labels (ins_desc) */
    [P_ITYPE] = PE("INSRT", N_ITYPE, 0),
    [P_IA] = PD("INS A", F_PCT, 0, 127, 64),
    [P_IB] = PD("INS B", F_PCT, 0, 127, 96),
    [P_IC] = PD("INS C", F_PCT, 0, 127, 96),
    [P_IMIX] = PD("MIX", F_PCT, 0, 127, 127),
    [P_FTYPE] = PD("CORO", F_PCT, 0, 127, 0),     /* (etapa 10d) as vozes: o CORO (eng_formant.c); no ANALÓGICO, o tipo do filtro (tp_desc) */
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),          /* OFF = ATK DEC REL in ms, as before (voice.c) */
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),           /* LFO 2: OFF = RATE, as before */
    [P_LTRIG] = PE("TRIG", N_LTRIG, 0),
    [P_LPOL] = PE("POL", N_LPOL, 0),
};
static const param_desc_t FT_D = PE("TYPE", N_FTYPE, 0);        /* ANALOG's filter, LP = as before (eng_analog.c) */
static const param_desc_t *tp_desc(uint32_t e, uint32_t id) { return id == P_FTYPE && !e ? &FT_D : &TP[id]; }
/* a preset's extra parameters (preset_t.x) into p, each clamped to its range */
POR_NOTA static void preset_extras(int16_t *p, const preset_t *pr)
{
    uint32_t i;
    for (i = 0; i + 1u < 8u; i += 2u) {
        int32_t id = pr->x[i] - 1;
        if (id >= 0 && id < P_E0)
            p[id] = (int16_t)clamp(pr->x[i + 1u], TP[id].min, TP[id].max);
    }
}


static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 90),
    [G_SWING] = PD("SWING", F_SWING, 0, 100, 0),
    [G_CLOCK] = PE("CLICK", N_CLICK, 0),            /* (the old CLK slot: projects keep their format) */
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),
    [G_DTIME] = PE("TIME", N_DLY, 1),
    [G_DFDBK] = PD("FDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 40),
    [G_CDEPTH] = PD("CDP", F_PCT, 0, 127, 60),
    [G_MIDI] = PE("OUT", N_MOUT, 0),            /* MIDI OUT: the keys, or the sequencer too (a setting of the FM-1) */
    [G_SYNC] = PE("SYNC", N_SYNC, 0),           /* a setting of the FM-1, not of a project (panel.c lights_sync) */
    [G_ROUTE] = PE("IN", N_MIN, 0),             /* MIDI IN: NOTES (and the clock), CLOCK only, or CH n: that channel only (a setting of the FM-1) */
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
    [G_SLOT] = {"SECT", F_INT, 1, 4, 1, N_SECT, 0},     /* (2.7: A..D, the song's sections; "SLOT" 1..4 before) */
    [G_NAME] = PE("NAME", N_DASH, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
    [G_ENGGO] = PE("", N_GIRE, 0),                   /* (o lugar do SET do Sloop, sem página; 0.5: a música de exemplo saiu) */
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    [G_DRCH] = PE("CH4", N_MCH, 10),                  /* GM drum part (track 4) MIDI channel, 0 = OFF (2.6: as GLO > MIDI's CH1..3) */
    [G_DRLVL] = PD("LVL", F_INT, 0, 127, 100),
    [G_DRREV] = PD("REV", F_INT, 0, 127, 16),
    [G_DUST] = PD("DUST", F_PCT, 0, 127, 0),
    [G_DUCK] = PD("DUCK", F_PCT, 0, 127, 0),
    [G_FILT] = PD("FILT", F_FILT, -64, 63, 0),
    [G_ROLL] = PE("ROLL", N_ROLL, 1),
    [G_NEWPRJ] = PE("NEW", N_GO, 0),
    [G_DRDLY] = PD("DLY", F_INT, 0, 127, 0),
    [G_CH1] = PE("CH1", N_MCH, 1),                /* 2.6, GLO > MIDI: synth track 1's channel, in and out (OFF: */
    [G_CH2] = PE("CH2", N_MCH, 2),                /* no MIDI in; out on its old one) */
    [G_CH3] = PE("CH3", N_MCH, 3),
    [G_CHOTH] = PE("OTHER", N_MOTH, 0),           /* the channels no track has: SEL the selected track, OFF none */
    [G_TXSRC] = PE("SRC", N_TXSRC, 0),            /* 2.6, GLO > TEXTURE: the bed under the mix (OFF: none) */
    [G_TXLVL] = PD("LEVEL", F_PCT, 0, 127, 64),
    [G_TXTONE] = PD("TONE", F_FILT, -64, 63, 0),  /* left a low-pass, right a high-pass, centre open */
    [G_TXMOVE] = PD("MOVE", F_PCT, 0, 127, 40),   /* how much it breathes (level and colour), over RATE */
    [G_TXRATE] = PE("RATE", N_TXRATE, 2),
    [G_TXWHEN] = PE("WHEN", N_TXWHEN, 0),         /* PLAY: while the transport runs (fades in / out); ALWAYS */
    [G_TXDUCK] = PE("DUCK", N_ONOFF, 0),          /* ON: the kick pumps it too (GLO > MASTER > DUCK) */
    [G_FXCH] = PE("FX CH", N_MCH, 0),
    [G_DRMAP] = PE("DR MAP", N_DRMAP, 0),
    [G_CLKOUT] = PE("CLOCK", N_CLKOUT, 0),       /* 2.7, GLO > MIDI 3: MIDI clock and START / STOP out on USB (seq.c) */
    [G_RMCH] = PE("REMOTE", N_MCH, 0),           /* 2.7, GLO > MIDI 3: the buttons over MIDI (CC 102..115, seq.c remote_cc) */        /* 2.7, GLO > MIDI 3: MIDI notes -> drum sounds (seq.c midi_drum_lane) */            /* 2.7, GLO > MIDI 3: the punch-in FX's channel (seq.c midi_fx) */
    [G_BEND] = PD("BEND", F_SEMI, 1, 12, 2),      /* 2.6, GLO > MIDI 2: MIDI pitch bend's range (a setting of the FM-1) */
    [G_FXFADE] = PD("FADE", F_INT, 0, 15, 0),     /* 2.7.2: the punch-in FX fade (FX layer SELECT), 0 off .. 15 (punch.c) */
};

static const param_desc_t DRUM_KIT_DESC = PE("KIT", DRUM_KIT_NAMES, 0);
/* the INSERT's A B C as its TYPE means them (TP's ranges and defaults): the drives DRIVE TONE LEVEL, CRUSH BITS RATE
 * LPF, the swept ones RATE DEPTH FDBK; OFF TP's own */
#define PU(l, f, df, n, u) {l, f, 0, 127, df, n, u}
static const param_desc_t INS_DESC[3][3] = {
    {PU("DRIVE", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("LEVEL", F_DB, 96, 0, 0)},
    {PU("BITS", F_INT, 64, N_IBITS, 0), PU("RATE", F_INT, 96, N_IRATE, "Hz"), PU("LPF", F_CUTOFF, 96, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_PCT, 96, 0, 0), PU("FDBK", F_PCT, 96, 0, 0)},
};
#undef PU
POR_NOTA static const param_desc_t *ins_desc(int32_t type, uint32_t k)
{
    if (type <= 0 || type >= (int32_t)NELEM(N_ITYPE))
        return &TP[P_IA + k];
    return &INS_DESC[type < 5 ? 0 : type == 5 ? 1 : 2][k % 3u];   /* (SOFT .. FUZZ, CRUSH, the swept ones) */
}
static const param_desc_t ESYNC_DESC[3] = {   /* ATK DEC REL with ENV SYNC on: the range and defaults as ever */
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};

POR_NOTA static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if(is_drum(t) && id==P_E0) return &DRUM_KIT_DESC;
    if (id >= P_IA && id <= P_IC)                     /* the INSERT's values as its TYPE names them */
        return ins_desc(t->p[P_ITYPE], id - P_IA);
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))   /* ENV SYNC: note values */
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    return tp_desc(t->eng_req % NENGINES, id);
}

/* a knob turned `steps` on an F_INT with a 0-terminated name list (ENV SYNC's note values, the INSERT's BITS and
 * RATE): a name a detent, landing on the first value that shows it (2.6, as Felucca 1.5's ENV SYNC) */
static int32_t names_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    int32_t n = 0, range = d->max - d->min + 1, k;
    while (d->names[n])
        n++;
    k = clamp((clamp(v, d->min, d->max) - d->min) * n / range + steps, 0, n - 1);
    return d->min + (k * range + n - 1) / n;
}

/* value string (<= 5 chars) and unit for a parameter value */
POR_NOTA static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    switch (d->fmt) {
    case F_PCT:                                       /* of the range: 0 .. 100 % */
        fmt_int(val, d->max > 0 ? (v * 100 + d->max / 2) / d->max : v);
        *unit = "%";
        break;
    case F_SWING:                                     /* 0 straight .. 100 the most (2.5: it showed MPC's 50..75 %,
                                                       * the share of a step pair the first one gets: confusing) */
        fmt_int(val, clamp(v, 0, 100));
        break;
    case F_FILT:                                      /* LP 1..100 % closed, HP 1..100 % */
        if (!v) {
            str_cpy(val, "OFF", 6);
        } else {
            str_cpy(val, v < 0 ? "LP" : "HP", 6);
            fmt_int(val + 2, v < 0 ? (-v * 100 + 32) / 64 : (v * 100 + 31) / 63);
            *unit = "%";
        }
        break;
    case F_BIPCT:
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 64);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else if (h < 10000u) {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        } else {
            fmt_int(val, (int32_t)((h + 500u) / 1000u));   /* "12 kHz": "12.5" would leave no room for the unit */
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else if (LEVEL_DB_X10[v] > -100) {
            fmt_fix(val, LEVEL_DB_X10[v], 1);
            *unit = "dB";
        } else {
            fmt_int(val, (LEVEL_DB_X10[v] - 5) / 10);   /* "-12 dB": five characters leave no room for the unit */
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, d->names[v < d->min ? d->min : v > d->max ? d->max : v], 8);   /* (os do Sloop: até 5; os nossos: até 7) */
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_NOTAOIT:                                   /* (chuvaFM) a nota com a oitava: G4 */
        str_cpy(val, N_NOTE[v % 12], 6);
        fmt_int(val + str_len(val), v / 12 - 1);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (d->names[k])
                k++;
            str_cpy(val, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 6);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_MIDI,                 /* chuvaFM: relógio e MIDI, pelo menu */
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK, SC_SONG, SC_DRUM };
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_INS };

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;

enum { PX_AMODO = 0xE0, PX_ADIR, PX_ALOAD, PX_QGRADE, PX_QFORCA, PX_2M, PX_2ESQ, PX_2DIR, PX_2ONDE, PX_RESO, PX_ALADO, PX_BAL, PX_N,   /* (abaixo: px_le, px_poe) */
       PX_ECO = 0xEC, PX_SALA, PX_BRILHO, PX_FILTG, PX_TEMPO,       /* estes são um parâmetro de sempre, o da faixa ou o geral (px_desc) */
       PX_V1, PX_V2, PX_V3, PX_V4, PX_FIM,
       PX_O1 = PX_FIM, PX_O2, PX_O3, PX_O4 };                         /* 0.4: a ÓRBITA (orb_par, punch.c) */                         /* e estes, o volume de cada faixa: a mesa */
static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {0xFF, P_ED_PIT, P_ED_SHP, P_ESYNC}},   /* (P_ED_FX: the level trim, no
                                                                       * page); 2.6: ESYNC, ENV's times as note values */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LSYNC, P_LWAVE, P_LFADE}},   /* chuvaFM 0.4: RITMO na primeira */
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_LPHASE, P_LTRIG, P_LPOL, 0xFF}},   /* 2.6 (Felucca 1.4): SYNC TRIG POL */
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, PX_BAL, P_LD_SHP, P_LD_AMP}},   /* 0.5: KNOB 2 = BALANÇO */
    {"DRUM FX", FAM_FX, SC_TRACK, GR_NONE, {PX_V4, PX_SALA, PX_ECO, P_TFLT}},   /* chuvaFM 0.4: só na faixa de bateria (page_shown) */
    {"VCO", FAM_FX, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},   /* chuvaFM 0.4 FX NOVO: a fila única. VCO = EDIT 1, atalho */
    {"VCF", FAM_FX, SC_TRACK, GR_NONE, {P_TFLT, PX_RESO, P_ED_FLT, P_LD_FLT}},   /* FILTRO ASSOBIO ABRE ONDA: ABRE e ONDA só aqui */
    {"DLY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},
    {"ORBIT", FAM_FX, SC_GLOBAL, GR_NONE, {PX_O1, PX_O2, PX_O3, PX_O4}},   /* ÓRBITA: os grãos da música toda (punch.c) */
    {"MASTER", FAM_FX, SC_GLOBAL, GR_NONE, {G_DUST, G_DUCK, G_FILT, G_ROLL}},   /* ECLIPSE */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_REV, P_CHOR, P_DLY, P_DIST}},   /* EFEITOS: SALA CORO ECO SUJEIRA */
    {"REV/CHO", FAM_FX, SC_GLOBAL, GR_NONE, {G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH}},
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},   /* 2.6 (Felucca 1.5): the track's INSERT (fx.c) */
    {"INSERT 2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},   /* .. its dry / wet (0.4: os repetidos saíram) */
    {"TEXTURE", FAM_FX, SC_GLOBAL, GR_NONE, {G_TXSRC, G_TXLVL, G_TXTONE, G_TXMOVE}},   /* 0.4: TEXTURA 2 saiu */
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},   /* FATIADOR, sempre o último */
    {"SEL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_CHORD}},
    {"SEL VCO", FAM_SCL, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},   /* chuvaFM 0.5: a tela VCO também aqui, página 2 de SEL */
    {"SEL 2", FAM_SCL, SC_TRACK, GR_SCALE, {P_TRANS, P_STRUM, P_VLEAD, P_VOICE}},   /* (2.4: the chords played) 0.5: VOZES veio de EDIT */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_E4, P_E5, P_E7}},   /* ANALOG only (2.6, Felucca 1.5): TYPE CUT
                                                                          * RES KTR (page_shown) */
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {0xFF, P_GLIDE, P_GLMODE, P_PRIO}},   /* (0.5: VOZES foi para SEL, página do acorde) */
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"MIXER", FAM_GLO, SC_TRACK, GR_NONE, {PX_V1, PX_V2, PX_V3, PX_V4}},   /* chuvaFM 0.4: a mesa */
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_TUNE}},
    {"SPLIT", FAM_GLO, SC_TRACK, GR_NONE, {PX_2M, PX_2ESQ, PX_2DIR, PX_2ONDE}},   /* chuvaFM: duas mãos */
    {"CLOCK", FAM_MIDI, SC_GLOBAL, GR_NONE, {G_SYNC, G_CLKOUT, G_BPM, G_CLOCK}},
    {"MIDI", FAM_MIDI, SC_GLOBAL, GR_NONE, {G_CH1, G_CH2, G_CH3, G_DRCH}},   /* 2.6: each track's channel, the drums' too */
    {"MIDI 2", FAM_MIDI, SC_GLOBAL, GR_NONE, {G_ROUTE, G_CHOTH, G_MIDI, G_BEND}},   /* 2.6: IN, OTHER, OUT, BEND: every MIDI
                                                                           * setting in these two pages (IN and OUT on
                                                                           * SYSTEM too, the drums' channel on DRUMS) */
    {"MIDI 3", FAM_MIDI, SC_GLOBAL, GR_NONE, {G_FXCH, G_DRMAP, G_RMCH, G_FXFADE}},   /* 2.7: the punch-in FX over MIDI */
    {"SECTION", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, 0xFF, G_LOAD, G_SAVE}},   /* ("PROJECT" before 2.7) */   /* (KNOB 2: ERASE, 2.6: ui_input.c) */
    {"SONG", FAM_SAVE, SC_SONG, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_NONE, {G_CLRSEQ, G_INITSND, 0xFF, G_NEWPRJ}},   /* (0.5: a música de exemplo saiu; KNOB 3 vazio) */
    {"ARP", FAM_ARP, SC_TRACK, GR_NONE, {PX_AMODO, PX_ADIR, P_AOCT, P_ARATE}},   /* chuvaFM (decisão de 16/12): MODO, DIREÇÃO, */
    {"ARP 2", FAM_ARP, SC_TRACK, GR_NONE, {PX_TEMPO, P_AGATE, P_ASWING, PX_ALOAD}},   /* OITAVA, RITMO; TEMPO, GATE, SWING, LOAD */
    {"NOTES", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* (2.7.2: the NOTES editor; "STEP" before) */
    {"NOTES 2", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* chuvaFM: as mesmas notas, com mais colunas (ui.zoom) */
    {"DRUMS", FAM_SEQ, SC_DRUM, GR_NONE, {0, 0xFF, 0xFF, 0xFF}},   /* a faixa de bateria: no lugar das notas. O primeiro */
    {"DRUMS 2", FAM_SEQ, SC_DRUM, GR_NONE, {3, 0xFF, 0xFF, 0xFF}},   /* número é drum_page (ui_studio.c): grade, grade larga, */
    {"KIT", FAM_EDIT, SC_DRUM, GR_NONE, {1, 0xFF, 0xFF, 0xFF}},      /* o kit, um tambor: o som da bateria, só em EDIT (0.4) */
    {"SOUND", FAM_EDIT, SC_DRUM, GR_NONE, {2, 0xFF, 0xFF, 0xFF}},
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
    {"TIMING", FAM_SEQ, SC_TRACK, GR_NONE, {PX_QGRADE, PX_QFORCA, 0xFF, 0xFF}},   /* chuvaFM: acertar no tempo */
    {"TRACKS", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* HOME 1: a principal (home_param: SWING FILTRO PASSOS ECO) */
    {"PRESETS", FAM_TRK, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* HOME 2: escolher o som, ou o kit */
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))

/* ---- chuvaFM: knobs que não são um parâmetro só. A página guarda um número PX_*; page_desc mostra o valor pela cópia px_v e
 * edit_param (ui_input.c) escreve por px_poe. Nada disto muda o formato dos projetos: o arpejo são P_AMODE, P_AHOLD e P_AORDER
 * de sempre, e o LOAD vai num lugar do projeto que o Sloop não lê (project.c px_guarda) */
/* 0.4: a faixa dividida, que lado arpeja: 0 OS DOIS, 1 ESQ, 2 DIR (o outro toca normal). ARP 2, KNOB 1, no lugar do TEMPO só com a
 * divisão ligada nesta faixa. Não vai para o projeto: ao ligar, OS DOIS */
static uint8_t arp_lado;
static const char *const N_ALADO[] = {"OS DOIS", "ESQ", "DIR"};
static uint8_t arp_load[NPART];                  /* ARP 2 > LOAD: 0 não, 1..16 um desenho do fatiador (slicer.c SL_PAT): em que passos toca */
static uint8_t arp_dir[NPART] = {1, 1, 1};       /* a DIREÇÃO lembrada com o arpejo desligado */
static const char *const N_AMODO[] = {"OFF", "ON", "HOLD"};
/* PARADO só existe em HOLD: as notas ficam soando sem arpejo (o KBD HOLD do Sloop). TOCADA e INVERSA: a ordem dos dedos */
static const char *const N_ADIR[] = {"PARADO", "SOBE", "DESCE", "VAIVEM", "VEMVAI", "SORTE", "TOCADA", "INVERSA", "REPETE",
                                     "SOBE+8", "FECHA", "ABRE", "DEDINHO", "POLEGAR", "PASSEIO", "ACORDE", "ESCALA"};
static const uint8_t ADIR_AM[17] = {0, 1, 2, 3, 7, 4, 5, 2, 6, 8, 9, 10, 11, 12, 13, 14, 1};   /* P_AMODE de cada uma (seq.c AM_*) */
/* acertar no tempo (essenciais.c tempo_gira, seq.c tempo_acerta) */
static const char *const N_QGRADE[] = {"1/8", "1/16", "1/32", "8T", "16T"};
static uint8_t qz_grade = 1, qz_forca;
/* teclado dividido (core.h split_on, voice.c mao_de): a faixa mao_trk tem dois sons; da tecla split_key para a direita, o da direita
 * (0.5: pela tecla; o KNOB 4 mostra o nome dela, 53 + split_key) */
#define SPLIT_DEF 14                             /* sol 4: oito teclas brancas para cada mão */
static uint8_t split_vale;                       /* a faixa escolhida é a dividida, e as teclas estão livres para tocar */
#define ADIR_INV 7u                              /* com P_AORDER 1 */
#define ADIR_ESC 16u                             /* com P_AORDER 2 */
static const param_desc_t PXD[PX_N - PX_AMODO] = {
    [PX_AMODO - PX_AMODO] = PE("MODE", N_AMODO, 0),
    [PX_ADIR - PX_AMODO] = PE("DIR", N_ADIR, 1),
    [PX_ALOAD - PX_AMODO] = PE("LOAD", N_MCH, 0),
    [PX_QGRADE - PX_AMODO] = PE("GRID", N_QGRADE, 1),
    [PX_QFORCA - PX_AMODO] = PD("AMT", F_PCT, 0, 100, 0),
    [PX_2M - PX_AMODO] = PE("SPLIT", N_ONOFF, 0),
    [PX_2ESQ - PX_AMODO] = PD("LEFT", F_INT, 0, 999, 0),     /* (o lugar do som na lista: a tela mostra o nome) */
    [PX_2DIR - PX_AMODO] = PD("RIGHT", F_INT, 0, 999, 0),
    [PX_2ONDE - PX_AMODO] = PD("AT", F_NOTAOIT, 58, 75, 53 + SPLIT_DEF),
    [PX_RESO - PX_AMODO] = PD("RESO", F_INT, 0, 10, 0),
    [PX_ALADO - PX_AMODO] = PE("SIDE", N_ALADO, 0),
    [PX_BAL - PX_AMODO] = PD("SWAY", F_PCT, 0, 127, 0),      /* 0.5, LFO 3: a onda leva o som de um lado ao outro (track_t.bal, fx.c) */
};
static uint8_t flt_reso, settings_later;         /* fx.c, panel.c: o ASSOBIO do filtro é um ajuste do aparelho */
static uint32_t arp_modo(const track_t *t) { return t->p[P_AHOLD] ? 2u : t->p[P_AMODE] != 0; }
static uint32_t lado_pos(uint32_t lado);         /* ui.c: o teclado dividido, SEL página 3 */
static void lado_anda(uint32_t lado, int32_t d), mao_liga(int liga), mao_onde(uint32_t k);
POR_NOTA static int32_t px_le(const track_t *t, uint32_t id)
{
    uint32_t i, p = (uint32_t)(t - trk) % NPART, m = (uint32_t)t->p[P_AMODE], o = (uint32_t)t->p[P_AORDER];
    switch (id) {
    case PX_AMODO:
        return (int32_t)arp_modo(t);
    case PX_ADIR:
        if (!m)
            return t->p[P_AHOLD] ? 0 : arp_dir[p];
        if (o == 2u)
            return (int32_t)ADIR_ESC;
        if (m == 2u && o)
            return (int32_t)ADIR_INV;
        for (i = 1; i < ADIR_ESC && ADIR_AM[i] != m; i++)
            ;
        return (int32_t)i;
    case PX_ALOAD:
        return arp_load[p];
    case PX_QGRADE:
        return qz_grade;
    case PX_QFORCA:
        return qz_forca;
    case PX_2M:
        return split_on && mao_trk == song.sel;
    case PX_2ESQ:
    case PX_2DIR:
        return (int32_t)lado_pos(id - PX_2ESQ);
    case PX_2ONDE:
        return 53 + split_key;
    case PX_RESO:
        return flt_reso;
    case PX_ALADO:
        return arp_lado;
    case PX_BAL:
        return t->bal;
    default:
        return 0;
    }
}
POR_NOTA __attribute__((noinline)) static void px_poe(track_t *t, uint32_t id, int32_t v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART, m = arp_modo(t), d = (uint32_t)px_le(t, PX_ADIR);
    if (id >= PX_ALOAD) {
        if (id == PX_ALOAD)
            arp_load[p] = (uint8_t)v;
        else if (id == PX_2M)
            mao_liga(v != 0);
        else if (id == PX_2ONDE)
            mao_onde((uint32_t)v - 53u);
        else if (id == PX_RESO)
            flt_reso = (uint8_t)v, settings_later = 1;
        else if (id == PX_ALADO)
            arp_lado = (uint8_t)v;
        else if (id == PX_BAL)
            t->bal = (uint8_t)v;
        else
            lado_anda(id - PX_2ESQ, v - px_le(t, id));
        return;
    }
    if (d)
        arp_dir[p] = (uint8_t)d;
    if (id == PX_AMODO) {
        if ((uint32_t)v == m)
            return;
        m = (uint32_t)v, d = arp_dir[p];
    } else {
        d = !v && m != 2u ? 1u : (uint32_t)v;
        if (d)
            arp_dir[p] = (uint8_t)d;
        if (!m)
            return;                              /* (desligado: só lembra) */
    }
    if (m && d)
        t->p[P_AORDER] = (int16_t)(d == ADIR_ESC ? 2 : d == ADIR_INV);
    t->p[P_AHOLD] = (int16_t)(m == 2u);
    t->p[P_AMODE] = (int16_t)(m ? ADIR_AM[d] : 0u);
}
static int16_t px_v[PX_N - PX_AMODO];
/* ÓRBITA (0.4): os grãos da música toda. ESTILO, PEDRAS (quantas nascem, e curtas), VOLTAS (cada uma repete), ÓRBITA (quanto se ouve).
 * Não vão para o projeto: ao ligar, desligada (ÓRBITA 0) */
static const char *const N_ORB[] = {"GRÃO", "MOSAICO", "AVESSO", "NUVEM"};
static int16_t orb_par[4] = {1, 64, 2, 0};
static const param_desc_t ORBD[4] = {PE("STYLE", N_ORB, 1), PD("ROCKS", F_PCT, 0, 127, 64), PD("TURNS", F_INT, 1, 8, 2),
                                     PD("MIX", F_PCT, 0, 127, 0)};
/* (0.5, etapa 9a) o KNOB 1 da tela VCO nunca troca o instrumento: onde o E0 é a gravação, o objeto, o tipo ou a ligação, ele sai da tela (o
 * valor fica no som) e entra outro ajuste do motor, o escolhido por medida (_estudo/knob1-186.md). Por motor; 0: o E0 mesmo. Exceções: o PAN
 * FLUTE do ANALÓGICO; as gravações de baixo (o BRILHO quase não muda: SUJEIRA); o DRAWBARS do FM DE 6; sitar, harpa e tanpura (os que
 * ressoam: ZUMBIDO); cavaco, tres e BABY BASS (CAIXA); a viola (DUPLA); os violões ficam com o TIPO. (9b) BRILHO no SOFT PAD e no REQUINTO */
#define PAN_FLUTE 16                                        /* o preset dele no ANALÓGICO */
#define ENGI_VOZ 5u
static int eh_voz(const track_t *t) { return t->user || (t->preset != 3u && t->preset != 4u); }      /* (WOW BASS e HARMONICA usam o motor e não são vozes: os knobs de antes) */
POR_NOTA static uint32_t knob1_de(const track_t *t)                  /* o parâmetro que o KNOB 1 da VCO mexe */
{
    static const uint8_t K1[] = {0, 4, 0, 0, 4, 0, 0, 0, 7, 4, 4, 7, 0, 0, 0, 4, 4};
    uint32_t e = t->eng_req % NENGINES, k = e < sizeof K1 ? K1[e] : 0u;
    int32_t v = t->p[P_E0], s = t->p[P_E7];
    if (e == 0u && t->preset == PAN_FLUTE)
        k = 5;
    if ((e == 4u && v == 1) || (e == ENGI_PHYS && v == 3) || (e == ENGI_CORDAS && v > 1 && v < 7))
        k = e == ENGI_CORDAS && v == 2 ? 4 : 6;
    if ((e == ENGI_FM6 && s == 4) || (e == ENGI_CORDAS && v == 5))
        k = 2;
    if (e == ENGI_FM6 && s == 6)
        k = 0;
    if (e == ENGI_NOISE && nz_modo(t) >= NZ_RAIN)               /* (etapa 10a) RAIN: PINGOS */
        k = 5;
    if (e == ENGI_VOZ && eh_voz(t))                             /* (etapa 10d) as vozes: CORO; a FALA e o LA LA: LETRA */
        return t->p[P_E0] < 0 ? P_E1 : P_FTYPE;
    return P_E0 + k;
}
/* o knob que a página mostra de verdade. ARP 2, KNOB 1: LADO com a divisão ligada nesta faixa; TEMPO sem ela. VCO: KNOB 1 acima, e na segunda
 * página o lugar do que subiu fica com o ATAQUE (DURAÇÃO nos METAIS, que já têm um ATAQUE; vazio no FM DE 6, que tem o envelope dele). Nas gravações, a percussão tem AFINA e BRILHO, e as
 * que não têm laço, DURAÇÃO no lugar de REPETE. (9b) Se o que subiu é da primeira página (BRILHO), o lugar dele fica com o que subiria nos
 * outros; e no FM DE 6 o último knob é o VIBRATO (era o SOM, que trocava o instrumento e o desenho) */
POR_NOTA static uint32_t px_lado(const page_t *pg, uint32_t id)
{
    const track_t *t = TSOM;
    if (pg->scope == SC_ENGINE && !is_drum(TSEL)) {
        uint32_t k = knob1_de(t), v = 1u << (t->p[P_E0] & 15), s = t->eng_req == 4u;
        if (t->eng_req == ENGI_VOZ && eh_voz(t)) {                                     /* CORO VOGAL BOCA AR; VOGAL2 TEMPO CORDA NITIDEZ (o SORTEIO fica no som, sem knob) */
            static const uint8_t KV[2][8] = {{P_FTYPE, P_E0, P_E3, P_E5, P_E1, P_E2, P_E4, P_E6},
                                             {P_E1, P_E7, P_E3, P_E5, P_FTYPE, P_E2, P_E4, P_E6}};       /* FALA: LETRA ALTURA BOCA AR; CORO CONSOANTE CORDA NITIDEZ */
            return id - P_E0 < 8u ? KV[t->p[P_E0] < 0][id - P_E0] : id;
        }
        if (s && (v & 0x80u) && id <= P_E1)
            return id == P_E0 ? P_E1 : P_E4;
        if (s && (v & 0x9Eu) && id == P_E3)
            return P_REL;
        {
            uint32_t fm = t->eng_req == ENGI_FM6, r = k == P_E2 ? fm ? P_E4 : P_E6 : k;
            if (fm && id == P_E7)
                return P_LD_PIT;
            return id == P_E0 ? k : id == r ? fm ? 0xFFu : t->eng_req == ENGI_METAIS ? P_REL : P_ATK : id == k ? r : id;
        }
    }
    return pg->scope == SC_TRACK && id == PX_TEMPO && split_on && mao_trk == song.sel ? PX_ALADO : id;
}
POR_NOTA static const param_desc_t *px_desc(const track_t *t, uint32_t id, int16_t **valp)
{
    if (id >= PX_O1) {
        *valp = &orb_par[id - PX_O1];
        return &ORBD[id - PX_O1];
    }
    if (id >= PX_V1) {
        id -= PX_V1;
        *valp = id < NPART ? &trk[id].p[P_LEVEL] : &song.g[G_DRLVL];
        return &GP[G_DRLVL];
    }
    if (id >= PX_ECO) {                          /* ECO e SALA: na bateria, os dela são ajustes gerais. BRILHO: quanto o envelope abre o som */
        static const uint8_t T[3] = {P_DLY, P_REV, P_ED_FLT}, G[5] = {G_DRDLY, G_DRREV, G_DRREV, G_FILT, G_BPM};
        if (id >= PX_FILTG || is_drum(t)) {
            *valp = &song.g[G[id - PX_ECO]];
            return &GP[G[id - PX_ECO]];
        }
        id = T[id - PX_ECO];
        *valp = (int16_t *)&t->p[id];
        return &TP[id];
    }
    *valp = &px_v[id - PX_AMODO];
    **valp = (int16_t)px_le(t, id);
    return &PXD[id - PX_AMODO];
}

/* the drum track has no sound of its own: it uses the global pages (not the preset
 * pages, nor TOOLS > INIT: page_desc), STEP, PATTERN, SLICER and TRACKS; every other page
 * shows "DRUM TRACK" */
POR_NOTA static int page_for_drum(const page_t *pg)
{
    if (pg->graph == GR_BROWSE)                     /* (chuvaFM: HOME 2 mostra os kits) */
        return 1;
    if (pg->scope == SC_STEP)                       /* (2.4) the synth steps' roll: the drums have their grid. Reached */
        return 0;                                   /* by ALGO from a synth track, it drew the drum steps as notes */
    if (pg->scope == SC_GLOBAL)
        return pg->graph != GR_USER;
    return pg->scope != SC_ENGINE && (pg->scope != SC_TRACK || pg->fam == FAM_SEQ || pg->graph == GR_SLCR || (pg->id[0] >= PX_V1 && pg->id[0] < PX_FIM) ||
                                      pg->graph == GR_INS);   /* (0.4: o VCF não: o filtro da bateria está no SOM DA BATERIA) */
}
/* a page the buttons and SELECT reach on the selected track: EDIT > FILTER (TYPE) on ANALOG only; chuvaFM: SEQ tem as notas ou a
 * bateria, conforme a faixa, e FX e SAVE pulam o que a bateria não usa (os outros botões avisam que a página é das faixas 1 a 3) */
POR_NOTA static int page_shown(const page_t *pg)
{
    int bat = is_drum(TSEL);
    if (pg->scope == SC_DRUM)
        return bat;
    if (pg->id[0] == PX_V4)
        return bat;
    if (bat && (pg->fam == FAM_SEQ || pg->fam == FAM_FX || pg->fam == FAM_SAVE || pg->fam == FAM_EDIT))
        return pg->scope == SC_SONG || page_for_drum(pg);
    return pg->scope == SC_SONG || pg->scope == SC_STEP || pg->id[0] != P_FTYPE || (!bat && TSOM->eng_req % NENGINES == 0u);
}

POR_NOTA static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = px_lado(pg, pg->id[slot]);
    if (id == 0xFFu || (is_drum(TSEL) && (!page_for_drum(pg) || (pg->scope == SC_GLOBAL && id == G_INITSND)))) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if (id >= PX_AMODO)
        return px_desc(TSEL, id, valp);
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return &GP[id];
    }
    {
        track_t *t = par_trk(id);                   /* (0.5: na faixa dividida, o som de cada mão) */
        *valp = &t->p[id];
        return track_desc(t, id);
    }
}
