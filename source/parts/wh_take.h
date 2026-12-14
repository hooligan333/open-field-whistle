// whistle 2: the stage's time and mute, the take, and its tidying (the stage's steps 2 to 5;
// whistle 3: the key found).
// Portable and freestanding: no library, no / and no %, no float, no 64-bit, no static constructor, no recursion.
// Two sides that share nothing but the event word:
//   the stage's side (audio thread, once a block): WhStage, wh_stage_*, wh_event_word;
//   the frame's side (display thread): WhTake, wh_take_*, wh_ring_mark, and wh_take_tidy at a take's end.
// The pack owns every word shared between the threads (listen, reset_ask, ev[], ev_w, ev_r, live_*, zero_blocks):
// these functions take and give values; they keep no shared word themselves.
// TIME is counted in q (a quarter unit, a 1/128 note, 3 of the tick's pulses), 16 bits wherever it is handed on.
#pragma once
#include "wh_piece.h"

static_assert(sizeof(int) == 4 && sizeof(unsigned) == 4, "32-bit int");
static_assert(~-7 == 6 && ~(int)0x80000000 == 0x7fffffff, "two's complement words: ~w is -w - 1 (the sum's scan)");

enum {
    WH_PERIOD_400 = 18063360,    // `period` at 400 beats a minute: 44,100 * 60 / 400 / 96 * 2^18, exactly
    WH_PERIOD_120 = 60211200,    // at 120: the stand-in for a period of 0 or outside 20..400
    WH_PERIOD_20 = 361267200,    // at 20
    WH_BLOCK_ACC = 64 << 14,     // one block of 64 samples, in u_len's scale (samples times 2^14)
    WH_CIN_BEATS = 4,            // whistle 6: the count-in's beats after an arming ...
    WH_CIN_BEAT_MIN = 270950400, // ... each the unit's beat (32 q) or 375 ms (160 bpm), the longer: 1.5 s at the least
    WH_STEPS_A_CALL = 4,         // the most q counted in one call
    WH_CAP_RESET = 1378,         // the mute at a reset: two seconds of blocks at most (and the count-in's end)
    WH_CAP_KEY = 3445,           // the mute after a key: five seconds at most
    WH_MUTE_FLOOR = 345,         // half a second: a key's mute never ends sooner; a careful arming's quiet run
    WH_QUIET_NEED = 69,          // a tenth of a second of quiet blocks ends it (after a key's floor); an arming's floor
    WH_QUIET_ARMING = 1378,      // two seconds of quiet run at a reset make a quiet arming (and tone_ok)
    WH_QUIET_MOST = 65535,       // quiet_run stops here
    WH_QUIET_BELOW = 1 << 22,    // a word quiet when its absolute value is under this (-54 dBFS)
    WH_ZERO_MOST = 100000,       // zero_blocks stops here
    WH_FRAMES = 16               // the frames whose times the stage keeps (a lag is 0..15)
};

// ---------------------------------------------------------------------------------------------------------------
// The stage's side. Plain data, the stage's own (audio thread); all-zero bytes are a valid start (not muted, no q
// counted, no quiet run). The pack calls, in EVERY block first, wh_stage_sum (and hands wh_stage_tone_ok to the
// tracker); then while listening: wh_stage_reset when reset_ask moved, wh_stage_time, wh_stage_mute,
// wh_stage_silence; at each answer of the tracker wh_stage_frame, then for each event wh_stage_stamp and
// wh_event_word.
struct WhStage {
    unsigned count;        // whole q counted since the reset (wraps; only its low 16 bits are ever handed on)
    unsigned acc;          // samples since the last whole q, times 2^14; kept under u_seen
    unsigned u_seen;       // the u_len of the last call; 0 before the first
    unsigned muted;        // 1 while the mute holds
    unsigned since_up;     // muted blocks since the mute was set (the last key, or the reset)
    unsigned cap;          // the mute ends at this many blocks since it was set at the latest
    unsigned floor;        // and not sooner than this many (a key's: WH_MUTE_FLOOR; an arming's: WH_QUIET_NEED)
    unsigned need;         // and with quiet_run at this many (a key's, a quiet arming's: 69; a careful arming's: 345)
    unsigned keys_seen;    // key_events as wh_stage_sum last saw it
    unsigned key_now;      // 1 when a key was down or moved in this call (wh_stage_sum; the mute reads it)
    unsigned quiet_run;    // blocks in a row with the sum under -54 dBFS and no key down or moved, every call
    unsigned zero_blocks;  // blocks of pure silence in a row, at most WH_ZERO_MOST
    unsigned ft[WH_FRAMES];// the q times of the last 16 frames (the tracker's answers), the newest at fi - 1
    unsigned fi;           // frames recorded since the reset
    unsigned cin;          // whistle 6: the count-in's beats done since the reset (WH_CIN_BEATS: it is over)
    unsigned cin_acc;      // the time into the count-in's beat, in samples times 2^14
};

// First in every call, listening or not. In: `left`, the 64 words of the unit's own sum (read only when no key
// is down or moved: it may be 0 then); keys_down and key_events as the key callback wrote them. key_now: a key down
// or moved since the last call; quiet_run + 1 (at most 65,535) when no key and every word's absolute value is under
// 2^22, else 0. The only reading of `left` in a call.
static inline void wh_stage_sum(WhStage *s, const int *left, unsigned keys_down, unsigned key_events) {
    unsigned key = keys_down != 0 || key_events != s->keys_seen ? 1u : 0u, run = 0;
    s->keys_seen = key_events; s->key_now = key;
    if (!key) {
        int lo = 0, nlo = 0;
        for (int i = 0; i < 64; i++) {  // the least word and the least ~word (-w - 1): a NOT and two MIN a word
            int w = left[i], nw = ~w;
            lo = w < lo ? w : lo;
            nlo = nw < nlo ? nw : nlo;
        }
        if (lo > -(int)WH_QUIET_BELOW && nlo >= -(int)WH_QUIET_BELOW)  // every w in -(2^22 - 1) .. 2^22 - 1
            run = s->quiet_run < (unsigned)WH_QUIET_MOST ? s->quiet_run + 1u : s->quiet_run;
    }
    s->quiet_run = run;
}
// The tracker may take a tone in its warm rounds for a note (wh_track_tone_ok, handed every block).
static inline unsigned wh_stage_tone_ok(const WhStage *s) { return s->quiet_run >= (unsigned)WH_QUIET_ARMING ? 1u : 0u; }

// Step 2 (time, frames and mute; the cores are the pack's to reset): count, acc, zero_blocks and the frame times to
// 0 (so a lag reaching before the reset gives the reset's time, 0); the mute set with the cap of two seconds.
// a quiet arming (quiet_run 1,378 or more, this call's block counted) ends after 69 quiet blocks; a careful
// one when quiet_run reaches 345 (from when the sum went quiet, maybe before the reset) and, as a quiet one, not
// before 69 blocks (T1's knock). u_seen, keys_seen and quiet_run are kept.
static inline void wh_stage_reset(WhStage *s) {
    s->count = 0; s->acc = 0; s->zero_blocks = 0;
    for (int i = 0; i < WH_FRAMES; i++) s->ft[i] = 0;
    s->fi = 0;
    s->cin = 0; s->cin_acc = 0;
    s->muted = 1;
    s->since_up = 0; s->cap = WH_CAP_RESET; s->floor = WH_QUIET_NEED;
    s->need = s->quiet_run >= (unsigned)WH_QUIET_ARMING ? (unsigned)WH_QUIET_NEED : (unsigned)WH_MUTE_FLOOR;
}

// acc * to / from, rounded to the nearest, for 0 < from, to < 2^29: acc's fraction of a q at one tempo carried to
// another (16 bits of fraction; at most about 2^-17 q off). acc is under from (the stage keeps it so); a larger acc
// is taken as from - 1. 16 rounds of a shift-and-subtract, run only at a change of tempo.
static inline unsigned wh_rescale(unsigned acc, unsigned from, unsigned to) {
    unsigned r = acc < from ? acc : from - 1, q = 0;
    for (int i = 0; i < 16; i++) {
        r <<= 1; q <<= 1;
        if (r >= from) { r -= from; q |= 1; }
    }
    if ((r << 1) >= from) q += 1;                                  // q <= 65536
    return (to >> 16) * q + (((to & 0xffffu) * q + 0x8000u) >> 16);
}

// Step 3, time (in q). In: `period` as the base hands it (a 96th of a beat in samples times 2^18). A period of
// 0 or one outside 20..400 beats a minute (WH_PERIOD_400..WH_PERIOD_20) counts as 120. u_len = (period >> 4) * 3, a
// q in samples times 2^14. When u_len differs from the last call's, the part of a q already counted (acc) is carried
// to the new tempo in proportion (added in whistle 1: acc is in samples, so without it a jump from 20
// to 400 bpm puts the count far ahead for good, and one from 400 to 20 can step it back). Then one block is added,
// and at most 4 whole q are taken out (with the carry no backlog arises: at 400 bpm a q is 207 samples; the cap is
// a guard). Out: now_q, the nearest q, 16 bits; it never steps back. Nothing overflows: acc stays under u_len + 2^20.
static inline unsigned wh_q14(unsigned period) {
    if (period < (unsigned)WH_PERIOD_400 || period > (unsigned)WH_PERIOD_20) period = WH_PERIOD_120;
    return (period >> 4) * 3u;
}
static inline unsigned wh_stage_time(WhStage *s, unsigned period) {
    unsigned u = wh_q14(period);
    unsigned acc = s->acc, count = s->count;
    if (u != s->u_seen) {
        if (s->u_seen != 0) acc = wh_rescale(acc, s->u_seen, u);
        s->u_seen = u;
    }
    acc += WH_BLOCK_ACC;
    for (int k = 0; k < WH_STEPS_A_CALL && acc >= u; k++) { acc -= u; count += 1; }
    s->acc = acc; s->count = count;
    return (count + (acc >= (u >> 1) ? 1u : 0u)) & 0xffffu;
}

