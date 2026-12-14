// whistle 3: the page (since whistle 3 also the scale auto and its root, the listening mode), painted whole every frame from a view the frame fills (WhView) through
// three calls the pack binds to the base's paint helpers less the canvas (WhPaint). Portable and freestanding: no
// library, no / and no %, no float, no 64-bit, no static constructor, no recursion. The piece's volatile words are
// each read once a paint (the notes into a copy of 192 bytes).
#pragma once
#include "wh_piece.h"

// The base's colour (OP1F_COLOUR of build_r6e_card.h: 5 bits red, 6 green, 5 blue).
#define WH_RGB(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))

enum {   // the page's colours
    WH_C_BG = WH_RGB(0x00, 0x00, 0x05),      // black
    WH_C_WHITE = WH_RGB(0xff, 0xff, 0xff),   // the chosen note, the open note, PLAY, the live note
    WH_C_LIGHT = WH_RGB(0xcd, 0xd0, 0xc2),   // lightgrey: the title, lit dots, the time line, the third knob
    WH_C_GREY = WH_RGB(0xa2, 0xa4, 0xa6),    // grey: plain words
    WH_C_DARK1 = WH_RGB(0x5b, 0x66, 0x70),   // darkgrey1: the tuning line, words that do nothing now
    WH_C_DARK2 = WH_RGB(0x37, 0x3d, 0x42),   // darkgrey2: bar lines, unlit dots, the level's track
    WH_C_OFF = WH_RGB(0x1e, 0x25, 0x2b),     // offgrey: the roll's ground
    WH_C_NOTE = WH_RGB(0x4c, 0x7d, 0xa8),    // lightblue: the roll's notes (the blue knob chooses them)
    WH_C_BLUE = WH_RGB(0x3c, 0x60, 0x87),    // the four knobs: blue, brown, lightgrey, red
    WH_C_BROWN = WH_RGB(0x8a, 0x65, 0x3c),
    WH_C_RED = WH_RGB(0xe5, 0x28, 0x17),
    WH_C_DBLUE = WH_RGB(0x2b, 0x42, 0x61),   // their dim members, while a take runs (the knobs do nothing)
    WH_C_UMBER = WH_RGB(0x5e, 0x55, 0x4b),
    WH_C_DRED = WH_RGB(0x9e, 0x17, 0x10)
};

enum {   // the canvas and the roll (inclusive pixels)
    WH_PAGE_W = 480, WH_PAGE_H = 224,
    WH_ROLL_X0 = 16, WH_ROLL_X1 = 464, WH_ROLL_Y0 = 100, WH_ROLL_Y1 = 188,
    WH_TUNE_X = 150, WH_TUNE_MID = 240, WH_DOTS_X = 350,
    WH_MODE_X = 350, WH_MODE_Y = 68   // during a take: "mode whistle", under the beat dots, beside the hint
};

// The hint: during a take the first that applies (the frame decides); after a take, for three seconds (the pack
// times them), one of the four notices: it ended by itself, or what the tidying did.
enum WhHint { WH_HINT_NONE, WH_HINT_STAGE_OFF, WH_HINT_NO_INPUT, WH_HINT_WAIT, WH_HINT_ARMED, WH_HINT_ENDED_64,
              WH_HINT_ENDED_32, WH_HINT_TIDIED, WH_HINT_NO_PULSE, WH_HINT_CIN, WH_HINT_COUNT };   // CIN: whistle 6

// Everything the page shows, filled by the pack each frame.
struct WhView {
    const WhPiece* piece;   // the piece (each volatile word read once a paint)
    unsigned sel;           // the chosen note, 0..n-1
    unsigned take;          // 0 off, 1 armed, 2 running
    const unsigned* tk;     // the take's notes so far (note words, as heard), tk_n of them
    unsigned tk_n;          // 0..64
    unsigned open;          // the open note as a note word (its start and pitch; its length is not read), 0 none
    unsigned t_q;           // running: q since the take began (16 bits: the stage's time less the take's t0)
    unsigned live_note;     // the note sounding or last heard, 0 none yet
    unsigned sounding;      // 1: live_note sounds now; 0: it is the last heard
    int cents;              // -50..50 off live_note (shown while it sounds)
    unsigned level;         // the level word (live_level): its bar is its count of bits
    unsigned muted;         // the stage's mute holds
    unsigned hint;          // a WhHint
    unsigned shift;         // shift held: the knobs' line shows the settings
    unsigned seq_off;       // the last shown word holds OP1F_SHOWN_OFF
    unsigned playing;       // the tick plays the piece
    unsigned unit;          // its unit
    unsigned bpm;           // with WH_HINT_TIDIED: the tempo the take was whistled at, 20..400
    unsigned mode;          // the listening mode: 0 any, 1 whistle (the tracker's WH_MODE_*); else any
    unsigned beat;          // armed and listening: the dots run on t_q, q since listening began
    unsigned cin;           // whistle 6: with WH_HINT_CIN, the count-in's beat shown, 4 down to 1
};

