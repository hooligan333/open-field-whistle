// The editor part.
// whistle 3: the editor, the take's copy and the file's form (the listening mode is kept in the file, WHS4, and the
// take's copy may set the root found; whistle 5: the modes are any and whistle only).
// Portable and freestanding: no library, no / and no %, no float, no 64-bit, no static object, no recursion.
// Functions on a WhPiece (wh_piece.h: a note's start and length kept in q, quarter units; `loop` in units) and the
// frame's chosen note `sel`. Only the frame calls them.
//
// The includer may define, before the include:
//   WH_MASK(), WH_UNMASK()  the mask section (the pack: op1f_mask, op1f_unmask). Every change that writes more than
//                           one word of the piece (a note moved in the order, added, taken out, the clear, the take's
//                           copy, the file's read, the empty state) is made inside ONE section; a single word is
//                           written without it. Default: nothing.
//   WH_WROTE(piece)         called after each write of a piece word (the host test's reader). Default: nothing.
// Every write of a piece word goes through wh_put. Each volatile word is read once a call where once will do.
//
// Steps: `steps` is what wh_steps answers, more than 0 one way. A function given steps of 0 changes nothing.
// `sel` given out of 0..n-1 is taken as the last note (0 with no note). g = 1 << quant units, the grid's step.
#pragma once
#include "wh_piece.h"

#ifndef WH_MASK
#define WH_MASK()
#endif
#ifndef WH_UNMASK
#define WH_UNMASK()
#endif
#ifndef WH_WROTE
#define WH_WROTE(piece) ((void)(piece))
#endif

enum {
    WH_FILE_BYTES = 272,     // 'W' 'H' 'S' '4', n, quant, scale, root, loop (2 bytes, low first), tidy, mode, 4 zero
    WH_FILE_HEAD = 16,       // bytes, then the 64 note words, each low byte first
    WH_ADD_PITCH = 72,       // T2 with no piece: C5
    WH_LISTEN_MODES = 2,     // the listening modes: 0 any, 1 whistle, the tracker's WH_MODE_* values
                             // (core/wh_track.h; the pack holds them equal)
    WH_FILE_MODES = 3,       // the file's byte 11 under this is good: 0, 1, and 2 (whistle 3 and 4's voice, read as any)
    WH_ROOT_KEEP = 12        // wh_edit_take's root when the take found none: the piece's root stays
};

// wh_file_read's answers: 0 a good file, else the first rule broken, checked in this order.
enum {
    WH_FILE_GOOD = 0,
    WH_FILE_SIZE = 1,        // not 272 bytes
    WH_FILE_MAGIC = 2,       // not 'W' 'H' 'S' '4' (nor '3', nor '2')
    WH_FILE_N = 3,           // n over 64
    WH_FILE_QUANT = 4,       // quant over 3
    WH_FILE_SCALE = 5,       // scale not under WH_SCALES (0..6; 6 is auto)
    WH_FILE_ROOT = 6,        // root over 11
    WH_FILE_LOOP = 7,        // loop not a multiple of 32 in 32..1024
    WH_FILE_TIDY = 15,       // WHS4, WHS3: tidy not 0 or 1 (checked here, after loop)
    WH_FILE_MODE = 16,       // WHS4: the mode not under WH_LISTEN_MODES (checked here, after tidy)
    WH_FILE_PAD = 8,         // one of the zero bytes not 0 (WHS4: four; WHS3: five, the mode's byte too; WHS2: six)
    WH_FILE_BITS = 9,        // WHS2: a note among the first n with a bit of 29..31 set
    WH_FILE_PITCH = 10,      // a note among the first n: pitch out of 36..108
    WH_FILE_LEN = 11,        // WHS2: a length out of 1..1024 units (WHS4, WHS3: every length 1..4096 q is good)
    WH_FILE_START = 12,      // a start not under loop (WHS4, WHS3: under loop * 4 q)
    WH_FILE_ORDER = 13,      // a start under the note's before it
    WH_FILE_TAIL = 14        // a word from n on that is not 0
};

// Writes one word of the piece, then tells the hook.
static inline void wh_put(WhPiece *p, volatile unsigned *w, unsigned v) {
    *w = v;
    WH_WROTE(p);
}