// Whistle 6, the count-in, after wh_stage_time in the same call: a block more of it, its beat the
// unit's (32 q at this call's tempo) or WH_CIN_BEAT_MIN, the longer. Gives the listener's phase (wh_listen_frame):
// 0 in its first beats, 1 in its last 2 beats, 2 after it. Whistle 7: when it reaches its four
// beats the arming's mute (cap WH_CAP_RESET) ends, if it still holds; a key's mute (cap WH_CAP_KEY) is left as it is.
static inline unsigned wh_stage_cin(WhStage *s) {
    if (s->cin >= (unsigned)WH_CIN_BEATS) return 2;
    unsigned beat = s->u_seen << 5;   // u_seen < 2^27 (20 bpm): no overflow
    if (beat < (unsigned)WH_CIN_BEAT_MIN) beat = WH_CIN_BEAT_MIN;
    s->cin_acc += WH_BLOCK_ACC;
    if (s->cin_acc >= beat) {
        s->cin_acc -= beat; s->cin += 1;
        if (s->cin >= (unsigned)WH_CIN_BEATS && s->cap == (unsigned)WH_CAP_RESET) s->muted = 0;
    }
    return s->cin >= (unsigned)WH_CIN_BEATS ? 2u : s->cin >= (unsigned)WH_CIN_BEATS - 2u ? 1u : 0u;
}

// The length of a q in samples times 2^14 at the last call (0 before the first): the take's wh_take_tempo wants it
// (the tidying's real times). One aligned word: the frame's thread may read it while the stage runs.
static inline unsigned wh_stage_q14(const WhStage *s) { return s->u_seen; }

// At each answer of the tracker (a frame), its time: now_q as wh_stage_time gave it in this call.
static inline void wh_stage_frame(WhStage *s, unsigned now_q) {
    s->ft[s->fi & (WH_FRAMES - 1)] = now_q & 0xffffu;
    s->fi += 1;
}
// The time of the frame `lag` frames back (0: the newest frame; 1..15 those before; a lag over 15 is taken as 15).
// Before 16 frames since the reset, a lag reaching past the first gives 0, the reset's time.
static inline unsigned wh_stage_stamp(const WhStage *s, unsigned lag) {
    if (lag > (unsigned)(WH_FRAMES - 1)) lag = WH_FRAMES - 1;
    return s->ft[(s->fi - 1u - lag) & (WH_FRAMES - 1)];
}

// Step 4, the mute, after wh_stage_sum in the same call (its arguments are kept for the pack's call; the sum has
// read them). A key down or moved (key_now): muted, since_up 0, cap five seconds, floor half a second, need 69 (also
// inside an arming's mute: it becomes a key's). Else while muted: since_up + 1; the mute ends when since_up reaches
// the cap, or reaches the floor with quiet_run at need or more; an arming's ends at the count-in's end at the latest
// (wh_stage_cin). (A key's mute: quiet_run, 0 at the key, is the old count of quiet blocks since it; a quiet
// arming's: min(quiet_run, since_up) is.) Out: muted, 0 or 1.
static inline unsigned wh_stage_mute(WhStage *s, const int *left, unsigned keys_down, unsigned key_events) {
    (void)left; (void)keys_down; (void)key_events;
    if (s->key_now) {
        s->muted = 1; s->since_up = 0; s->cap = WH_CAP_KEY; s->floor = WH_MUTE_FLOOR; s->need = WH_QUIET_NEED;
        return 1;
    }
    if (!s->muted) return 0;
    unsigned since = s->since_up + 1;
    s->since_up = since;
    if (since >= s->cap || (since >= s->floor && s->quiet_run >= s->need)) s->muted = 0;
    return s->muted;
}
// Whistle 7: 1 when the mute was set last by a key (cap WH_CAP_KEY), 0 by the reset. While it
// holds, a key's mute silences frames in the count-in too; the arming's only after it (the pack's step 7).
static inline unsigned wh_stage_key_mute(const WhStage *s) { return s->cap == (unsigned)WH_CAP_KEY ? 1u : 0u; }

// Step 5, the silence count. In: the 128 words of the input (left and right in turn). All zero: zero_blocks + 1,
// stopping at 100,000; anything else: 0. Out: zero_blocks (the pack copies it to its shared word).
static inline unsigned wh_stage_silence(WhStage *s, const int *in128) {
    int any = 0;
    for (int i = 0; i < 128; i++) any |= in128[i];
    unsigned z = s->zero_blocks;
    z = any != 0 ? 0u : z < (unsigned)WH_ZERO_MOST ? z + 1 : z;
    s->zero_blocks = z;
    return z;
}

// The event word: kind << 30 | value << 16 | time_q. kind WH_KIND_ON (1) or WH_KIND_OFF (2); value 14 bits:
// an on's is the running note (for the page only), an off's is end_cents, the ended note's sung pitch in absolute
// cents (100 * MIDI, A4 = 6900), or 0 when the finder drops the note (end_note 0); time_q as wh_stage_stamp gave it.
// Each field is kept to its bits, so none spills into the next.
enum { WH_KIND_ON = 1, WH_KIND_OFF = 2 };
enum { WH_EV_REATTACK = 0x2000 };   // whistle 6: in an on's value, the note began at a re-attack
static inline unsigned wh_event_word(unsigned kind, unsigned value, unsigned time_q) {
    return kind << 30 | (value & 0x3fffu) << 16 | (time_q & 0xffffu);
}
static inline unsigned wh_ev_kind(unsigned w) { return w >> 30; }
static inline unsigned wh_ev_value(unsigned w) { return (w >> 16) & 0x3fffu; }
static inline unsigned wh_ev_time(unsigned w) { return w & 0xffffu; }

// ---------------------------------------------------------------------------------------------------------------
// The frame's side. Plain data, the frame's own (display thread); also the pack's static data: all-zero bytes are
// a valid start (off). The scratch arrays are wh_take_tidy's (so its stack stays small).
enum { WH_TAKE_OFF = 0, WH_TAKE_ARMED = 1, WH_TAKE_RUNNING = 2 };
enum { WH_RING = 16 };                       // the words of the ring ev[]
enum { WH_TAKE_CENTS_LO = 3550, WH_TAKE_CENTS_HI = 10849, WH_CANDS = 106 };

struct WhTake {
    unsigned st[WH_NOTES_MOST];  // the notes kept, as heard: start in q since t0 (in order, under 4096)
    unsigned ln[WH_NOTES_MOST];  //   length in q (1..4096 - start)
    unsigned ct[WH_NOTES_MOST];  //   the sung pitch, absolute cents (WH_TAKE_CENTS_LO..WH_TAKE_CENTS_HI)
    unsigned char ra[WH_NOTES_MOST];  // whistle 6: 1 when the note began at a re-attack (the on's WH_EV_REATTACK)
    unsigned tk_n;               // 0..64
    unsigned state;              // WH_TAKE_OFF, WH_TAKE_ARMED (listening, no note kept or open), WH_TAKE_RUNNING
    unsigned t0;                 // running: the time of the first note (16 bits)
    unsigned open;               // 1 while a note is open
    unsigned o_start, o_time, o_note;    // the open note: start (q since t0), time (16 bits), running note (0..127)
    unsigned o_ra;               // whistle 6: the open note began at a re-attack
    unsigned q14;                // a q in samples times 2^14 (wh_take_tempo; 0: 120 bpm); arming keeps it
    // wh_take_tidy's scratch: the joined notes (js, jl, jc, jp: start, length, cents, name after the tuning and the
    // scale), the tidied ones (ts, tl), and the pulse's work
    unsigned js[WH_NOTES_MOST], jl[WH_NOTES_MOST], jc[WH_NOTES_MOST], jp[WH_NOTES_MOST];
    unsigned char jr[WH_NOTES_MOST];  // whistle 6: the joined note begins at a re-attack (no join across it)
    unsigned ts[WH_NOTES_MOST], tl[WH_NOTES_MOST], tk[WH_NOTES_MOST], gap[WH_NOTES_MOST], gfx[WH_NOTES_MOST];
    unsigned cand[WH_CANDS];
    unsigned char dist[1300];    // the tuning's distances (cents) to the nearest note, by cents above the root - 50
    unsigned char dn[12], up[12];// semitones down and up to the scale's nearest notes, by pitch class above the root
    unsigned kp[25];             // the key's search (auto): for one offset, kp[pc + 1] by pitch class (kp[0], kp[13]
                                 // wrap; kp[13..24] repeat kp[1..12], so a root's five are kp[root + 2..11])
};

// The tidying's real times come to the take as the length of a q, before wh_take_tidy: the pack hands it
// wh_q14(live_period), the same value as wh_stage_q14(stage) after the first block; outside 20..400 bpm counts as 120.
static inline void wh_take_tempo(WhTake *t, unsigned q14) { t->q14 = q14; }

// b to a, of two 16-bit times: (a - b) & 0xffff; a difference of 0x8000 or more is a clock seen behind a time and
// counts as 0 (so a live time copied before the newest word cannot end a take as "32 bars" nor give the longest
// length). Every time difference of the take goes through here.
static inline unsigned wh_since(unsigned a, unsigned b) {
    unsigned d = (a - b) & 0xffffu;
    return d >= 0x8000u ? 0u : d;
}

// v / 100 rounded down, for v in 0..12,800 (the core's rule; proved by the tests)
static inline unsigned wh_tk_div100(unsigned v) { return (v * 5243u) >> 19; }
// p mod 12 for p in 0..250 (proved by the tests)
static inline unsigned wh_tk_mod12(unsigned p) { return p - 12u * ((p * 171u) >> 11); }
// p mod 3 for p in 0..65,535 (whistle 7; proved by the tests)
static inline unsigned wh_tk_mod3(unsigned p) { return p - 3u * ((p * 43691u) >> 17); }

// Arming (T1 while off; reset_ask, ev_r, listen and drop_ask are the pack's): no note kept or open, armed.
static inline void wh_take_arm(WhTake *t) {
    for (int i = 0; i < WH_NOTES_MOST; i++) { t->st[i] = 0; t->ln[i] = 0; t->ct[i] = 0; t->ra[i] = 0; }
    t->tk_n = 0; t->open = 0; t->t0 = 0; t->o_start = 0; t->o_time = 0; t->o_note = 0; t->o_ra = 0;
    t->state = WH_TAKE_ARMED;
}

