// whistle 2: the player, the logic of the sequencer's tick (from the epoch line to the end, on the
// note words and pulls; without the drop line: the pack ends the dropped keys' notes before it calls the tick).
// Portable and freestanding: no library, no / and no %, no float, no 64-bit, no static constructor, no recursion.
// It calls the base only through the three pointers of WhCalls.
#pragma once
#include "wh_piece.h"

// The host's hook at every point between two calls of a tick (and after its first read of the epoch, and at its
// end), where a STOP from another thread may come in. Nothing on the unit.
#ifndef WH_PLAY_BETWEEN
#define WH_PLAY_BETWEEN(at) ((void)0)
#endif
enum { WH_AT_EPOCH = 0, WH_AT_OFF = 1, WH_AT_ON = 2, WH_AT_AFTER_ON = 3, WH_AT_END = 4 };   // the hook's `at`

enum {
    WH_VOICES = 4,              // the tick's voices: at most four notes of its own sound at once
    WH_STARTS_MOST = 4,         // at most four starts a unit: the first four in the piece's order
    WH_OUT_LO = 24,             // a sounded note is moved by octaves into 24..108
    WH_OUT_HI = 108,
    WH_EDITOR_PULSES = 24,      // the editor's note: 24 pulses at velocity 100
    WH_EDITOR_VELOCITY = 100
};

// The pack's note calls and its single-word read of the shared epoch. `on` is op1f_note_on(card, note, velocity, 0)
// and answers what it answers (1 taken, 0 refused); `off` is op1f_note_off(card, note, 0), its answer dropped;
// `epoch` reads the word `run(STOP)` moves. None is called inside op1f_mask.
struct WhCalls {
    int (*on)(unsigned note, unsigned velocity);
    void (*off)(unsigned note);
    unsigned (*epoch)(void);
};

// A voice: the note it sounds and the pulses it still sounds. left 0: the voice is free (its note means nothing).
struct WhVoice { unsigned note; unsigned left; };

// The tick's own words. Only wh_play_tick writes them (wh_play_reset before the first tick). The frame reads
// `playing` and `unit` (single words, so volatile); `unit` is the unit the next pulse belongs to, under `loop`.
struct WhPlay {
    WhVoice v[WH_VOICES];
    unsigned sub;               // the pulse in the unit, 0..11
    unsigned gen_seen;          // the generation of `top` being played
    unsigned epoch_seen;        // the epoch the voices belong to
    unsigned aud_seen;          // the editor's word as the tick last took it
    unsigned start[WH_STARTS_MOST];   // scratch of one tick: this unit's starts (kept here, not on the stack)
    volatile unsigned playing;  // 1 while the piece plays for a held key
    volatile unsigned unit;     // 0..loop-1 while playing
};

// Contract: every word 0: no voice, not playing, epoch 0 and editor word 0 taken as seen. So the pack's `epoch` and
// `aud` start at 0 too (else the first tick forgets nothing that matters, but may sound the editor's note once).
static inline void wh_play_reset(WhPlay *p) {
    for (unsigned i = 0; i < (unsigned)WH_VOICES; i++) { p->v[i].note = 0; p->v[i].left = 0; }
    for (unsigned i = 0; i < (unsigned)WH_STARTS_MOST; i++) p->start[i] = 0;
    p->sub = 0; p->gen_seen = 0; p->epoch_seen = 0; p->aud_seen = 0;
    p->playing = 0; p->unit = 0;
}

// One note off, with the hook before it.
static inline void wh_play_off_(const WhCalls *c, unsigned note) {
    WH_PLAY_BETWEEN(WH_AT_OFF);
    c->off(note);
}

// Every voice with a note ended and freed (the voice freed before its call).
static inline void wh_play_end_all_(WhPlay *p, const WhCalls *c) {
    for (unsigned i = 0; i < (unsigned)WH_VOICES; i++) {
        if (p->v[i].left == 0) continue;
        p->v[i].left = 0;
        wh_play_off_(c, p->v[i].note);
    }
}