// The turn-to-steps rule. `count` is the input's running count of a knob (1024 a step, signed turns added;
// pass it as unsigned), `*copy` the frame's copy of it. d = count - copy (modulo 2^32, so counts may wrap):
// answers d >> 10 for d >= 0 and -((-d) >> 10) below, and moves the copy on by that many steps of 1024 only, so a
// part of a step stays for the next frame.
static inline int wh_steps(unsigned count, unsigned *copy) {
    unsigned d = count - *copy;
    if (d < 0x80000000u) {
        unsigned s = d >> 10;
        *copy += s << 10;
        return (int)s;
    }
    unsigned s = (0u - d) >> 10;
    *copy -= s << 10;
    return -(int)s;
}

// steps held to -most..most (more steps than an end is away change nothing more).
static inline int wh_cap(int steps, int most) { return steps > most ? most : steps < -most ? -most : steps; }

// v moved by steps, stopping at 0 and hi.
static inline unsigned wh_step_in(unsigned v, int steps, unsigned hi) {
    int x = (int)v + wh_cap(steps, 4096);
    return x < 0 ? 0u : (unsigned)x > hi ? hi : (unsigned)x;
}

// sel brought into 0..n-1; 0 when n is 0.
static inline unsigned wh_sel_in(unsigned sel, unsigned n) { return n == 0 ? 0u : sel >= n ? n - 1 : sel; }

// The empty state: every word 0, n 0, loop 32, quant 1, scale 0, root 0, tidy 1. One mask section. The frame sets
// sel to 0. For the start with no file and for a file refused.
static inline void wh_edit_empty(WhPiece *p) {
    WH_MASK();   // m-empty
    for (unsigned k = 0; k < WH_NOTES_MOST; k++) wh_put(p, &p->notes[k], 0);
    wh_put(p, &p->n, 0);
    wh_put(p, &p->loop, WH_BAR);
    wh_put(p, &p->quant, 1);
    wh_put(p, &p->scale, 0);
    wh_put(p, &p->root, 0);
    wh_put(p, &p->tidy, 1);
    WH_UNMASK();
}

// Blue: sel moved by steps, stopping at 0 and n-1. Answers the new sel (0 with no note). Writes nothing.
static inline unsigned wh_edit_select(const WhPiece *p, unsigned sel, int steps) {
    unsigned n = p->n;
    if (n == 0) return 0;
    return wh_step_in(wh_sel_in(sel, n), steps, n - 1);
}

// Second: the chosen note's pitch moved by steps. No scale: a semitone a step. A scale: from wh_pull_note (its
// pitch pulled, `sharp` deciding a tie) to the next note of the scale up or down, a step at a time; a step that
// would leave 36..108 is not made, nor any after it. Stores the new pitch with `sharp` cleared (one word). Answers
// the new pulled pitch (the frame's `aud`), or 0 when nothing changed (no note, steps 0, the first step not made).
static inline unsigned wh_edit_pitch(WhPiece *p, unsigned sel, int steps) {
    unsigned n = p->n;
    if (n == 0 || steps == 0) return 0;
    sel = wh_sel_in(sel, n);
    unsigned w = p->notes[sel], scale = p->scale, root = p->root;
    int q = wh_pull_note(w, scale, root), dir = steps > 0 ? 1 : -1, k = wh_cap(steps, 80), moved = 0;
    if (k < 0) k = -k;
    for (; k > 0; k--) {
        int t = q + dir;
        while (t >= WH_PITCH_LO && t <= WH_PITCH_HI && !wh_in_scale(t, scale, root)) t += dir;
        if (t < WH_PITCH_LO || t > WH_PITCH_HI) break;
        q = t;
        moved = 1;
    }
    if (!moved) return 0;
    wh_put(p, &p->notes[sel], (w & 0x00ffffffu) | ((unsigned)q << 24));   // sharp cleared
    return (unsigned)q;
}

// The note at i, whose word becomes w, put in its place in the order of start_q (behind the notes with an equal
// start). When it stays at i the one word is written; else the notes between are moved inside one mask section.
// Answers its index.
static inline unsigned wh_place(WhPiece *p, unsigned i, unsigned n, unsigned w) {
    unsigned s = wh_start_q(w);
    if (i + 1 < n) {
        unsigned x = p->notes[i + 1];
        if (wh_start_q(x) <= s) {                     // later: behind every note with a start up to s
            WH_MASK();   // m-right
            wh_put(p, &p->notes[i], x);
            i++;
            while (i + 1 < n) {
                x = p->notes[i + 1];
                if (wh_start_q(x) > s) break;
                wh_put(p, &p->notes[i], x);
                i++;
            }
            wh_put(p, &p->notes[i], w);
            WH_UNMASK();
            return i;
        }
    }
    if (i > 0) {
        unsigned x = p->notes[i - 1];
        if (wh_start_q(x) > s) {                      // earlier: behind the last note with a start up to s
            WH_MASK();   // m-left
            wh_put(p, &p->notes[i], x);
            i--;
            while (i > 0) {
                x = p->notes[i - 1];
                if (wh_start_q(x) <= s) break;
                wh_put(p, &p->notes[i], x);
                i--;
            }
            wh_put(p, &p->notes[i], w);
            WH_UNMASK();
            return i;
        }
    }
    wh_put(p, &p->notes[i], w);
    return i;
}