// The base's three paint calls less the canvas (build_r6e_card.h op1f_paint_box, _line, _text); the pack binds them.
struct WhPaint {
    void (*box)(int x, int y, int w, int h, unsigned colour);
    void (*line)(int x0, int y0, int x1, int y1, int width, unsigned colour);
    void (*text)(int x, int y, const char* text, unsigned colour, int scale);
};

// The piece's roll: x = 16 + (unit * K[bars - 1] >> 8), K = 3584 / bars rounded down.
static const unsigned short WH_K[32] = { 3584, 1792, 1194, 896, 716, 597, 512, 448, 398, 358, 325, 298, 275, 256,
    238, 224, 210, 199, 188, 179, 170, 162, 155, 149, 143, 137, 132, 128, 123, 119, 115, 112 };
static const char WH_LETTER[13] = "CCDDEFFGGAAB";      // a pitch class's letter; a sharp when bit pc of 0x54a
static const char WH_SCALE_NAME[WH_SCALES][9] = { "no scale", "major", "minor", "maj pent", "min pent", "blues", "auto" };
static const char WH_MODE_NAME[2][8] = { "any", "whistle" };   // the listening modes' words
static const char WH_HINT_TEXT[WH_HINT_COUNT][31] = { "", "stage off: see log", "no input: choose mic", "wait",
    "whistle a note to start", "64 notes: the take ended", "32 bars: the take ended", "tidied: you whistled at ",
    "no steady pulse: kept as heard", "count-in " };

// ---- text: numbers by taking 1000s, 100s and 10s away; each writer answers the end of what it wrote
static inline char* wh_put_s(char* b, const char* s) { while (*s) *b++ = *s++; return b; }
static inline char* wh_put_n(char* b, unsigned v) {     // 0..9999 (more is 9999)
    if (v > 9999u) v = 9999u;
    unsigned step = 1000u, lead = 0;
    for (int k = 0; k < 3; k++) {
        unsigned d = 0;
        while (v >= step) { v -= step; d++; }
        if (d != 0 || lead) { *b++ = (char)('0' + d); lead = 1; }
        step = step == 1000u ? 100u : step == 100u ? 10u : 1u;
    }
    *b++ = (char)('0' + v);
    return b;
}
static inline char* wh_put_name(char* b, unsigned p) {  // 60 is "C4"; 0..127, else "--"
    if (p > 127u) { *b++ = '-'; *b++ = '-'; return b; }
    unsigned pc = p, oct = 0;
    while (pc >= 12u) { pc -= 12u; oct++; }
    *b++ = WH_LETTER[pc];
    if ((0x54au >> pc) & 1u) *b++ = '#';
    if (oct == 0) { *b++ = '-'; *b++ = '1'; } else *b++ = (char)('0' + oct - 1);
    return b;
}
static inline char* wh_put_at(char* b, unsigned s) {    // bar.beat.thirty-second, each from 1
    b = wh_put_n(b, (s >> 5) + 1u); *b++ = '.';
    b = wh_put_n(b, ((s >> 3) & 3u) + 1u); *b++ = '.';
    return wh_put_n(b, (s & 7u) + 1u);
}
static inline char* wh_put_grid(char* b, unsigned quant) {   // the grid's name less "1/": 32 16 8 4
    return wh_put_n(b, 32u >> quant);
}
static inline char* wh_put_len(char* b, unsigned len, unsigned quant) {   // steps of the grid over its name
    b = wh_put_n(b, len >> quant); b = wh_put_s(b, "/");
    return wh_put_grid(b, quant);
}
static inline char* wh_put_root(char* b, unsigned root) {   // a root 0..11 as its name less the octave: "C#"
    return wh_put_name(b, (root < 12u ? root : 0u) + 12u) - 1;   // "C#0": the "0" cut off
}
static inline char* wh_put_scale(char* b, unsigned scale, unsigned root) {   // "maj pent"; the scale auto: "auto G"
    if (scale >= (unsigned)WH_SCALES) scale = 0;
    b = wh_put_s(b, WH_SCALE_NAME[scale]);
    if (scale == (unsigned)WH_SCALE_AUTO) { *b++ = ' '; b = wh_put_root(b, root); }
    return b;
}
static inline const char* wh_mode_name(unsigned mode) { return WH_MODE_NAME[mode == 1u ? 1u : 0u]; }
static inline void wh_txt_mode(char* b, unsigned mode) {   // the take's band: "mode whistle", at most 12
    b = wh_put_s(b, "mode "); b = wh_put_s(b, wh_mode_name(mode)); *b = 0;
}