// One pulse of every voice with a note: at 0 its note is ended and the voice is free.
static inline void wh_play_age_(WhPlay *p, const WhCalls *c) {
    for (unsigned i = 0; i < (unsigned)WH_VOICES; i++) {
        if (p->v[i].left == 0) continue;
        p->v[i].left -= 1;
        if (p->v[i].left == 0) wh_play_off_(c, p->v[i].note);
    }
}

// "p moved by octaves into 24..108". Every caller's q is in -200..300, so a few rounds at most.
static inline unsigned wh_play_fold_(int q) {
    while (q < WH_OUT_LO) q += 12;
    while (q > WH_OUT_HI) q -= 12;
    return (unsigned)q;
}

// sound(note, pulses, velocity), the note already moved into 24..108. A voice that holds the note is ended and freed first (the base refuses a number that sounds); then a free voice,
// the lowest; else the one with the least left (the lowest of equals) is ended and freed. A refused on leaves that
// voice free and makes no off. After an accepted on the epoch is read again: when it moved, a STOP came inside this
// tick and the base ended (or will end) the pack's notes: the note is ended at once (the base may refuse that end),
// nothing is kept, and the answer is 1 ("stopped": the tick returns). Else the voice keeps the note; answer 0.
static inline int wh_play_sound_(WhPlay *p, const WhCalls *c, unsigned note, unsigned pulses, unsigned velocity) {
    unsigned i;
    for (i = 0; i < (unsigned)WH_VOICES; i++)
        if (p->v[i].left != 0 && p->v[i].note == note) { p->v[i].left = 0; wh_play_off_(c, note); }
    WhVoice *v = 0;
    for (i = 0; i < (unsigned)WH_VOICES && v == 0; i++)
        if (p->v[i].left == 0) v = &p->v[i];
    if (v == 0) {
        v = &p->v[0];
        for (i = 1; i < (unsigned)WH_VOICES; i++)
            if (p->v[i].left < v->left) v = &p->v[i];
        v->left = 0;
        wh_play_off_(c, v->note);                                      // the stolen voice's note ended
    }
    WH_PLAY_BETWEEN(WH_AT_ON);
    if (c->on(note, velocity) == 0) return 0;                          // refused: the voice stays free
    WH_PLAY_BETWEEN(WH_AT_AFTER_ON);
    if (c->epoch() != p->epoch_seen) { wh_play_off_(c, note); return 1; }   // a STOP came inside this tick
    v->note = note;
    v->left = pulses;
    return 0;
}