// The open note's length at `time`: wh_since(time, its time), at least 1, cut so that start + len <= 4096.
static inline unsigned wh_take_len_at(const WhTake *t, unsigned time) {
    unsigned len = wh_since(time, t->o_time), room = WH_Q_MOST - t->o_start;
    if (len < 1) len = 1;
    if (len > room) len = room;
    return len;
}

// What a ring word, or the close at the end, did: bits, 0 for nothing.
enum {
    WH_TK_BEGAN = 1,        // armed turned to running (t0 = this word's time)
    WH_TK_CLOSED = 2,       // a note was kept: it is st/ln/ct[tk_n - 1] (log it)
    WH_TK_OPENED = 4,       // an on opened a note
    WH_TK_NOT_OPENED = 8,   // an on opened nothing: its start was 4,096 q or more, or under the last kept note's (out
                            // of order), or 64 notes are kept
    WH_TK_DROPPED = 16,     // an off with a value of 0: the open note is dropped and leaves no trace
    WH_TK_UNBEGAN = 32      // ... and no note was kept yet: the take is armed again; the next on sets t0 anew
};

// The open note closed at `time` with `cents` (0: dropped). Out: WH_TK_* bits; 0 when no note was open.
static inline unsigned wh_take_close_at(WhTake *t, unsigned time, unsigned cents) {
    if (!t->open) return 0;
    t->open = 0;
    if (cents == 0) {
        if (t->tk_n != 0) return WH_TK_DROPPED;
        t->state = WH_TAKE_ARMED; t->t0 = 0;
        return WH_TK_DROPPED | WH_TK_UNBEGAN;
    }
    if (t->tk_n >= (unsigned)WH_NOTES_MOST) return 0;                       // cannot be: a note opens only below 64
    if (cents < (unsigned)WH_TAKE_CENTS_LO) cents = WH_TAKE_CENTS_LO;
    if (cents > (unsigned)WH_TAKE_CENTS_HI) cents = WH_TAKE_CENTS_HI;
    unsigned i = t->tk_n;
    t->st[i] = t->o_start; t->ln[i] = wh_take_len_at(t, time); t->ct[i] = cents; t->ra[i] = (unsigned char)t->o_ra;
    t->tk_n = i + 1;
    return WH_TK_CLOSED;
}

// The cents a note gets when its off never came (an on, or the close at the end): its running note's, 100 * note;
// a running note of 0 gives the lowest cents (so the note is kept, never dropped).
static inline unsigned wh_take_run_cents(const WhTake *t) { return t->o_note != 0 ? 100u * t->o_note : (unsigned)WH_TAKE_CENTS_LO; }


// One ring word taken. Off take: nothing. An off: with no note open nothing; else the note closed at
// the word's time with the word's value as its cents (0: dropped, see WH_TK_DROPPED, WH_TK_UNBEGAN). An on: a note
// still open (its off was lost) is kept first, closed at this word's time with its running note's cents
// (wh_take_run_cents); armed turns to running with t0 = its time; start = wh_since(time, t0); a start of 4,096 q or
// more, one under the last kept note's, or 64 notes kept, opens nothing; else the note is open with its start, its
// time and its running note (the word's value, 127 at most). A word of another kind does nothing.
static inline unsigned wh_take_word(WhTake *t, unsigned word) {
    unsigned kind = wh_ev_kind(word), time = wh_ev_time(word), value = wh_ev_value(word), r = 0;
    if (t->state == WH_TAKE_OFF) return 0;
    if (kind == WH_KIND_OFF) return wh_take_close_at(t, time, value);
    if (kind != WH_KIND_ON) return 0;
    if (t->open) r |= wh_take_close_at(t, time, wh_take_run_cents(t));
    if (t->state == WH_TAKE_ARMED) { t->state = WH_TAKE_RUNNING; t->t0 = time; r |= WH_TK_BEGAN; }
    unsigned start = wh_since(time, t->t0);
    if (start >= (unsigned)WH_Q_MOST || t->tk_n >= (unsigned)WH_NOTES_MOST ||
        (t->tk_n != 0 && start < t->st[t->tk_n - 1])) return r | WH_TK_NOT_OPENED;
    t->o_ra = (value & (unsigned)WH_EV_REATTACK) ? 1u : 0u; value &= ~(unsigned)WH_EV_REATTACK;
    t->open = 1; t->o_start = start; t->o_time = time; t->o_note = value < 128u ? value : 127u;
    return r | WH_TK_OPENED;
}

// The read mark's overrun rule: ev_w and ev_r are free-running counts (they wrap at 2^32). When ev_w - ev_r
// is over 16 the oldest words were written over: the mark moves to ev_w - 16 and *lost says how many (else 0).
// Out: the new ev_r.
static inline unsigned wh_ring_mark(unsigned ev_w, unsigned ev_r, unsigned *lost) {
    unsigned d = ev_w - ev_r;
    if (d > (unsigned)WH_RING) { *lost = d - WH_RING; return ev_w - WH_RING; }
    *lost = 0;
    return ev_r;
}

// The take's own end causes (T1, the page, shown, a stop and the stage are the pack's). Out: 0, or
// WH_END_64_NOTES when 64 notes are kept, or, only while running, WH_END_32_BARS when wh_since(live_q, t0) >= 4096.
enum { WH_END_64_NOTES = 1, WH_END_32_BARS = 2 };
static inline unsigned wh_take_end_cause(const WhTake *t, unsigned live_q) {
    if (t->tk_n >= (unsigned)WH_NOTES_MOST) return WH_END_64_NOTES;
    if (t->state == WH_TAKE_RUNNING && wh_since(live_q, t->t0) >= (unsigned)WH_Q_MOST) return WH_END_32_BARS;
    return 0;
}

// The close at the end (first of the end's steps): a note still open is kept, closed at live_q with its
// running note's cents (its final name never came); the state off. The notes stay for wh_take_tidy. Out: WH_TK_*.
static inline unsigned wh_take_finish(WhTake *t, unsigned live_q) {
    unsigned r = t->open ? wh_take_close_at(t, live_q, wh_take_run_cents(t)) : 0u;
    t->state = WH_TAKE_OFF;
    return r;
}

// A pitch from cents: the nearest semitone (a tie going up), kept in 36..108; *sharp: at or above its centre.
static inline unsigned wh_take_name(unsigned cents, unsigned *sharp) {
    unsigned p = wh_tk_div100(cents + 50u);
    *sharp = cents >= 100u * p;
    return p < (unsigned)WH_PITCH_LO ? (unsigned)WH_PITCH_LO : p > (unsigned)WH_PITCH_HI ? (unsigned)WH_PITCH_HI : p;
}
// For the page: kept note i (under tk_n) as a note word, as heard: named by the nearest semitone of its cents.
static inline unsigned wh_take_heard(const WhTake *t, unsigned i) {
    unsigned sharp, p = wh_take_name(t->ct[i], &sharp);
    return wh_note(t->st[i], t->ln[i], p, sharp);
}
// For the page: the open note as a note word with its length so far, named by its running note; 0 with none.
static inline unsigned wh_take_open_note(const WhTake *t, unsigned live_q) {
    if (!t->open) return 0;
    unsigned p = t->o_note < (unsigned)WH_PITCH_LO ? (unsigned)WH_PITCH_LO : t->o_note > (unsigned)WH_PITCH_HI ?
                 (unsigned)WH_PITCH_HI : t->o_note;
    return wh_note(t->o_start, wh_take_len_at(t, live_q), p, 0);
}
// For the page: the take's time in q since t0 (wh_since(live_q, t0)) while running, else 0.
static inline unsigned wh_take_time(const WhTake *t, unsigned live_q) {
    return t->state == WH_TAKE_RUNNING ? wh_since(live_q, t->t0) : 0u;
}

// ---------------------------------------------------------------------------------------------------------------
// The tidying, once at a take's end on the frame's thread. Fixed point: q times 256 ("fx"). Its helpers
// with a loop are kept out of line (WH_NOINLINE), so that each loop's work can be counted on the Blackfin code
// and the stack stays small; nothing of the stage's side is.
#define WH_NOINLINE __attribute__((noinline))

// Step 1: the offsets tried, in the order that breaks a tie (nearest 0 first, then the flat side).
static const signed char WH_OFFS[20] = { 0, -5, 5, -10, 10, -15, 15, -20, 20, -25, 25, -30, 30, -35, 35, -40, 40,
                                         -45, 45, -50 };
// Step 2: the half pulses tried, from 1.5 to 12 units, each 2% above the one before: round(1536 * 1.02^j), in
// fx (q times 256); and round(2^24 / that). Made and checked by the tests.
static const unsigned short WH_HALF[WH_CANDS] = {
    1536, 1567, 1598, 1630, 1663, 1696, 1730, 1764, 1800, 1836, 1872, 1910, 1948, 1987, 2027, 2067, 2109, 2151, 2194,
    2238, 2282, 2328, 2375, 2422, 2471, 2520, 2570, 2622, 2674, 2728, 2782, 2838, 2895, 2953, 3012, 3072, 3133, 3196,
    3260, 3325, 3392, 3459, 3529, 3599, 3671, 3745, 3819, 3896, 3974, 4053, 4134, 4217, 4301, 4387, 4475, 4565, 4656,
    4749, 4844, 4941, 5040, 5140, 5243, 5348, 5455, 5564, 5675, 5789, 5905, 6023, 6143, 6266, 6392, 6519, 6650, 6783,
    6918, 7057, 7198, 7342, 7489, 7638, 7791, 7947, 8106, 8268, 8433, 8602, 8774, 8950, 9129, 9311, 9497, 9687, 9881,
    10079, 10280, 10486, 10696, 10910, 11128, 11350, 11577, 11809, 12045, 12286 };
static const unsigned short WH_HALF_RECIP[WH_CANDS] = {
    10923, 10707, 10499, 10293, 10089, 9892, 9698, 9511, 9321, 9138, 8962, 8784, 8613, 8443, 8277, 8117, 7955, 7800,
    7647, 7497, 7352, 7207, 7064, 6927, 6790, 6658, 6528, 6399, 6274, 6150, 6031, 5912, 5795, 5681, 5570, 5461, 5355,
    5249, 5146, 5046, 4946, 4850, 4754, 4662, 4570, 4480, 4393, 4306, 4222, 4139, 4058, 3978, 3901, 3824, 3749, 3675,
    3603, 3533, 3464, 3396, 3329, 3264, 3200, 3137, 3076, 3015, 2956, 2898, 2841, 2786, 2731, 2678, 2625, 2574, 2523,
    2473, 2425, 2377, 2331, 2285, 2240, 2197, 2153, 2111, 2070, 2029, 1989, 1950, 1912, 1875, 1838, 1802, 1767, 1732,
    1698, 1665, 1632, 1600, 1569, 1538, 1508, 1478, 1449, 1421, 1393, 1366 };