// Third (grey): the chosen note's start: s = wh_snap_start plus or minus steps grid steps g, kept in 0..loop - g
// units; the start becomes s * 4 q and the length the pulled length (wh_snap_len) * 4 q, so what is heard keeps its
// length. Then the note is moved to its place in the order (behind equal starts). Nothing changes when s is the
// pulled start (nothing heard would move). Answers the new sel: the moved note's index (sel follows it).
static inline unsigned wh_edit_start(WhPiece *p, unsigned sel, int steps) {
    unsigned n = p->n;
    if (n == 0) return 0;
    sel = wh_sel_in(sel, n);
    if (steps == 0) return sel;
    unsigned quant = p->quant, loop = p->loop, w = p->notes[sel];
    int hi = (int)loop - (1 << quant), snap = (int)wh_snap_start(w, quant, loop);
    int s = snap + wh_cap(steps, WH_UNITS_MOST) * (1 << quant);
    s = s < 0 ? 0 : s > hi ? hi : s;
    if (s == snap) return sel;
    unsigned len = wh_snap_len(w, quant);             // g..1024 units
    return wh_place(p, sel, n, wh_note((unsigned)s << 2, len << 2, wh_pitch(w), wh_sharp(w)));
}

// Red: the chosen note's length: l = wh_snap_len plus or minus steps grid steps g, kept in g..loop units. A step up
// never makes the pulled length shorter, a step down never longer (a length over loop, left by a smaller loop, is
// not cut by a step up); a result equal to the pulled length changes nothing. The END is set: the length in q
// becomes (the pulled start + l) * 4 less the kept start (4096 at most: only at l = 1024, whose pulled end is the
// same). The start stays as kept. One word. Answers 1 when changed.
static inline int wh_edit_len(WhPiece *p, unsigned sel, int steps) {
    unsigned n = p->n;
    if (n == 0 || steps == 0) return 0;
    sel = wh_sel_in(sel, n);
    unsigned quant = p->quant, loop = p->loop, w = p->notes[sel];
    int g = 1 << quant, l0 = (int)wh_snap_len(w, quant);
    int l = l0 + wh_cap(steps, WH_UNITS_MOST) * g;
    l = l < g ? g : l > (int)loop ? (int)loop : l;
    if (steps > 0 ? l <= l0 : l >= l0) return 0;
    unsigned st = wh_start_q(w);
    unsigned len = ((wh_snap_q(st, quant) + (unsigned)l) << 2) - st;   // the end: the pulled start + l
    if (len > WH_Q_MOST) len = WH_Q_MOST;
    wh_put(p, &p->notes[sel], wh_note(st, len, wh_pitch(w), wh_sharp(w)));
    return 1;
}

// Red with shift: loop plus or minus steps bars of 32 units, kept from the bar that holds the last note's start
// (((start_q >> 7) + 1) << 5; 32 with no note) up to 1024. One word. Answers 1 when changed.
static inline int wh_edit_bars(WhPiece *p, int steps) {
    unsigned n = p->n, loop = p->loop;
    int lo = n == 0 ? WH_BAR : (int)(((wh_start_q(p->notes[n - 1]) >> 7) + 1) << 5);
    int v = (int)loop + wh_cap(steps, WH_BAR) * WH_BAR;
    v = v < lo ? lo : v > WH_UNITS_MOST ? WH_UNITS_MOST : v;
    if (steps == 0 || (unsigned)v == loop) return 0;
    wh_put(p, &p->loop, (unsigned)v);
    return 1;
}