// The texts, each into b (32 bytes), ended by 0; the host's fit test calls these for every value.
static inline void wh_txt_count(char* b, unsigned n, unsigned bars) {   // "64 notes  32 bars", at most 17
    b = wh_put_n(b, n); b = wh_put_s(b, n == 1u ? " note  " : " notes  ");
    b = wh_put_n(b, bars); b = wh_put_s(b, bars == 1u ? " bar" : " bars"); *b = 0;
}
static inline void wh_txt_name(char* b, unsigned p) { b = wh_put_name(b, p); *b = 0; }   // "A#5", at most 4
static inline void wh_txt_chosen(char* b, unsigned sel, unsigned n, unsigned p) {   // "5/12  G6", at most 10
    b = wh_put_n(b, sel + 1u); b = wh_put_s(b, "/"); b = wh_put_n(b, n); *b++ = ' '; *b++ = ' ';
    b = wh_put_name(b, p); *b = 0;
}
static inline void wh_txt_notice(char* b, unsigned hint, unsigned bpm) {   // at most 30; "" for another hint
    if (hint < WH_HINT_ENDED_64 || hint >= WH_HINT_CIN) { *b = 0; return; }
    b = wh_put_s(b, WH_HINT_TEXT[hint]);
    if (hint == WH_HINT_TIDIED) b = wh_put_n(b, bpm < 20u ? 20u : bpm > 400u ? 400u : bpm);
    *b = 0;
}
static inline void wh_txt_at(char* b, unsigned start, unsigned len, unsigned quant) {   // pulled; at most 22
    b = wh_put_s(b, "at "); b = wh_put_at(b, start); b = wh_put_s(b, "  len ");
    b = wh_put_len(b, len, quant); *b = 0;
}
// The piece as the paint read it, each volatile word once. A note in three bytes (the copy is 192 bytes, so that the
// paint stays under 512 bytes of stack): x0, x1 its x from 16 at its pulled start and at its pulled end cut at the
// loop's end (0..448), only their low 8 bits, and pk = its pulled pitch - 36 + 73 x (x0's 9th bit + x1's 9th bit),
// which says both, as x0 <= x1. Also the chosen note's pulled start, length and pitch; K and the loop's end's x.
struct WhSnap {
    unsigned char x0[WH_NOTES_MOST], x1[WH_NOTES_MOST], pk[WH_NOTES_MOST];
    unsigned short n, loop, quant, scale, root, sel, bars, k, xend, s, l, p, tidy;   // each under 4096
};
static inline void wh_snap(WhSnap* sn, const WhPiece* pc, unsigned sel) {
    unsigned n = pc->n, loop = pc->loop, quant = pc->quant, scale = pc->scale, root = pc->root, tidy = pc->tidy;
    if (n > 64u) n = 64u;
    loop &= ~31u;
    if (loop < 32u) loop = 32u;
    if (loop > 1024u) loop = 1024u;
    if (quant > 3u) quant = 1u;
    if (scale >= (unsigned)WH_SCALES) scale = 0;
    if (root > 11u) root = 0;
    if (sel >= n) sel = n != 0 ? n - 1u : 0u;
    unsigned bars = loop >> 5, k = WH_K[bars - 1u], end = (loop * k) >> 8;
    sn->n = (unsigned short)n; sn->loop = (unsigned short)loop; sn->quant = (unsigned short)quant;
    sn->scale = (unsigned short)scale; sn->root = (unsigned short)root; sn->sel = (unsigned short)sel;
    sn->bars = (unsigned short)bars; sn->k = (unsigned short)k; sn->xend = (unsigned short)(WH_ROLL_X0 + end);
    sn->s = 0; sn->l = 0; sn->p = 0; sn->tidy = tidy != 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned x = pc->notes[i];
        int q = (int)wh_pitch(x);
        q = q < WH_PITCH_LO ? WH_PITCH_LO : q > WH_PITCH_HI ? WH_PITCH_HI : q;
        unsigned p = (unsigned)wh_pull(q, wh_sharp(x), scale, root);
        unsigned s = wh_snap_start(x, quant, loop), l = wh_snap_len(x, quant);
        unsigned x0 = (s * k) >> 8, x1 = ((s + l) * k) >> 8;
        if (x1 > end) x1 = end;
        sn->x0[i] = (unsigned char)x0;
        sn->x1[i] = (unsigned char)x1;
        sn->pk[i] = (unsigned char)(p - WH_PITCH_LO + 73u * ((x0 >> 8) + (x1 >> 8)));
        if (i == sel) { sn->s = (unsigned short)s; sn->l = (unsigned short)l; sn->p = (unsigned short)p; }
    }
}
static inline int wh_snap_pitch(unsigned pk) {
    return (int)(pk >= 146u ? pk - 146u : pk >= 73u ? pk - 73u : pk) + WH_PITCH_LO;
}