// Steps 1 and 1b: each scale's steps from a pitch class above the root to its nearest notes, dn | up << 4
// (semitones down, up; 0 in the scale), from WH_IN (wh_piece.h). Made and checked by the tests.
static const unsigned char WH_STEPS[WH_SCALES][12] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
    { 0x00, 0x11, 0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x11, 0x00, 0x11, 0x00 },
    { 0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x11 },
    { 0x00, 0x11, 0x00, 0x11, 0x00, 0x21, 0x12, 0x00, 0x11, 0x00, 0x21, 0x12 },
    { 0x00, 0x21, 0x12, 0x00, 0x11, 0x00, 0x11, 0x00, 0x21, 0x12, 0x00, 0x11 },
    { 0x00, 0x21, 0x12, 0x00, 0x11, 0x00, 0x00, 0x00, 0x21, 0x12, 0x00, 0x11 },
    { 0x00, 0x11, 0x00, 0x11, 0x00, 0x00, 0x11, 0x00, 0x11, 0x00, 0x11, 0x00 } };

// The key's search (auto): for v = r - o + 150 (55..249: a note sung r cents from its semitone, against an offset o),
// the semitone it is then nearest (v / 100: 0 the one below, 1 its own, 2 the one above) << 6 | its distance in cents
// from that one (|v mod 100 - 50|, 0..50). Made and checked by the tests.
static const unsigned char WH_KEY_V[250] = {
    50, 49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23,
    22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
    39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 114, 113, 112, 111, 110, 109, 108, 107, 106, 105, 104, 103, 102, 101,
    100, 99, 98, 97, 96, 95, 94, 93, 92, 91, 90, 89, 88, 87, 86, 85, 84, 83, 82, 81, 80, 79, 78, 77, 76, 75, 74, 73,
    72, 71, 70, 69, 68, 67, 66, 65, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83,
    84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109,
    110, 111, 112, 113, 178, 177, 176, 175, 174, 173, 172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162, 161, 160,
    159, 158, 157, 156, 155, 154, 153, 152, 151, 150, 149, 148, 147, 146, 145, 144, 143, 142, 141, 140, 139, 138, 137,
    136, 135, 134, 133, 132, 131, 130, 129 };

enum {
    WH_TUNE_PULL = 1,         // the tuning's pull to 0: an eighth of a cent a note for each cent of offset (in eighths:
    WH_TUNE_DIST = 8,         // 1), against 8 times the distances (whistle 7: a quarter of whistle
                              // 6's pull, so a singer 30 to 50 cents off with a real spread is followed)
    WH_FIT_NOTES = 3,         // the pulse is sought with three notes or more
    WH_SLACK4096 = 41,        // a half pulse within 0.01 of the least mean error (in 4096ths, a gap) is as good
    WH_ERR4096 = 410,         // 0.10: the most mean error of a steady take, in 4096ths a gap, at every length (whistle
                              // 7; three notes: wh_tidy_three)
    WH_CARRY = 2,             // whistle 7: the quarters of a gap's remainder carried into the next gap (wh_tidy_counts)
    WH_EXTRAS = 3,            // whistle 7: more extras (notes on the count before) than this: the half pulse is too coarse
    WH_ODD4096 = 1638,        // whistle 7: a gap over 0.4 h from its nearest whole count is odd; two odd gaps, or one
    WH_NEAR4096 = 1229,       // beside a gap over 0.3 h, mark a subdivision (wh_tidy_odd)
    WH_UNIT_LIM4096 = 614,    // whistle 7: the unit's own half pulse is taken with a mean error of 0.15 a gap or less
    WH_UNIT_FX0 = 1024,       // and an error in time of at most 1.5 times the search's and 4 q (fx; wh_tidy_unit)
    WH_EVEN_IN = 5,           // three notes: gaps equal within 20% (shorter >= 0.8 longer: longer * 4 <= shorter * 5),
    WH_TWICE_LO = 17,         // or the longer 1.7 to 2.3 times the shorter (in tenths)
    WH_TWICE_HI = 23,
    WH_RUNON_Q = 16,          // step 3: a pause of half a beat (4 units) or less is run over, a longer one stays a
                              // rest (whistle 7: a beat before)
    WH_T4_FX = 2896,          // the pulse 2h under 4*sqrt(2) units: a 1/8 note (h under this, fx)
    WH_T8_FX = 5793,          // under 8*sqrt(2) units: a 1/4 note; else a 1/2 note
    WH_GRID_IN = 200,         // but h within 1/200 of a whole number c of 2 units (the unit's 1/16 note) and the
    WH_GRID_ERR4096 = 82,     // mean error 0.02 or less: a take already on the unit's grid, kept as it is (the new
                              // half pulse 2c units; the same as above for c = 1, 2, 4)
    WH_ORN_CENTS = 120,       // step 0: an ornament is within 120 cents of the note it joins
    WH_TOUCH_S14 = 25288704,  // 35 ms in samples times 2^14 (1,543.5 * 2^14): neighbours touch
    WH_SHORT_S14 = 115605504, // 160 ms (7,056 samples * 2^14): the longest ornament
    WH_SCAN_GAPS = 32,        // the scan of the candidates looks at the first 32 gaps at most
    WH_WIDE4096 = 205,        // a local least error within 0.05 a gap of the least is refined (in 4096ths)
    WH_TRIES = 4,             // the most refined
    WH_WINDOW = 104           // the most candidates in m/6 .. 1.3 m (log 7.8 over log 1.02, and one; tests check)
};
// The key's cost in 32 bits (wh_tidy_key): 100 cents and 50 cents of offset at most on 2^18 q of notes.
static_assert((unsigned)WH_TUNE_DIST * 100u * 262144u + 50u * 262144u * (unsigned)WH_TUNE_PULL < 0x10000000u,
              "the key's cost under 2^28");

// floor(n * 2^fb / d) for d in 1..2^31 - 1 and a quotient under 2^32: a shift-and-subtract of 32 + fb rounds.
WH_NOINLINE static unsigned wh_tk_div(unsigned n, unsigned d, unsigned fb) {
    unsigned r = 0, q = 0;
    for (unsigned i = 0; i < 32u + fb; i++) {
        unsigned bit = i < 32u ? (n >> (31u - i)) & 1u : 0u;
        r = (r << 1) | bit; q <<= 1;
        if (r >= d) { r -= d; q |= 1u; }
    }
    return q;
}
// a * b as two words (hi, lo), from 16-bit halves.
static inline void wh_tk_mul(unsigned a, unsigned b, unsigned *hi, unsigned *lo) {
    unsigned al = a & 0xffffu, ah = a >> 16, bl = b & 0xffffu, bh = b >> 16;
    unsigned ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    unsigned mid = lh + hl, mc = mid < lh ? 0x10000u : 0u;
    unsigned l = ll + (mid << 16), c = l < ll ? 1u : 0u;
    *hi = hh + (mid >> 16) + mc + c; *lo = l;
}
// (nh:nl) * 256 / (dh:dl), floored, for a divisor of 1..2^62 and a quotient under 2^32: 72 rounds. (The least
// squares' slope is under 2^24 q: k rises by 1 at least a note and every start is under 4096.)
WH_NOINLINE static unsigned wh_tk_div2(unsigned nh, unsigned nl, unsigned dh, unsigned dl) {
    unsigned rh = 0, rl = 0, q = 0;
    for (unsigned i = 0; i < 72u; i++) {
        unsigned bit = i < 32u ? (nh >> (31u - i)) & 1u : i < 64u ? (nl >> (63u - i)) & 1u : 0u;
        rh = (rh << 1) | (rl >> 31); rl = (rl << 1) | bit; q <<= 1;
        if (rh > dh || (rh == dh && rl >= dl)) { unsigned b = rl < dl ? 1u : 0u; rl -= dl; rh -= dh + b; q |= 1u; }
    }
    return q;
}