// A setting moved by steps, stopping at 0 and hi. One word. Answers 1 when changed.
static inline int wh_edit_setting(WhPiece *p, volatile unsigned *word, int steps, unsigned hi) {
    unsigned v = *word, x = wh_step_in(v, steps, hi);
    if (x == v) return 0;
    wh_put(p, word, x);
    return 1;
}
// Blue, second and third with shift: the grid 0..3, the scale 0..WH_SCALES - 1 (0..6, 6 auto), the root 0..11. Each
// answers 1 when changed.
static inline int wh_edit_quant(WhPiece *p, int steps) { return wh_edit_setting(p, &p->quant, steps, WH_QUANT_MOST); }
static inline int wh_edit_scale(WhPiece *p, int steps) { return wh_edit_setting(p, &p->scale, steps, WH_SCALES - 1); }
static inline int wh_edit_root(WhPiece *p, int steps) { return wh_edit_setting(p, &p->root, steps, 11); }

// T4: `tidy` switched (0 to 1, anything else to 0). One word. Answers the new value.
static inline unsigned wh_edit_tidy(WhPiece *p) {
    unsigned v = p->tidy == 0 ? 1u : 0u;
    wh_put(p, &p->tidy, v);
    return v;
}

// Shift + T4: the listening mode stepped once a press, any, whistle, any ...: `mode` moved on by
// `presses` (a count of presses, any value: an odd count toggles). A mode out of 0..1 is taken
// as any. Not a piece word: the frame keeps it, writes it to the file (wh_file_make) and hands it to the stage at
// each arming. Answers the new mode.
static inline unsigned wh_edit_mode(unsigned mode, unsigned presses) {
    unsigned m = mode < WH_LISTEN_MODES ? mode : 0u;
    if (presses & 1u) m = m ^ 1u;
    return m;
}

// T2, add: when n < 64, a copy of the chosen note right after it: s = wh_snap_start + wh_snap_len (its pulled end
// as heard), and loop - g when that is loop or more; nothing when s is the chosen note's own pulled start. The copy
// has the pulled length * 4 q, the pitch wh_pull_note, `sharp` as the chosen note's, the start s * 4 q; it is put
// in its place in the order (behind equal starts) and chosen. With no piece: 72 at 0 with length g, sharp 0. The
// note and n in one mask section. Answers the new sel (the old sel when nothing was added; a change shows in n).
static inline unsigned wh_edit_add(WhPiece *p, unsigned sel) {
    unsigned n = p->n;
    sel = wh_sel_in(sel, n);
    if (n >= WH_NOTES_MOST) return sel;
    unsigned quant = p->quant, g = 1u << quant, w;
    if (n == 0) {
        w = wh_note(0, g << 2, WH_ADD_PITCH, 0);
    } else {
        unsigned c = p->notes[sel], loop = p->loop;
        unsigned own = wh_snap_start(c, quant, loop), len = wh_snap_len(c, quant);
        unsigned s = own + len;
        if (s >= loop) s = loop - g;
        if (s == own) return sel;
        w = wh_note(s << 2, len << 2, (unsigned)wh_pull_note(c, p->scale, p->root), wh_sharp(c));
    }
    unsigned s = wh_start_q(w), k = n;
    WH_MASK();   // m-add
    while (k > 0) {
        unsigned x = p->notes[k - 1];
        if (wh_start_q(x) <= s) break;                // behind the notes with an equal start
        wh_put(p, &p->notes[k], x);
        k--;
    }
    wh_put(p, &p->notes[k], w);
    wh_put(p, &p->n, n + 1);
    WH_UNMASK();
    return k;
}

// T3, delete: the chosen note taken out, the notes after it moved down, the freed word set to 0, n less one: one
// mask section. Answers the new sel: the same, or the last note when it was the last; 0 when none is left.
static inline unsigned wh_edit_delete(WhPiece *p, unsigned sel) {
    unsigned n = p->n;
    if (n == 0) return 0;
    sel = wh_sel_in(sel, n);
    WH_MASK();   // m-delete
    for (unsigned k = sel; k + 1 < n; k++) wh_put(p, &p->notes[k], p->notes[k + 1]);
    wh_put(p, &p->notes[n - 1], 0);
    wh_put(p, &p->n, n - 1);
    WH_UNMASK();
    return sel + 1 < n ? sel : sel == 0 ? 0 : sel - 1;
}

// Shift + T3, clear: every word 0, n 0, loop 32, in one mask section; the grid, scale, root and tidy stay. Answers
// the new sel, 0.
static inline unsigned wh_edit_clear(WhPiece *p) {
    WH_MASK();   // m-clear
    for (unsigned k = 0; k < WH_NOTES_MOST; k++) wh_put(p, &p->notes[k], 0);
    wh_put(p, &p->n, 0);
    wh_put(p, &p->loop, WH_BAR);
    WH_UNMASK();
    return 0;
}