// The knobs' line, field k (0 blue .. 3 red), at most 18 letters.
static inline void wh_txt_knob(char* b, unsigned k, unsigned shift, const WhSnap* sn) {
    if (shift) {
        if (k == 0) { b = wh_put_s(b, "grid 1/"); b = wh_put_grid(b, sn->quant); }
        else if (k == 1) b = wh_put_scale(b, sn->scale, sn->root);
        else if (k == 2) { b = wh_put_s(b, "root "); b = wh_put_root(b, sn->root); }
        else { b = wh_put_n(b, sn->bars); b = wh_put_s(b, sn->bars == 1u ? " bar" : " bars"); }
    } else {
        b = wh_put_s(b, k == 0 ? "note " : k == 1 ? "pitch " : k == 2 ? "start " : "len ");
        if (sn->n == 0) *b++ = '-';
        else if (k == 0) b = wh_put_n(b, sn->sel + 1u);
        else if (k == 1) b = wh_put_name(b, sn->p);
        else if (k == 2) b = wh_put_at(b, sn->s);
        else b = wh_put_len(b, sn->l, sn->quant);
    }
    *b = 0;
}
static inline int wh_text_w(const char* s, int scale) {   // the base's measure: (6 x letters - 1) x scale
    int n = 0;
    while (s[n]) n++;
    return n == 0 ? 0 : (6 * n - 1) * scale;
}

// ---- the roll's rows: lo..hi pitch; 4 pixels a semitone (box 4) for a span to 20, else 2 (box 3) and a pitch over
// lo + 42 kept at the top; the rows centred in y 100..188. rows = top | step << 8 | lo << 12 | hi << 20.
static inline unsigned wh_rows(int lo, int hi) {
    int step = 4, h = 4;
    if (hi - lo > 20) { step = 2; h = 3; if (hi > lo + 42) hi = lo + 42; }
    int top = WH_ROLL_Y0 + ((WH_ROLL_Y1 - WH_ROLL_Y0 + 1 - ((hi - lo) * step + h)) >> 1);
    return (unsigned)top | (unsigned)step << 8 | (unsigned)lo << 12 | (unsigned)hi << 20;
}
static inline void wh_note_box(const WhPaint* pt, unsigned rows, int x0, int x1, int xcut, int p, unsigned c) {
    int top = (int)(rows & 0xffu), step = (int)((rows >> 8) & 15u), lo = (int)((rows >> 12) & 0xffu);
    int hi = (int)(rows >> 20);
    if (p > hi) p = hi;
    if (p < lo) p = lo;
    if (x1 > xcut) x1 = xcut;
    int w = x1 - x0;
    if (w < 2) w = 2;
    pt->box(x0, top + (hi - p) * step, w, step == 4 ? 4 : 3, c);
}
// A line across the roll at x: a box 1 wide, the same pixels as a line of width 1 in one fill, not 89.
static inline void wh_time_line(const WhPaint* pt, int x, unsigned c) {
    pt->box(x, WH_ROLL_Y0, 1, WH_ROLL_Y1 - WH_ROLL_Y0 + 1, c);
}