// Step 1, one offset: 8 times the sum of the notes' distances (cents) to their nearest semitone, or with a scale
// to its nearest note, plus the pull to 0 (WH_TUNE_DIST * sum + n * |o| * WH_TUNE_PULL; whistle 7).
// x: each note's cents above the root, mod 1200; dist: the distance by x + 50 (0..1299). In 32 bits: a distance is
// a byte, so with 64 notes the cost is at most 8 * 64 * 255 + 64 * 50 = 133,760.
WH_NOINLINE static unsigned wh_tidy_cost(const unsigned *x, unsigned n, int o, const unsigned char *dist) {
    const unsigned char *d = dist + 50 - o;
    unsigned sum = 0;
    for (unsigned i = 0; i < n; i++) sum += d[x[i]];
    return (unsigned)WH_TUNE_DIST * sum + n * (unsigned)(o < 0 ? -o : o) * WH_TUNE_PULL;
}
// The scale's steps (dn, up: semitones to its nearest note below and above each pitch class above the root, 0 for
// one in it; all 0 with none; from WH_STEPS): what step 1b's pull (wh_tidy_pull) reads.
WH_NOINLINE static void wh_tidy_steps(WhTake *t, unsigned scale) {
    for (unsigned pc = 0; pc < 12u; pc++) { t->dn[pc] = WH_STEPS[scale][pc] & 15u; t->up[pc] = WH_STEPS[scale][pc] >> 4; }
}
// The steps, and the distance table: for each cents y = -50..1249 above the root, the cents to the
// nearest note. A row (a semitone k, r = -50..49 around it) is two straight halves: |r| in the scale, else
// min(100 dn + r, 100 up - r): 100 dn + r when dn < up, 100 up - r when dn > up, 100 dn - |r| when equal.
WH_NOINLINE static void wh_tidy_table(WhTake *t, unsigned scale) {
    wh_tidy_steps(t, scale);
    unsigned char *row = t->dist;
    for (unsigned k = 0; k < 13u; k++) {
        unsigned pc = k == 12u ? 0u : k;
        int a = 100 * (int)t->dn[pc], b = 100 * (int)t->up[pc], v1, s1, v2, s2;     // r = -50, its step; r = 0
        if (a == 0) { v1 = 50; s1 = -1; v2 = 0; s2 = 1; }
        else if (a < b) { v1 = a - 50; s1 = 1; v2 = a; s2 = 1; }
        else if (a > b) { v1 = b + 50; s1 = -1; v2 = b; s2 = -1; }
        else { v1 = a - 50; s1 = 1; v2 = a; s2 = -1; }
        for (unsigned r = 0; r < 50u; r++) { *row++ = (unsigned char)v1; v1 += s1; }
        for (unsigned r = 0; r < 50u; r++) { *row++ = (unsigned char)v2; v2 += s2; }
    }
}
// The scale's pull as wh_pull does it (wh_piece.h; the tests check every pitch, side, scale and root), by the steps
// of wh_tidy_table: the nearest note of the scale within 36..108 and 6 semitones, a tie going to `sharp`'s side.
static inline unsigned wh_tidy_pull(const WhTake *t, unsigned p, unsigned sharp, unsigned root) {
    unsigned pc = wh_tk_mod12(p + 12u - root), a = t->dn[pc], b = t->up[pc];
    if (a == 0) return p;
    unsigned lo = a < 7u && p >= (unsigned)WH_PITCH_LO + a, hi = b < 7u && p + b <= (unsigned)WH_PITCH_HI;
    if (lo && hi) return a < b ? p - a : b < a ? p + b : sharp ? p + b : p - a;
    return lo ? p - a : hi ? p + b : p;
}
// Step 1: the offset with the least cost (a tie: the one nearer 0, then the flat one), on jc[0..n-1]. Uses
// gap[] as scratch.
WH_NOINLINE static int wh_tidy_tune(WhTake *t, unsigned n, unsigned scale, unsigned root) {
    wh_tidy_table(t, scale);
    for (unsigned i = 0; i < n; i++) {
        unsigned c = t->jc[i] + 1200u - 100u * root, p = wh_tk_div100(c);   // c in 3,650..12,049
        t->gap[i] = c - 1200u * ((p * 171u) >> 11);                          // mod 1200 (p / 12 for p <= 250)
    }
    unsigned best = 0xffffffffu; int bo = 0;
    for (unsigned j = 0; j < 20u; j++) {
        unsigned c = wh_tidy_cost(t->gap, n, WH_OFFS[j], t->dist);
        if (c < best) { best = c; bo = WH_OFFS[j]; }
    }
    return bo;
}
// The key found: with `auto`, step 1 searches the root with the offset. Of the roots r0..r1 (0..11; one root
// when the take has one or two notes: the root stays) and the offsets of WH_OFFS, the pair with the least
// length-weighted sum of the notes' distances (cents) to the nearest note of the root's major scale, plus the pull
// to 0 as for the other scales but by length (an eighth of a cent for each cent of offset and each q of the notes'
// length): 8 sum(l d) + L |o| (WH_TUNE_DIST, WH_TUNE_PULL; whistle 7). A tie: the offset nearer
// 0, then the root whose major or relative minor tonic (root + 9) is the last note's pitch class (named under that
// offset), then the first note's, then the lower root, then the flat offset. A note sung r cents (-50..49) from its
// semitone k is |r| from a major scale holding k, else 100 - |r| (each semitone outside a major scale has its notes
// on both sides): for one offset, A = sum(l |r|) over the notes and kp[k] = sum(l (100 - 2 |r|)) over those on pitch
// class k - 1 (kp[0] and kp[13] wrap) give root R's sum as A + kp[1 + R + 1, 3, 6, 8, 10] (kp[13..24] repeat
// kp[1..12]). In 32 bits: a note's length is 4096 - its start at most (step 0's joins keep that), so L <= 64 * 4096
// = 2^18 even when notes overlap; a note adds l |r| or l (100 - |r|) to root R's sum, so the sum is at most 100 L =
// 26,214,400 (kp's words too; the key sum * 4 + 3 under 2^27), and the cost at most 8 * 100 L + 50 L = 222,822,400,
// under 2^28 (the tests check the search against 64-bit sums). Scratch: gap[] each note's semitone (pitch class,
// << 8) and r + 150; gfx[] its length times 100. Out: the offset; *root the root (its value in is not read).
// One offset's pass over the notes (out of line, so that its few values stay in registers): kp[0..13] as above
// (cleared here), and A. tab is WH_KEY_V less the offset, so that tab[r + 150] is v.
WH_NOINLINE static unsigned wh_tidy_key1(const unsigned *g, const unsigned *l, const unsigned *l100, unsigned n,
                                         const unsigned char *tab, unsigned *kp) {
    unsigned A = 0;
    for (unsigned k = 0; k < 14u; k++) kp[k] = 0;
    for (unsigned i = 0; i < n; i++) {                                          // no branch
        unsigned x = g[i], v = tab[x & 255u], m = l[i] * (v & 63u);             // the cents from the nearest semitone
        A += m;
        kp[(x >> 8) + (v >> 6)] += l100[i] - 2u * m;                            // that semitone's pitch class + 1
    }
    return A;
}
// One offset's best root of r0..r1: the least sum over the five pitch classes outside its major scale, then the higher
// rank (2 when its tonic or relative minor tonic is the last note: bit R of ml; 1 for the first: mf), then the lower
// root. Out: that sum * 4 + 3 - rank; *rb the root.
WH_NOINLINE static unsigned wh_tidy_key2(const unsigned *kp, unsigned r0, unsigned r1, unsigned ml, unsigned mf,
                                         unsigned *rb) {
    unsigned kb = 0xffffffffu, b = r0;
    for (unsigned R = r0; R <= r1; R++) {
        const unsigned *x = kp + 1u + R;
        unsigned key = ((x[1] + x[3] + x[6] + x[8] + x[10]) << 2) + 3u - ((ml >> R) & 1u) * 2u - ((mf >> R) & 1u);
        if (key < kb) { kb = key; b = R; }
    }
    *rb = b;
    return kb;
}
WH_NOINLINE static int wh_tidy_key(WhTake *t, unsigned n, unsigned r0, unsigned r1, unsigned *root) {
    unsigned L = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = t->jc[i] + 50u, p = wh_tk_div100(c);                     // c - 50 in 3,550..10,849
        t->gap[i] = wh_tk_mod12(p) << 8 | (c + 100u - 100u * p);              // r + 150: 100..199
        t->gfx[i] = 100u * t->jl[i];
        L += t->jl[i];
    }
    unsigned best = 0xffffffffu, bao = 0, brank = 0, br = r0;
    int bo = 0;
    for (unsigned j = 0; j < 20u; j++) {
        int o = WH_OFFS[j];
        unsigned ao = (unsigned)(o < 0 ? -o : o);
        unsigned A = wh_tidy_key1(t->gap, t->jl, t->gfx, n, WH_KEY_V - o, t->kp);   // r - o + 150: 55..249
        t->kp[1] += t->kp[13]; t->kp[12] += t->kp[0];                          // pitch classes 0 and 11 wrapped
        for (unsigned k = 1; k < 13u; k++) t->kp[k + 12u] = t->kp[k];
        // the pitch classes of the first and the last note (+ 12: 11..25), the roots whose tonic or relative minor
        // tonic (the root + 9: the pitch class + 3) they are (bits, folded mod 12)
        unsigned vf = (t->gap[0] & 255u) - (unsigned)o, vl = (t->gap[n - 1] & 255u) - (unsigned)o;
        unsigned kf = (t->gap[0] >> 8) + 11u + (WH_KEY_V[vf] >> 6), kl = (t->gap[n - 1] >> 8) + 11u + (WH_KEY_V[vl] >> 6);
        unsigned xl = 1u << kl | 1u << (kl + 3u), xf = 1u << kf | 1u << (kf + 3u);
        unsigned ml = (xl | xl >> 12 | xl >> 24) & 0xfffu, mf = (xf | xf >> 12 | xf >> 24) & 0xfffu;
        // this offset's best root: the least sum, then the higher rank, then the lower root (key: sum * 4 + 3 - rank)
        unsigned rb, kb = wh_tidy_key2(t->kp, r0, r1, ml, mf, &rb);
        unsigned c = (unsigned)WH_TUNE_DIST * (A + (kb >> 2)) + L * ao * (unsigned)WH_TUNE_PULL, rank = 3u - (kb & 3u);
        if (c < best || (c == best && ao == bao && (rank > brank || (rank == brank && rb < br)))) {
            best = c; bao = ao; brank = rank; br = rb; bo = o;
        }
    }
    *root = br;
    return bo;
}
// d / h rounded to the nearest, a half going up, 0 allowed (whistle 7); *e: d - m h, signed,
// from -h / 2 to under h / 2. d in fx (q times 256) from -h / 4 to 4,095 q + h / 2; h 1,024..16,383 fx; rh 2^24 / h,
// floored or rounded (within 1 of it). No loop: one step up or down is enough. The guess from the reciprocal, m0 =
// round((d >> 8) rh / 2^16), is within -0.82 .. +0.57 of d / h: d >> 8 drops under 256 / h <= 0.25 of a count, and
// rh's error of 1 in 2^24 / h moves it by at most (d >> 8) / 2^16 <= 4,127 / 65,536 = 0.063; so d - m0 h is within
// -0.57 h .. 0.82 h and one step brings it into -h / 2 .. h / 2 (the tests check it against an exact division).
static inline unsigned wh_tidy_round(int d, unsigned h, unsigned rh, int *e) {
    unsigned m = d > 0 ? (((unsigned)d >> 8) * rh + 0x8000u) >> 16 : 0u;
    int r = d - (int)(m * h);
    if (2 * r >= (int)h) { m += 1; r -= (int)h; } else if (m > 0 && 2 * r < -(int)h) { m -= 1; r += (int)h; }
    *e = r;
    return m;
}
// Step 2, one half pulse: the gaps' errors against their nearest whole number of h (0 allowed: whistle 7), each
// a share of h, summed in 4096ths. gfx: the gaps times 256. The count is rounded by the reciprocal alone: off by one
// only where the error is within a hair of h / 2 either way, which leaves the sum as it was.
WH_NOINLINE static unsigned wh_tidy_cand(const unsigned *gap, const unsigned *gfx, unsigned g, unsigned h, unsigned rh) {
    unsigned sum = 0;
    for (unsigned i = 0; i < g; i++) {
        unsigned m = (gap[i] * rh + 0x8000u) >> 16;
        int e = (int)gfx[i] - (int)(m * h);
        sum += (unsigned)(e < 0 ? -e : e);
    }
    return ((sum >> 2) * rh) >> 10;
}
// The gaps' middle: the (g / 2)-th smallest from 0 (the upper of the two middles), bit by bit: the largest r with at
// most g / 2 gaps under it. Gaps are under 4096 (12 bits).
WH_NOINLINE static unsigned wh_tidy_median(const unsigned *gap, unsigned g) {
    unsigned r = 0, k = g >> 1;
    for (int bit = 11; bit >= 0; bit--) {
        unsigned x = r | (1u << bit), c = 0;
        for (unsigned i = 0; i < g; i++) c += gap[i] < x ? 1u : 0u;
        if (c <= k) r = x;
    }
    return r;
}
// The candidates j0..j1 (WH_HALF) tried; cand[j] their errors; out: the least.
WH_NOINLINE static unsigned wh_tidy_scan(WhTake *t, unsigned g, unsigned j0, unsigned j1) {
    unsigned emin = 0xffffffffu;
    for (unsigned j = j0; j <= j1; j++) {
        unsigned e = wh_tidy_cand(t->gap, t->gfx, g, WH_HALF[j], WH_HALF_RECIP[j]);
        t->cand[j] = e;
        if (e < emin) emin = e;
    }
    return emin;
}
// The counts of half pulses k[] for h (fx, rh as wh_tidy_round has them; k[0] = 0); out: the error as wh_tidy_cand.
// Whistle 7: each gap is rounded with WH_CARRY quarters of the remainder before it added, so one
// doubtful gap no longer moves every later note; a gap may count 0: its note is an extra on the count before (a
// fitted take makes the two one note), and its whole remainder is carried, so the next gap counts on from the note
// before. More than WH_EXTRAS extras: the half pulse is too coarse, each extra adds h to the error. The carry stays
// in -h / 4 .. h / 2 (half a counted gap's remainder, or an extra's d: at most h / 2, at least the carry before), so
// d keeps to wh_tidy_round's range; every remainder is within h / 2, so (sum >> 2) <= (63 h / 2 + 63 h) / 4 and
// (sum >> 2) * rh < 23.7 * 2^24 + 2^19: no wrap.
WH_NOINLINE static unsigned wh_tidy_counts(const unsigned *gap, unsigned g, unsigned h, unsigned rh, unsigned *k) {
    unsigned sum = 0, c = 0, nx = 0;
    int carry = 0, e;
    k[0] = 0;
    for (unsigned i = 0; i < g; i++) {
        unsigned m = wh_tidy_round((int)(gap[i] << 8) + carry, h, rh, &e);
        c += m; k[i + 1] = c; sum += (unsigned)(e < 0 ? -e : e);
        if (m == 0) { carry = e; nx++; }
        else carry = e < 0 ? -(int)(((unsigned)-e * (unsigned)WH_CARRY) >> 2) : (int)(((unsigned)e * (unsigned)WH_CARRY) >> 2);
    }
    if (nx > (unsigned)WH_EXTRAS) sum += nx * h;
    return ((sum >> 2) * rh) >> 10;
}
// Whistle 7: a subdivision's mark for h (fx, rh as wh_tidy_round has them). A gap over
// WH_ODD4096 of h from its nearest whole count (0 allowed) is odd, one over WH_NEAR4096 near; out: 1 for each odd gap
// and 2 for each two neighbours that are odd and odd, or odd and near (a sixteenth pair heard 9 + 6 q at h 16 q). 2
// or more (two odd gaps, or one beside a near one): h is twice the half pulse sung.
WH_NOINLINE static unsigned wh_tidy_odd(const unsigned *gap, unsigned g, unsigned h, unsigned rh) {
    unsigned nb = 0, prev = 0;
    int e;
    for (unsigned i = 0; i < g; i++) {
        wh_tidy_round((int)(gap[i] << 8), h, rh, &e);
        unsigned a = (unsigned)(e < 0 ? -e : e) << 12;                      // under 2^25: |e| <= h / 2
        unsigned lv = a > h * (unsigned)WH_ODD4096 ? 2u : a > h * (unsigned)WH_NEAR4096 ? 1u : 0u;
        nb += (lv == 2u ? 1u : 0u) + (lv != 0 && prev != 0 && lv + prev >= 3u ? 2u : 0u);
        prev = lv;
    }
    return nb;
}
// Whistle 7: after the search, the unit's own half pulses hu = 32, 16 and 8 q (8,192, 4,096,
// 2,048 fx; rh exactly 2^24 / hu), the largest first: three rounds. One is taken, with no stretch, when its mean
// error is WH_UNIT_LIM4096 a gap or less, it has under two odd gaps (wh_tidy_odd), its error in time (fx, summed) is
// at most 1.5 times the search's (e at h) and WH_UNIT_FX0 (any when the search found none, h 0), it is no finer than
// half the search's h (a slow even take is not counted in 1/16 notes), and its counts are not all multiples of 3 (a
// take at 2/3 of the unit's tempo, which the search stretches rightly; 0 is a multiple of 3, so a take whose counts
// are all 0, every note on the first one's count, is not made one word). Its counts in k[] (a count is under 2^10).
// Out: hu, or 0 with none; *eu its error (as wh_tidy_counts). The errors in time: e h / 4096, under 2^25.
WH_NOINLINE static unsigned wh_tidy_unit(const unsigned *gap, unsigned g, unsigned h, unsigned e, unsigned *k,
                                         unsigned *eu) {
    unsigned ea = ((e >> 4) * (h >> 4)) >> 4;
    for (unsigned j = 0; j < 3u; j++) {
        unsigned hu = 8192u >> j, rh = 2048u << j;
        unsigned x = wh_tidy_counts(gap, g, hu, rh, k);
        if (x > (unsigned)WH_UNIT_LIM4096 * g || wh_tidy_odd(gap, g, hu, rh) >= 2u) continue;
        unsigned xa = ((x >> 4) * (hu >> 4)) >> 4;
        if (h != 0 && (xa > ea + (ea >> 1) + (unsigned)WH_UNIT_FX0 || 2u * hu < h)) continue;
        unsigned all3 = 1;
        for (unsigned i = 0; i < g; i++) all3 = wh_tk_mod3(k[i + 1] - k[i]) == 0 ? all3 : 0u;
        if (all3) continue;
        *eu = x;
        return hu;
    }
    return 0;
}
// Least squares of the starts s[] on the counts k[] (with an intercept): the half pulse in fx; 0 when it cannot be
// (no spread, a falling line, or a quotient out of 1024..16383). s under 4096, n up to 64; k up to about 1,090 (the
// refined h may be as low as 1024 fx, 4 q: 4096 / 4 and half a count of each of 63 gaps' remainders, carried or
// not; three notes: 384), so
// skk <= 64 * 1090^2 (76 M) and sks <= 64 * 1090 * 4095 (286 M): every sum under 2^32.
WH_NOINLINE static unsigned wh_tidy_ls(const unsigned *k, const unsigned *s, unsigned n) {
    unsigned sk = 0, ss = 0, skk = 0, sks = 0;
    for (unsigned i = 0; i < n; i++) { sk += k[i]; ss += s[i]; skk += k[i] * k[i]; sks += k[i] * s[i]; }
    unsigned ah, al, bh, bl, ch, cl, dh, dl;
    wh_tk_mul(n, sks, &ah, &al); wh_tk_mul(sk, ss, &bh, &bl);         // num = n*sks - sk*ss
    wh_tk_mul(n, skk, &ch, &cl); wh_tk_mul(sk, sk, &dh, &dl);         // den = n*skk - sk*sk
    if (ah < bh || (ah == bh && al <= bl) || ch < dh || (ch == dh && cl <= dl)) return 0;
    unsigned nh = ah - bh - (al < bl ? 1u : 0u), nl = al - bl, eh = ch - dh - (cl < dl ? 1u : 0u), el = cl - dl;
    unsigned h = wh_tk_div2(nh, nl, eh, el);
    return h < 1024u || h > 16383u ? 0u : h;
}

