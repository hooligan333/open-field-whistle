// whistle 2: the piece, and the pulls of the grid and the scale (whistle 3: the scale
// `auto`).
// Portable and freestanding: no library, no / and no %, no float, no 64-bit, no static constructor.
// Every value that can go under 0 is an int. The editor (wh_edit.h), the player (wh_play.h), the take (wh_take.h)
// and the page (wh_page.h) all take their rules from here: change nothing here without the design.
//
// TIME. A unit is a 1/32 note (12 of the tick's pulses). A note's start and length are KEPT in quarter units
// ("q": a 1/128 note, 3 pulses), four times finer than whistle 1 kept them. The grid's pulls ANSWER in units.
#pragma once

enum {
    WH_NOTES_MOST = 64,      // the notes of a piece
    WH_UNITS_MOST = 1024,    // 32 bars
    WH_Q = 4,                // q in a unit
    WH_Q_MOST = 4096,        // WH_UNITS_MOST in q
    WH_BAR = 32,             // units in a bar
    WH_BEAT = 8,             // units in a beat
    WH_PITCH_LO = 36,        // a kept pitch: 36..108, the tracker's notes
    WH_PITCH_HI = 108,
    WH_QUANT_MOST = 3,       // quant 0..3: the grid is 1 << quant units (1/32, 1/16, 1/8, 1/4)
    WH_SCALES = 7,           // off, major, minor, maj pent, min pent, blues, auto (whistle 3: appended, so the
                             // indices kept in a file keep their meaning)
    WH_SCALE_AUTO = 6,       // auto: the take's end finds the root (wh_take_tidy); it pulls as major with the root
    WH_PULSES_A_UNIT = 12
};

// One word a note:
//   bits 0..11   start in q, 0..4095 (under loop * 4)
//   bits 12..23  length in q less one, 0..4095 (a length of 1..4096 q)
//   bits 24..30  pitch, 36..108
//   bit 31       sharp: the sung pitch was at or above the centre of that semitone (the scale's pull asks it)
// A word of 0 is no note (its pitch is 0).
static inline unsigned wh_note(unsigned start_q, unsigned len_q, unsigned pitch, unsigned sharp) {
    return (start_q & 0xfffu) | (((len_q - 1u) & 0xfffu) << 12) | ((pitch & 0x7fu) << 24) | ((sharp & 1u) << 31);
}
static inline unsigned wh_start_q(unsigned w) { return w & 0xfffu; }
static inline unsigned wh_len_q(unsigned w) { return ((w >> 12) & 0xfffu) + 1u; }
static inline unsigned wh_pitch(unsigned w) { return (w >> 24) & 0x7fu; }
static inline unsigned wh_sharp(unsigned w) { return w >> 31; }

// The piece. The frame is its one writer; the tick reads each word once. A change of more than one word is made
// inside one mask section (the editor's WH_MASK). Notes stand in the order of their kept starts; a note moved or
// added goes behind the notes with an equal start. Words n..63 of `notes` are 0.
struct WhPiece {
    volatile unsigned notes[WH_NOTES_MOST];
    volatile unsigned n;        // 0..64
    volatile unsigned loop;     // UNITS: a multiple of 32, 32..1024
    volatile unsigned quant;    // 0..3
    volatile unsigned scale;    // 0..6 (6: auto)
    volatile unsigned root;     // 0..11
    volatile unsigned tidy;     // 0 or 1: the next take is tidied; kept with the piece
};
// The empty state: n 0, loop 32, quant 1 (1/16), scale 0, root 0, tidy 1.

// The grid's pulls, from q to UNITS. A time is pulled to the nearest line of the grid, a tie going up.
static inline unsigned wh_snap_q(unsigned time_q, unsigned quant) {         // a time, not wrapped
    unsigned g_q = (unsigned)WH_Q << quant;
    return ((time_q + (g_q >> 1)) >> (quant + 2)) << quant;
}
// Where a note begins: a start that is pulled to the loop's end or past it plays at 0.
static inline unsigned wh_snap_start(unsigned w, unsigned quant, unsigned loop) {
    unsigned s = wh_snap_q(wh_start_q(w), quant);
    return s >= loop ? 0u : s;
}
// How long it sounds: its END is pulled as a time (not its length by itself), so an end lands on the line nearest
// to where it was sung; at least one step of the grid.
static inline unsigned wh_snap_len(unsigned w, unsigned quant) {
    unsigned g = 1u << quant, s = wh_snap_q(wh_start_q(w), quant), e = wh_snap_q(wh_start_q(w) + wh_len_q(w), quant);
    return e < s + g ? g : e - s;
}

// The scales: bit i is set when the note i semitones above the root belongs.
// major 0 2 4 5 7 9 11; minor 0 2 3 5 7 8 10; maj pent 0 2 4 7 9; min pent 0 3 5 7 10; blues 0 3 5 6 7 10;
// auto: as major, with the root the take's end found (the piece's root): every pull below treats it as major.
static const unsigned short WH_IN[WH_SCALES] = { 0xfff, 0xab5, 0x5ad, 0x295, 0x4a9, 0x4e9, 0xab5 };

static inline int wh_pc(int p, unsigned root) {        // p - root brought into 0..11; p in -24..151
    int pc = p - (int)root;
    while (pc < 0) pc += 12;
    while (pc >= 12) pc -= 12;
    return pc;
}
static inline int wh_in_scale(int p, unsigned scale, unsigned root) { return (WH_IN[scale] >> wh_pc(p, root)) & 1; }

// The scale's pull: the nearest note of the scale, never leaving 36..108. p in 36..108. When the notes of the
// scale below and above are equally near, `sharp` decides: up when the pitch was sung on the upper side of its
// semitone, else down.
static inline int wh_pull(int p, unsigned sharp, unsigned scale, unsigned root) {
    if (scale == 0) return p;
    int down = wh_pc(p, root), up = down;
    unsigned in = WH_IN[scale];
    for (int d = 0; d < 7; d++) {
        int lo = p - d >= WH_PITCH_LO && ((in >> down) & 1), hi = p + d <= WH_PITCH_HI && ((in >> up) & 1);
        if (lo && hi) return sharp ? p + d : p - d;
        if (lo) return p - d;
        if (hi) return p + d;
        down = down == 0 ? 11 : down - 1;
        up = up == 11 ? 0 : up + 1;
    }
    return p;
}
static inline int wh_pull_note(unsigned w, unsigned scale, unsigned root) {
    return wh_pull((int)wh_pitch(w), wh_sharp(w), scale, root);
}