// The piece: the others in the roll's colour, then the chosen note white, on top.
static inline void wh_roll_piece(const WhPaint* pt, const WhSnap* sn, unsigned playing, unsigned unit) {
    unsigned n = sn->n, k = sn->k;
    int xp = playing ? WH_ROLL_X0 + (int)(((unit < sn->loop ? unit : 0u) * k) >> 8) : -1;
    for (unsigned b = 0; b <= sn->bars; b++) {   // not under the play line
        int x = WH_ROLL_X0 + (int)(((b << 5) * k) >> 8);
        if (x != xp) wh_time_line(pt, x, WH_C_DARK2);
    }
    if (n != 0) {
        int lo = 127, hi = 0;
        for (unsigned i = 0; i < n; i++) {
            int p = wh_snap_pitch(sn->pk[i]);
            if (p < lo) lo = p;
            if (p > hi) hi = p;
        }
        unsigned rows = wh_rows(lo, hi);
        for (unsigned j = 0; j <= n; j++) {
            unsigned i = j < n ? j : sn->sel, pk = sn->pk[i];
            if (j == sn->sel) continue;
            int x0 = WH_ROLL_X0 + (int)sn->x0[i] + (pk >= 146u ? 256 : 0);
            int x1 = WH_ROLL_X0 + (int)sn->x1[i] + (pk >= 73u ? 256 : 0);
            wh_note_box(pt, rows, x0, x1, (int)sn->xend, wh_snap_pitch(pk), j < n ? (unsigned)WH_C_NOTE : (unsigned)WH_C_WHITE);
        }
    }
    if (playing) wh_time_line(pt, xp, WH_C_LIGHT);
}

// The take: a window of 4 bars (512 q, 7/8 pixel a q) turning every 4 bars; its notes as heard, at their q times.
// Note j of the take (j == tn: the open one, ending now): p << 20 | e << 10 | s, its start and end in the window
// (0..512 q) and its pitch, or 0 when it is not in the window.
static inline unsigned wh_take_note(const WhView* v, unsigned j, unsigned tn, unsigned base, unsigned t) {
    unsigned w = j < tn ? v->tk[j] : v->open, s = wh_start_q(w), e = s + wh_len_q(w);
    if (j == tn) e = t > s ? t : s + 1u;
    if (w == 0 || e <= base || s >= base + 512u) return 0;
    s = s < base ? 0u : s - base;
    e = e - base > 512u ? 512u : e - base;
    return wh_pitch(w) << 20 | e << 10 | s;
}
static inline int wh_win_x(unsigned q) { return WH_ROLL_X0 + (int)((q * 7u) >> 3); }
static inline void wh_roll_take(const WhPaint* pt, const WhView* v, unsigned running, unsigned t) {
    unsigned base = running ? (t >> 9) << 9 : 0u, tn = v->tk_n < 64u ? v->tk_n : 64u;
    if (!running) t = 0;
    int xt = running ? wh_win_x(t - base) : -1;
    for (unsigned b = 0; b <= 4u; b++)   // not under the time line
        if (WH_ROLL_X0 + (int)(b * 112u) != xt) wh_time_line(pt, WH_ROLL_X0 + (int)(b * 112u), WH_C_DARK2);
    int lo = 127, hi = 0;
    for (unsigned j = 0; j <= tn; j++) {
        int p = (int)(wh_take_note(v, j, tn, base, t) >> 20);
        if (p == 0) continue;
        if (p < lo) lo = p;
        if (p > hi) hi = p;
    }
    if (lo <= hi) {
        unsigned rows = wh_rows(lo, hi);
        for (unsigned j = 0; j <= tn; j++) {
            unsigned q = wh_take_note(v, j, tn, base, t);
            if ((q >> 20) == 0) continue;
            wh_note_box(pt, rows, wh_win_x(q & 0x3ffu), wh_win_x((q >> 10) & 0x3ffu), WH_ROLL_X1, (int)(q >> 20),
                        j < tn ? (unsigned)WH_C_NOTE : (unsigned)WH_C_WHITE);
        }
    }
    if (running) wh_time_line(pt, xt, WH_C_LIGHT);
}