// One round: the counts for h, then the least squares. Out: the new h, or 0.
WH_NOINLINE static unsigned wh_tidy_refine(WhTake *t, unsigned g, unsigned n, unsigned h) {
    if (h == 0) return 0;
    wh_tidy_counts(t->gap, g, h, wh_tk_div(1u << 24, h, 0), t->tk);
    return wh_tidy_ls(t->tk, t->js, n);
}

// floor(n / d) for a quotient under 2^14 (n < d * 2^14, d under 2^18): 14 rounds.
WH_NOINLINE static unsigned wh_tk_div14(unsigned n, unsigned d) {
    unsigned q = 0;
    for (int i = 13; i >= 0; i--) if (n >= (d << i)) { n -= d << i; q |= 1u << i; }
    return q;
}
static inline unsigned wh_tk_absd(unsigned a, unsigned b) { return a > b ? a - b : b - a; }
// Step 0, ornaments, on js/jl/jc[0..n-1] in place; out: the notes left. A note of `shrt` q or less joins a
// neighbour that touches it (a pause of `touch` q or less, or none), is at least twice as long and within
// WH_ORN_CENTS: the next note if it qualifies (it begins where the short one began), else the one before (it ends
// where the short one ended, or later); the longer note's cents stay. One pass from the first note: each note is
// judged with its neighbours as they stand then (the one before may have grown).
WH_NOINLINE static unsigned wh_tidy_ornaments(WhTake *t, unsigned n, unsigned touch, unsigned shrt) {
    unsigned w = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned s = t->js[i], l = t->jl[i], c = t->jc[i], r = t->jr[i];
        if (l <= shrt) {
            if (i + 1 < n && !t->jr[i + 1]) {                               // whistle 6: not across a re-attack
                unsigned s2 = t->js[i + 1], l2 = t->jl[i + 1];
                if ((int)s2 - (int)(s + l) <= (int)touch && l2 >= 2u * l && wh_tk_absd(c, t->jc[i + 1]) <= (unsigned)WH_ORN_CENTS) {
                    t->js[i + 1] = s; t->jl[i + 1] = s2 + l2 - s;           // a scoop
                    t->jr[i + 1] = (unsigned char)r;
                    continue;
                }
            }
            if (w != 0 && !r) {
                unsigned ps = t->js[w - 1], pl = t->jl[w - 1];
                if ((int)s - (int)(ps + pl) <= (int)touch && pl >= 2u * l && wh_tk_absd(c, t->jc[w - 1]) <= (unsigned)WH_ORN_CENTS) {
                    if (s + l > ps + pl) t->jl[w - 1] = s + l - ps;          // a tail
                    continue;
                }
            }
        }
        t->js[w] = s; t->jl[w] = l; t->jc[w] = c; t->jr[w] = (unsigned char)r; w++;
    }
    return w;
}
// A name after the tuning (o) and the scale's pull: wh_take_name of the cents less o, then the pull (wh_tidy_tune
// set the scale's steps).
static inline unsigned wh_tidy_name(const WhTake *t, unsigned cents, int o, unsigned root) {
    unsigned sharp, p = wh_take_name((unsigned)((int)cents - o), &sharp);
    return wh_tidy_pull(t, p, sharp, root);
}
// Step 1b, one name one note, on js/jl/jc in place; out: the notes left. Neighbours that touch and have the
// same name (wh_tidy_name) are one note from the first's start to the last's end, with the mean cents by length
// (rounded). One pass is enough: the cents that give one name are an interval, so the mean of a run keeps the
// run's name, and the next note is compared with it.
static inline void wh_tidy_put(WhTake *t, unsigned w, unsigned s, unsigned end, unsigned c1, unsigned k,
                               unsigned scl, unsigned sl, unsigned p) {
    t->jc[w] = k == 1u ? c1 : wh_tk_div14(scl + (sl >> 1), sl);
    t->js[w] = s; t->jl[w] = end - s; t->jp[w] = p;
}
WH_NOINLINE static unsigned wh_tidy_same(WhTake *t, unsigned n, int o, unsigned root, unsigned touch) {
    for (unsigned i = 0; i < n; i++) t->jp[i] = wh_tidy_name(t, t->jc[i], o, root);
    unsigned w = 0, s = t->js[0], end = s + t->jl[0], c1 = t->jc[0], sl = t->jl[0], scl = c1 * sl, k = 1, p = t->jp[0];
    for (unsigned i = 1; i < n; i++) {                  // the run s..end (k notes, name p) meets note i
        unsigned si = t->js[i], li = t->jl[i], ci = t->jc[i];
        if ((int)si - (int)end <= (int)touch && t->jp[i] == p && !t->jr[i]) {   // whistle 6: a re-attack stays apart
            if (si + li > end) end = si + li;
            sl += li; scl += ci * li; k++;
            continue;
        }
        wh_tidy_put(t, w++, s, end, c1, k, scl, sl, p);
        s = si; end = si + li; c1 = ci; sl = li; scl = ci * li; k = 1; p = t->jp[i];
    }
    wh_tidy_put(t, w++, s, end, c1, k, scl, sl, p);
    return w;
}