// The take's copy (the tidying's step 4): words[0..n-1], ready note words made by the take, and `loop` in units, become
// the piece: in one mask section the notes copied, the words behind them 0, loop, n, and with `root` 0..11 (the
// root the take's tidying found with the scale auto) the root; `root` WH_ROOT_KEEP (12) or more leaves the root as
// it is. Answers 1 when copied (the frame then sets sel to 0 and marks the data changed); 0, the piece untouched (the
// root too), when it is not a good piece: n not 1..64, loop not a multiple of 32 in 32..1024, a pitch out of
// 36..108, a start not under loop * 4 q, a start under the one before. Every length 1..4096 q and either `sharp` is
// good.
static inline int wh_edit_take(WhPiece *p, const unsigned *words, unsigned n, unsigned loop, unsigned root) {
    if (n == 0 || n > WH_NOTES_MOST) return 0;
    if (loop < WH_BAR || loop > WH_UNITS_MOST || (loop & 31u) != 0) return 0;   // the take's loop
    unsigned last = 0, top = loop << 2;
    for (unsigned k = 0; k < n; k++) {
        unsigned w = words[k], s = wh_start_q(w), pi = wh_pitch(w);
        if (pi < WH_PITCH_LO || pi > WH_PITCH_HI || s >= top || s < last) return 0;
        last = s;
    }
    WH_MASK();   // m-take
    for (unsigned k = 0; k < WH_NOTES_MOST; k++) wh_put(p, &p->notes[k], k < n ? words[k] : 0u);
    wh_put(p, &p->loop, loop);
    wh_put(p, &p->n, n);
    if (root < WH_ROOT_KEEP) wh_put(p, &p->root, root);
    WH_UNMASK();
    return 1;
}

// A word of the file, low byte first.
static inline unsigned wh_file_word(const unsigned char *b) {
    return (unsigned)b[0] | ((unsigned)b[1] << 8) | ((unsigned)b[2] << 16) | ((unsigned)b[3] << 24);
}
static inline void wh_file_put(unsigned char *b, unsigned w) {
    b[0] = (unsigned char)(w & 0xffu);
    b[1] = (unsigned char)((w >> 8) & 0xffu);
    b[2] = (unsigned char)((w >> 16) & 0xffu);
    b[3] = (unsigned char)(w >> 24);
}

// The file's 272 bytes made from the piece and the listening mode (byte 11; a mode out of 0..2 is written as any):
// WHS4 always. Words from n on are written 0. Reads each word once. What it makes from a piece the editor made passes
// wh_file_read.
static inline void wh_file_make(const WhPiece *p, unsigned mode, unsigned char out[WH_FILE_BYTES]) {
    unsigned n = p->n, loop = p->loop;
    out[0] = 'W'; out[1] = 'H'; out[2] = 'S'; out[3] = '4';
    out[4] = (unsigned char)(n & 0xffu);
    out[5] = (unsigned char)(p->quant & 0xffu);
    out[6] = (unsigned char)(p->scale & 0xffu);
    out[7] = (unsigned char)(p->root & 0xffu);
    out[8] = (unsigned char)(loop & 0xffu);
    out[9] = (unsigned char)((loop >> 8) & 0xffu);
    out[10] = (unsigned char)(p->tidy & 0xffu);
    out[11] = (unsigned char)(mode < WH_LISTEN_MODES ? mode : 0u);
    for (unsigned k = 12; k < WH_FILE_HEAD; k++) out[k] = 0;
    for (unsigned k = 0; k < WH_NOTES_MOST; k++) wh_file_put(out + WH_FILE_HEAD + (k << 2), k < n ? p->notes[k] : 0u);
}