// The take's band, y 30..92: the live note, the tuning line, the level bar, the hint, the four beat dots, the mode.
static inline void wh_band_take(const WhPaint* pt, const WhView* v, unsigned running, unsigned t, char* b) {
    unsigned note = v->live_note, now = note != 0 && v->sounding && !v->muted;
    if (note == 0) { b[0] = '-'; b[1] = '-'; b[2] = 0; } else wh_txt_name(b, note);
    pt->text(16, 36, b, note == 0 ? (unsigned)WH_C_DARK1 : now ? (unsigned)WH_C_WHITE : (unsigned)WH_C_GREY, 5);
    pt->box(WH_TUNE_X, 43, WH_TUNE_MID - WH_TUNE_X, 1, WH_C_DARK1);   // the tuning line, either side of the tick
    pt->box(WH_TUNE_MID + 1, 43, WH_TUNE_X + 180 - WH_TUNE_MID, 1, WH_C_DARK1);
    pt->box(WH_TUNE_MID, 37, 1, 13, WH_C_GREY);
    if (now) {
        int c = v->cents < -50 ? -50 : v->cents > 50 ? 50 : v->cents, m = (int)(((unsigned)(c < 0 ? -c : c) * 29u) >> 4);
        if (m > 89) m = 89;
        if (c < 0) m = -m;
        pt->box(WH_TUNE_MID + m - 1, 36, 3, 15, WH_C_WHITE);
    }
    unsigned lv = v->level, bits = 0;
    while (lv != 0) { lv >>= 1; bits++; }
    int wl = (int)((bits * 45u) >> 3);   // the bar, then the track to its right: no pixel twice
    if (wl != 0) pt->box(WH_TUNE_X, 55, wl, 4, v->muted ? (unsigned)WH_C_DARK1 : (unsigned)WH_C_GREY);
    pt->box(WH_TUNE_X + wl, 55, 181 - wl, 4, WH_C_DARK2);
    unsigned h = v->hint;
    if (h >= WH_HINT_STAGE_OFF && h <= WH_HINT_ARMED)
        pt->text(WH_TUNE_X, 68, WH_HINT_TEXT[h], h <= WH_HINT_NO_INPUT ? (unsigned)WH_C_RED : (unsigned)WH_C_LIGHT, 1);
    else if (h == WH_HINT_CIN) {   // whistle 6: "count-in 4" .. "count-in 1"
        char* e = wh_put_s(b, WH_HINT_TEXT[h]);
        e = wh_put_n(e, v->cin);
        *e = 0;
        pt->text(WH_TUNE_X, 68, b, WH_C_LIGHT, 1);
    }
    unsigned lit = running || v->beat ? (t >> 5) & 3u : 4u;   // t in q: a beat is 32 q; armed: from listening
    for (unsigned d = 0; d < 4u; d++) {   // a dot: 12 x 12, its corners cut by 2
        int x = WH_DOTS_X + (int)(d * 36u);
        unsigned c = d == lit ? (unsigned)WH_C_LIGHT : (unsigned)WH_C_DARK2;
        pt->box(x + 2, 37, 8, 12, c);
        pt->box(x, 39, 12, 8, c);
    }
    wh_txt_mode(b, v->mode);
    pt->text(WH_MODE_X, WH_MODE_Y, b, WH_C_GREY, 1);
}

// The band with no take, y 30..92: the chosen note, or the sequencer off, or no piece; a notice.
static inline void wh_band_piece(const WhPaint* pt, const WhView* v, const WhSnap* sn, char* b) {
    if (v->seq_off) pt->text(16, 44, "sequencer is off", WH_C_LIGHT, 2);
    else if (sn->n == 0) pt->text(16, 44, "no piece: T1 records", WH_C_LIGHT, 2);
    else {
        wh_txt_chosen(b, sn->sel, sn->n, sn->p);
        pt->text(16, 34, b, WH_C_WHITE, 3);
        wh_txt_at(b, sn->s, sn->l, sn->quant);
        pt->text(16, 66, b, WH_C_GREY, 2);
    }
    wh_txt_notice(b, v->hint, v->bpm);
    if (b[0]) pt->text(16, 86, b, WH_C_LIGHT, 1);
}