// One pulse of the sequencer (96 a quarter note), from the pack's tick after its drop line. Contract:
// - top: generation << 16 | velocity << 8 | note of the newest held key, 0 for none; listen: the take's word (not 0:
//   listening); aud: the editor's word, count << 8 | pitch (36..108); jumped: the tick's `now->jumped`.
// - Each word of the piece is read once a tick: n before the first note call; loop, quant, scale, root and the
//   notes after the ends and before the starts (no call between those reads). The frame may change any single word
//   between two ticks. Words out of range are held in bounds where an array or a shift needs it (n at most 64,
//   quant at most 3, a scale over 5 taken as 0); a word whose pitch is under 36 (a word of 0) is passed over.
// - The epoch is read first and again after every accepted note on. Every note the tick began sounds in a voice with
//   its own count until the tick ends it, or until a STOP (the epoch moved), after which the voices are forgotten.
// - In one tick, the ends of notes whose time is up come before any start, and a start's own ends (the same note,
//   a stolen voice) come right before its on. At most 4 ends, then 4 starts of 2 calls each, and one end after a
//   STOP: 13 calls a tick.
// - `unit` and `sub` move on before the starts are sounded, so a STOP inside the tick leaves them moved on (nothing
//   reads them before the restart that a STOP forces).
// - Not inside op1f_mask; calls nothing but the three pointers.
static inline void wh_play_tick(WhPlay *p, const WhPiece *piece, const WhCalls *c, unsigned top, unsigned listen,
                                unsigned aud, unsigned jumped) {
    unsigned e = c->epoch();
    WH_PLAY_BETWEEN(WH_AT_EPOCH);
    if (e != p->epoch_seen) {                                          // a STOP came: the base ended the notes
        for (unsigned i = 0; i < (unsigned)WH_VOICES; i++) p->v[i].left = 0;
        p->playing = 0;
        p->epoch_seen = e;
        p->aud_seen = aud;                                             // an edit while off sounds nothing
    }
    unsigned n = piece->n;
    if (n > (unsigned)WH_NOTES_MOST) n = WH_NOTES_MOST;
    unsigned editor = 0;                                               // the editor's note to sound, 0 for none
    if (aud != p->aud_seen && listen == 0) editor = wh_play_fold_((int)(aud & 0xffu));
    p->aud_seen = aud;                                                 // taken every pulse
    unsigned want = top != 0 && n != 0 && listen == 0;                 // 0 silent, 1 playing on, 2 from the start
    if (want && (!p->playing || (top >> 16) != p->gen_seen || jumped != 0)) want = 2;   // a fresh press, or a jump
    wh_play_age_(p, c);                                                // ends come before starts
    if (want == 0) {
        if (p->playing) { wh_play_end_all_(p, c); p->playing = 0; }
        if (editor) (void)wh_play_sound_(p, c, editor, WH_EDITOR_PULSES, WH_EDITOR_VELOCITY);
        WH_PLAY_BETWEEN(WH_AT_END);
        return;
    }
    if (want == 2) {
        wh_play_end_all_(p, c);
        p->playing = 1; p->unit = 0; p->sub = 0; p->gen_seen = top >> 16;
    }
    unsigned loop = piece->loop, unit = p->unit, sub = p->sub;
    // This unit's starts are found first, with no call between the reads, and sounded last, so few words stay live
    // across the calls. start[]: first each len << 8 | sharp << 7 | pitch (len: the pulled length in units, 1..2048),
    // then each pulses << 8 | note.
    unsigned *start = p->start, begun = 0;
    if (sub == 0) {
        unsigned quant = piece->quant;
        if (quant > (unsigned)WH_QUANT_MOST) quant = WH_QUANT_MOST;
        if (unit >= loop) unit = 0;                                    // the loop was made shorter
        unsigned w0 = piece->notes[0];
        for (unsigned i = 0; i < n && begun < (unsigned)WH_STARTS_MOST; i++) {
            unsigned w = i == 0 ? w0 : piece->notes[i];
            if (wh_pitch(w) < (unsigned)WH_PITCH_LO) continue;         // a word of 0: a delete or clear came between
            if (wh_snap_start(w, quant, loop) == unit)
                start[begun++] = wh_snap_len(w, quant) << 8 | (w >> 24);  // the end pulled, not the length by itself
        }
        unsigned scale = piece->scale, root = piece->root;
        if (scale >= (unsigned)WH_SCALES) scale = 0;
        int shift = (int)(top & 0xffu) - wh_pull_note(w0, scale, root);   // the first note sounds as the key
        for (unsigned k = 0; k < begun; k++) {
            unsigned x = start[k], len = x >> 8;                        // 1..2048 units: 12..24,576 pulses
            int q = wh_pull((int)(x & 0x7fu), (x >> 7) & 1u, scale, root) + shift;
            start[k] = ((len << 3) + (len << 2)) << 8 | wh_play_fold_(q);
        }
    }
    sub += 1;
    if (sub >= (unsigned)WH_PULSES_A_UNIT) {
        sub = 0;
        unit += 1;
        if (unit >= loop) unit = 0;                                    // so the frame never sees unit == loop
    }
    p->unit = unit;
    p->sub = sub;
    unsigned velocity = (top >> 8) & 0xffu;
    for (unsigned k = 0; k < begun; k++)
        if (wh_play_sound_(p, c, start[k] & 0xffu, start[k] >> 8, velocity)) return;   // stopped
    WH_PLAY_BETWEEN(WH_AT_END);
}