// Step 2, the choice. The scan's local least errors (a candidate no worse than its neighbours) within
// WH_WIDE4096 a gap of the least: the WH_TRIES of them with the least errors (a tie: the larger), each refined once
// (counts, least squares) and its error taken again on every gap, at the half pulse it now has. Out: the largest
// refined half pulse whose error is within WH_SLACK4096 a gap of the least refined error; 0 with none. (The
// candidates are 2% apart: a true half pulse that falls between two errs by up to 1% of each gap, as much as a wrong
// coarser one misfitting one gap; the refining takes that error away before the choice.)
WH_NOINLINE static unsigned wh_tidy_choose(WhTake *t, unsigned g, unsigned n, unsigned gs, unsigned j0, unsigned j1,
                                           unsigned emin) {
    unsigned fl[4] = { 0, 0, 0, 0 }, tj[WH_TRIES], c = 0, lim = emin + (unsigned)WH_WIDE4096 * gs;
    for (unsigned j = j0; j < j1; j++) {                                // the local least errors near the least
        unsigned e = t->cand[j];
        if (e <= lim && (j == j0 || t->cand[j - 1] >= e) && (j + 1 == j1 || t->cand[j + 1] >= e)) fl[j >> 5] |= 1u << (j & 31u);
    }
    for (unsigned r = 0; r < (unsigned)WH_TRIES; r++) {                 // the least of them in turn (a tie: the larger)
        unsigned bj = WH_CANDS, be = 0xffffffffu;
        for (unsigned j = j1; j-- > j0; )
            if (((fl[j >> 5] >> (j & 31u)) & 1u) && t->cand[j] < be) { be = t->cand[j]; bj = j; }
        if (bj == (unsigned)WH_CANDS) break;
        fl[bj >> 5] &= ~(1u << (bj & 31u)); tj[c++] = bj;
    }
    unsigned hs[WH_TRIES], es[WH_TRIES], best = 0xffffffffu, h = 0;
    for (unsigned i = 0; i < c; i++) {
        hs[i] = wh_tidy_refine(t, g, n, WH_HALF[tj[i]]);
        es[i] = hs[i] == 0 ? 0xffffffffu : wh_tidy_counts(t->gap, g, hs[i], wh_tk_div(1u << 24, hs[i], 0), t->tk);
        if (es[i] < best) best = es[i];
    }
    for (unsigned i = 0; i < c; i++)
        if (hs[i] != 0 && es[i] <= best + (unsigned)WH_SLACK4096 * g && hs[i] > h) h = hs[i];
    return h;
}

// A take of three notes. Its two gaps equal within 20% (the shorter 0.8 of the longer or more; counts 1, 1: the half pulse their mean, as
// the search gives for four even notes) or one twice the other within 15% (counts 1, 2 or 2, 1: the longer is the
// pulse); the counts doubled while the half pulse would be over the table's top (as the search does). Out: the
// counts in tk, the mean error in *e; returns the half pulse (fx, least squares), 0 for any other shape.
WH_NOINLINE static unsigned wh_tidy_three(WhTake *t, unsigned *e) {
    unsigned a = t->gap[0], b = t->gap[1], s = a < b ? a : b, l = a < b ? b : a, ka, kb, sh = 0, kr[3];
    if (l * 4u <= s * (unsigned)WH_EVEN_IN) { ka = 1; kb = 1; }
    else if (l * 10u >= s * (unsigned)WH_TWICE_LO && l * 10u <= s * (unsigned)WH_TWICE_HI) { ka = a < b ? 1u : 2u; kb = 3u - ka; }
    else return 0;
    while (sh < 8u && ((a + b) << 8) > ((ka + kb) * (unsigned)WH_HALF[WH_CANDS - 1]) << sh) sh++;
    t->tk[0] = 0; t->tk[1] = ka << sh; t->tk[2] = (ka + kb) << sh;
    unsigned h = wh_tidy_ls(t->tk, t->js, 3);
    if (h != 0) *e = wh_tidy_counts(t->gap, 2, h, wh_tk_div(1u << 24, h, 0), kr);
    return h;
}

// Step 2: a half pulse h (fx) on the unit's grid: within 1/200 of 8c q (the unit's 1/16 note times c) with a
// mean error of 0.02 or less (e: wh_tidy_counts over g gaps). Returns c; 0: not on the grid.
WH_NOINLINE static unsigned wh_tidy_grid(unsigned h, unsigned e, unsigned g) {
    unsigned c = (h + 1024u) >> 11, dc = c * 2048u > h ? c * 2048u - h : h - c * 2048u;
    if (c != 0 && (unsigned)WH_GRID_IN * dc <= h && e <= (unsigned)WH_GRID_ERR4096 * g) return c;
    return 0;
}
// An even take, every gap k half pulses (k > 1): returns k; else 0. Its true half pulse may be k h halved, which the
// search cannot see when k h is over the table's top (gaps of 128 q: h = 128/3 q is found before 32).
WH_NOINLINE static unsigned wh_tidy_even(const unsigned *k, unsigned g) {
    for (unsigned i = 1; i < g; i++)
        if (k[i + 1] - k[i] != k[1]) return 0;
    return k[1] > 1u ? k[1] : 0u;
}

// What wh_take_tidy did, for the page and the log.
enum { WH_TIDY_RAW = 0, WH_TIDY_FITTED = 1, WH_TIDY_NO_PULSE = 2, WH_TIDY_FEW = 3, WH_TIDY_LONG = 4 };
struct WhTidy {
    int offset;            // the tuning, cents (-50..45)
    unsigned how;          // WH_TIDY_RAW (tidy off), _FITTED, _NO_PULSE (sought, none steady), _FEW (under 3 notes),
                           // _LONG (steady, but its fitted starts would pass 32 bars: kept as heard)
    unsigned pulse_fx;     // the whistler's pulse (two half pulses) in q times 256; 0 when none was sought
    unsigned ratio100;     // fitted: the stretch, the unit's pulse over the whistler's, in hundredths (100: as heard)
    unsigned err1000;      // sought: the mean error of a gap against its half pulses, in thousandths
    unsigned t_units;      // fitted: the pulse's new length, 4, 8 or 16 units (on the unit's grid: 4c, see WH_GRID_IN)
    unsigned joined0;      // the notes step 0 joined to a neighbour (ornaments)
    unsigned joined1;      //       the notes step 1b joined (one name, one note)
    unsigned root;         // the root of the tuning and of step 1b: with `auto` and three notes or more after
                           // step 0 the root found (the pack writes it to the piece's root), else the root given
    unsigned found;        // 1 when `auto` searched the root (three notes or more), else 0
    unsigned touch_q;      //       35 ms and 160 ms in q at the take's tempo
    unsigned short_q;
    unsigned n;            // the words made
    unsigned loop;         // the piece's loop, units
};