static const unsigned short WH_KNOB_C[2][4] = { { WH_C_BLUE, WH_C_BROWN, WH_C_LIGHT, WH_C_RED },
                                                 { WH_C_DBLUE, WH_C_UMBER, WH_C_DARK1, WH_C_DRED } };

// The whole page.
static inline void wh_page_paint(const WhView* v, const WhPaint* pt) {
    WhSnap sn;
    char b[32];
    wh_snap(&sn, v->piece, v->sel);
    unsigned take = v->take == 1u || v->take == 2u ? v->take : 0u, running = take == 2u, t = v->t_q & 0xffffu;

    // the ground: black around the roll, the roll's own ground in it (no pixel painted twice)
    pt->box(0, 0, WH_PAGE_W, WH_ROLL_Y0, WH_C_BG);
    pt->box(0, WH_ROLL_Y0, WH_ROLL_X0, WH_ROLL_Y1 - WH_ROLL_Y0 + 1, WH_C_BG);
    pt->box(WH_ROLL_X1 + 1, WH_ROLL_Y0, WH_PAGE_W - WH_ROLL_X1 - 1, WH_ROLL_Y1 - WH_ROLL_Y0 + 1, WH_C_BG);
    pt->box(0, WH_ROLL_Y1 + 1, WH_PAGE_W, WH_PAGE_H - WH_ROLL_Y1 - 1, WH_C_BG);
    pt->box(WH_ROLL_X0, WH_ROLL_Y0, WH_ROLL_X1 - WH_ROLL_X0 + 1, WH_ROLL_Y1 - WH_ROLL_Y0 + 1, WH_C_OFF);
    // the top row
    pt->text(16, 6, "whistle", WH_C_LIGHT, 2);
    if (take) {
        unsigned tb = running ? (t >> 7) + 1u : 1u, tn = (v->tk_n < 64u ? v->tk_n : 64u) + (v->open != 0);
        wh_txt_count(b, tn < 64u ? tn : 64u, tb < 32u ? tb : 32u);
    } else wh_txt_count(b, sn.n, sn.bars);
    pt->text(300, 10, b, WH_C_GREY, 1);
    if (take) pt->text(416, 6, "REC", WH_C_RED, 2);
    else if (v->playing) pt->text(416, 6, "PLAY", WH_C_WHITE, 2);
    // y 30..92
    if (take) wh_band_take(pt, v, running, t, b);
    else wh_band_piece(pt, v, &sn, b);
    // the roll
    if (take) wh_roll_take(pt, v, running, t);
    else wh_roll_piece(pt, &sn, v->playing, v->unit);
    // the knobs' line, y 192, and the T keys' words, y 208 (centred on x 60, 180, 300, 420)
    for (unsigned k = 0; k < 4u; k++) {
        wh_txt_knob(b, k, v->shift, &sn);
        pt->text(16 + (int)(k * 116u), 192, b, WH_KNOB_C[take != 0][k], 1);
    }
    const char* t1 = take ? "stop" : "rec";
    const char* t3 = v->shift ? "clear" : "del";
    unsigned c = take ? (unsigned)WH_C_DARK1 : (unsigned)WH_C_GREY;
    pt->text(60 - (wh_text_w(t1, 1) >> 1), 208, t1, take || !v->seq_off ? (unsigned)WH_C_GREY : (unsigned)WH_C_DARK1, 1);
    pt->text(180 - (wh_text_w("add", 1) >> 1), 208, "add", c, 1);
    pt->text(300 - (wh_text_w(t3, 1) >> 1), 208, t3, c, 1);
    const char* t4 = v->shift ? wh_mode_name(v->mode) : sn.tidy ? "tidy" : "raw";   // shift: the mode
    pt->text(420 - (wh_text_w(t4, 1) >> 1), 208, t4, c, 1);
}