// A WHS2 word (whistle 1: start bits 0..10 and length bits 11..21 in units, pitch bits 22..28) checked against loop
// and the start before it (*last, moved on): 0 or the rule broken.
static inline int wh_file_check2(unsigned w, unsigned loop, unsigned *last) {
    unsigned s = w & 0x7ffu, l = (w >> 11) & 0x7ffu, pi = (w >> 22) & 0x7fu;
    if ((w >> 29) != 0) return WH_FILE_BITS;
    if (pi < WH_PITCH_LO || pi > WH_PITCH_HI) return WH_FILE_PITCH;
    if (l == 0 || l > WH_UNITS_MOST) return WH_FILE_LEN;
    if (s >= loop) return WH_FILE_START;
    if (s < *last) return WH_FILE_ORDER;   // whs2-order
    *last = s;
    return 0;
}
// A WHS4 or WHS3 word checked the same way (start under loop * 4 q, the order by start_q; every length is good).
static inline int wh_file_check3(unsigned w, unsigned loop, unsigned *last) {
    unsigned s = wh_start_q(w), pi = wh_pitch(w);
    if (pi < WH_PITCH_LO || pi > WH_PITCH_HI) return WH_FILE_PITCH;
    if (s >= (loop << 2)) return WH_FILE_START;
    if (s < *last) return WH_FILE_ORDER;   // whs3-order
    *last = s;
    return 0;
}
// A file's word as the piece keeps it: a WHS2 note's start and length times 4, sharp 0; a WHS4 or WHS3 word as it is.
static inline unsigned wh_file_note(unsigned w, unsigned whs2) {
    if (!whs2 || w == 0) return w;
    return wh_note((w & 0x7ffu) << 2, ((w >> 11) & 0x7ffu) << 2, (w >> 22) & 0x7fu, 0);
}

// The file read: `bytes` bytes at `in`, WHS4, or WHS3 (whistle 2's: no mode, mode any) or WHS2 (whistle 1's form,
// converted: starts and lengths times 4, sharp 0, tidy 1, mode any). Every rule is checked before the piece is touched.
// A good file becomes the piece in one mask section, its listening mode is written to *mode (the frame's own word,
// after the section) and it answers 0 (the frame sets sel to 0); a file refused answers the code of the first rule
// broken (WH_FILE_*) and leaves the piece and *mode untouched (the frame then calls wh_edit_empty, mode any).
// broken (WH_FILE_*) and leaves the piece and *mode untouched (the frame then calls wh_edit_empty, mode any).
static inline int wh_file_read(WhPiece *p, const unsigned char *in, unsigned bytes, unsigned *mode) {
    if (bytes != WH_FILE_BYTES) return WH_FILE_SIZE;
    if (in[0] != 'W' || in[1] != 'H' || in[2] != 'S' || (in[3] != '4' && in[3] != '3' && in[3] != '2')) return WH_FILE_MAGIC;
    unsigned whs2 = in[3] == '2' ? 1u : 0u, whs4 = in[3] == '4' ? 1u : 0u;
    unsigned n = in[4], quant = in[5], scale = in[6], root = in[7], loop = (unsigned)in[8] | ((unsigned)in[9] << 8);
    if (n > WH_NOTES_MOST) return WH_FILE_N;
    if (quant > WH_QUANT_MOST) return WH_FILE_QUANT;
    if (scale >= WH_SCALES) return WH_FILE_SCALE;
    if (root > 11) return WH_FILE_ROOT;
    if (loop < WH_BAR || loop > WH_UNITS_MOST || (loop & 31u) != 0) return WH_FILE_LOOP;
    unsigned tidy = whs2 ? 1u : in[10];
    if (tidy > 1) return WH_FILE_TIDY;
    unsigned md = whs4 ? in[11] : 0u;
    if (md >= WH_FILE_MODES) return WH_FILE_MODE;
    for (unsigned k = whs2 ? 10u : whs4 ? 12u : 11u; k < WH_FILE_HEAD; k++) if (in[k] != 0) return WH_FILE_PAD;
    unsigned last = 0;
    for (unsigned k = 0; k < WH_NOTES_MOST; k++) {
        unsigned w = wh_file_word(in + WH_FILE_HEAD + (k << 2));
        if (k >= n) {
            if (w != 0) return WH_FILE_TAIL;
            continue;
        }
        int bad = whs2 ? wh_file_check2(w, loop, &last) : wh_file_check3(w, loop, &last);
        if (bad) return bad;
    }
    WH_MASK();   // m-read
    for (unsigned k = 0; k < WH_NOTES_MOST; k++)
        wh_put(p, &p->notes[k], wh_file_note(wh_file_word(in + WH_FILE_HEAD + (k << 2)), whs2));
    wh_put(p, &p->n, n);
    wh_put(p, &p->loop, loop);
    wh_put(p, &p->quant, quant);
    wh_put(p, &p->scale, scale);
    wh_put(p, &p->root, root);
    wh_put(p, &p->tidy, tidy);
    WH_UNMASK();
    *mode = md < WH_LISTEN_MODES ? md : 0u;   // 2, whistle 3 and 4's voice: any
    return WH_FILE_GOOD;
}