// Steps 0, 1, 1b and 2 to 4, on the kept notes (st, ln, ct, tk_n; finish the take
// and hand it the tempo first). In: the piece's scale (0..6; else 0) and root (0..11; else 0), for the tuning and
// step 1b; tidy (0: steps 2 and 3 are skipped; steps 0 and 1b are always done). With `auto` step 1 is
// wh_tidy_key: with three notes or more after step 0 it finds the root too (rep->root, rep->found 1: the pack writes
// it to the piece's root); with one or two the root given stays; step 1b pulls as major with that root. Out: the
// words, in the order of their starts, into out[64] (what wh_edit_take takes: pitch 36..108, start under loop * 4,
// length 1..4096 - start); the report; the count of words (0: none, the piece stays). The notes as heard are not
// changed.
static inline unsigned wh_take_tidy(WhTake *t, unsigned scale, unsigned root, unsigned tidy, unsigned *out,
                                    WhTidy *rep) {
    unsigned n = t->tk_n < (unsigned)WH_NOTES_MOST ? t->tk_n : (unsigned)WH_NOTES_MOST;
    rep->offset = 0; rep->how = WH_TIDY_RAW; rep->pulse_fx = 0; rep->ratio100 = 100; rep->err1000 = 0;
    rep->t_units = 0; rep->joined0 = 0; rep->joined1 = 0; rep->n = 0; rep->loop = WH_BAR;
    if (scale >= (unsigned)WH_SCALES) scale = 0;
    if (root > 11u) root = 0;
    rep->root = root; rep->found = 0;
    unsigned q14 = t->q14;
    if (q14 < (unsigned)(WH_PERIOD_400 >> 4) * 3u || q14 > (unsigned)(WH_PERIOD_20 >> 4) * 3u) q14 = (WH_PERIOD_120 >> 4) * 3u;
    unsigned touch = wh_tk_div((unsigned)WH_TOUCH_S14 + (q14 >> 1), q14, 0);  // to the nearest q
    unsigned shrt = wh_tk_div((unsigned)WH_SHORT_S14 + (q14 >> 1), q14, 0);
    rep->touch_q = touch; rep->short_q = shrt;
    if (n == 0) return 0;
    for (unsigned i = 0; i < n; i++) { t->js[i] = t->st[i]; t->jl[i] = t->ln[i]; t->jc[i] = t->ct[i]; t->jr[i] = t->ra[i]; }
    unsigned n0 = wh_tidy_ornaments(t, n, touch, shrt);                     // step 0
    rep->joined0 = n - n0;
    int o;                                                                  // step 1
    if (scale == (unsigned)WH_SCALE_AUTO) {                                 // the key found
        unsigned found = n0 >= 3u ? 1u : 0u;
        wh_tidy_steps(t, scale);
        o = wh_tidy_key(t, n0, found ? 0u : root, found ? 11u : root, &root);
        rep->root = root; rep->found = found;
    } else {
        o = wh_tidy_tune(t, n0, scale, root);
    }
    rep->offset = o;
    n = wh_tidy_same(t, n0, o, root, touch);                                // step 1b
    rep->joined1 = n0 - n;
    for (unsigned i = 0; i < n; i++) { t->ts[i] = t->js[i]; t->tl[i] = t->jl[i]; }
    unsigned fitted = 0, half_q = 0;                                        // the new half pulse, q
    if (tidy) {
        rep->how = WH_TIDY_FEW;
        if (n >= (unsigned)WH_FIT_NOTES) {                                  // step 2
            unsigned g = n - 1, h = 0, e = 0, hw = 0, lim = (unsigned)WH_ERR4096 * g;   // hw: the search's half
            rep->how = WH_TIDY_NO_PULSE;                                    // pulse when the unit's own is taken
            for (unsigned i = 0; i < g; i++) {
                unsigned d = t->js[i + 1] - t->js[i];
                t->gap[i] = d; t->gfx[i] = d << 8;
            }
            if (n == 3u) h = wh_tidy_three(t, &e);                         // by its shape
            else {
                unsigned m = wh_tidy_median(t->gap, g), lo = (m * 341u) >> 3, hi = m * 333u, j0 = 0, j1 = 0;
                for (unsigned j = 0; j < (unsigned)WH_CANDS; j++) {         // h in m/6 .. 1.3 m (fx): j0 .. j1 - 1
                    if (WH_HALF[j] < lo) j0 = j + 1;
                    if (WH_HALF[j] <= hi) j1 = j + 1;
                }
                if (j1 > j0) {                                              // at most WH_WINDOW candidates
                    unsigned gs = g < (unsigned)WH_SCAN_GAPS ? g : (unsigned)WH_SCAN_GAPS;
                    h = wh_tidy_choose(t, g, n, gs, j0, j1, wh_tidy_scan(t, gs, j0, j1 - 1));
                }
                h = wh_tidy_refine(t, g, n, h);                             // two more rounds: counts, least squares
                h = wh_tidy_refine(t, g, n, h);
                if (h != 0) {
                    unsigned rh = wh_tk_div(1u << 24, h, 0);
                    e = wh_tidy_counts(t->gap, g, h, rh, t->tk);
                    if (h >= 2048u && wh_tidy_odd(t->gap, g, h, rh) >= 2u) {   // whistle 7: a subdivision; half the
                        unsigned h2 = wh_tidy_refine(t, g, n, wh_tidy_refine(t, g, n, h >> 1));   // pulse (two rounds)
                        unsigned e2 = h2 != 0 ? wh_tidy_counts(t->gap, g, h2, wh_tk_div(1u << 24, h2, 0), t->tk) : 0u;
                        if (h2 != 0 && e2 <= lim) { h = h2; e = e2; } else h = 0;              // or no pulse
                    }
                }
                // whistle 7: the unit's own half pulse, kept as it is when it fits; gfx[] (the gaps times 256, which
                // only the scan reads) takes its counts
                unsigned eu, hu = wh_tidy_unit(t->gap, g, h, e, t->gfx, &eu);
                if (hu != 0) { hw = h != 0 ? h : hu; h = hu; e = eu; for (unsigned i = 0; i < n; i++) t->tk[i] = t->gfx[i]; }
            }
            if (h != 0) {
                rep->pulse_fx = 2u * (hw != 0 ? hw : h);                    // the whistler's pulse
                rep->err1000 = wh_tk_div(e * 125u, 512u * g, 0);           // e / (4096 g) * 1000
                if (n == 3u || hw != 0 || e <= lim) {
                    unsigned c = wh_tidy_grid(h, e, g), k1 = c ? 0u : wh_tidy_even(t->tk, g);
                    if (k1 != 0) {                                          // even: its gap halved to the table, on the grid?
                        unsigned hh = h * k1, sh = 0;
                        while (sh < 8u && hh > (unsigned)WH_HALF[WH_CANDS - 1]) { hh >>= 1; sh++; }
                        c = wh_tidy_grid(hh, e, g);
                        if (c != 0) { h = hh; rep->pulse_fx = 2u * h; for (unsigned i = 0; i < n; i++) t->tk[i] = i << sh; }
                    }
                    if (c != 0) half_q = 8u * c;                            // on the unit's own grid: kept
                    else half_q = h < (unsigned)WH_T4_FX ? 8u : h < (unsigned)WH_T8_FX ? 16u : 32u;
                    if (t->tk[n - 1] * half_q >= (unsigned)WH_Q_MOST) {     // past 32 bars: kept as heard
                        rep->how = WH_TIDY_LONG; half_q = 0;
                    } else {
                        unsigned ratio16 = wh_tk_div(half_q << 24, h, 0);   // the new half pulse over h, times 2^16
                        fitted = 1;
                        rep->how = WH_TIDY_FITTED; rep->t_units = half_q >> 1;
                        rep->ratio100 = wh_tk_div(half_q * 25600u + (h >> 1), h, 0);
                        unsigned w = 0;                                     // whistle 7: notes on one count are one
                        for (unsigned i = 0; i < n; i++) {                  // note, with the longer's cents and length
                            if (w != 0 && t->tk[i] == t->tk[w - 1]) {       // (tk, jl, jc; js, jp, jr are not read
                                if (t->jl[i] > t->jl[w - 1]) { t->jl[w - 1] = t->jl[i]; t->jc[w - 1] = t->jc[i]; }
                                continue;                                   // after this)
                            }
                            t->tk[w] = t->tk[i]; t->jl[w] = t->jl[i]; t->jc[w] = t->jc[i]; w++;
                        }
                        n = w;
                        for (unsigned i = 0; i < n; i++) {
                            t->ts[i] = t->tk[i] * half_q;
                            t->tl[i] = (t->jl[i] * ratio16 + 0x8000u) >> 16;
                            if (t->tl[i] < 1u) t->tl[i] = 1;
                        }
                    }
                }
            }
        }
        for (unsigned i = 0; i + 1 < n; i++) {                              // step 3: lengths run on (WH_RUNON_Q)
            unsigned end = t->ts[i] + t->tl[i], next = t->ts[i + 1];
            if (end + (unsigned)WH_RUNON_Q >= next) t->tl[i] = next > t->ts[i] ? next - t->ts[i] : 1u;
        }
        if (fitted) {                                                       // the last end to its nearest half pulse
            unsigned i = n - 1;
            unsigned end = wh_tk_div(t->ts[i] + t->tl[i] + (half_q >> 1), half_q, 0) * half_q;
            t->tl[i] = end > t->ts[i] + half_q ? end - t->ts[i] : half_q;
        }
    }
    unsigned c = 0, top = 0;                                                // step 4
    for (unsigned i = 0; i < n; i++) {
        unsigned s = t->ts[i], l = t->tl[i], sharp;
        if (s >= (unsigned)WH_Q_MOST) continue;
        if (l > (unsigned)WH_Q_MOST - s) l = WH_Q_MOST - s;
        if (l < 1u) l = 1;
        unsigned x = (unsigned)((int)t->jc[i] - o), p = wh_take_name(x, &sharp);
        out[c++] = wh_note(s, l, p, sharp);
        if (s + l > top) top = s + l;
    }
    unsigned loop = ((top + 127u) >> 7) << 5;
    rep->loop = loop < (unsigned)WH_BAR ? (unsigned)WH_BAR : loop > (unsigned)WH_UNITS_MOST ? (unsigned)WH_UNITS_MOST : loop;
    rep->n = c;
    return c;
}
