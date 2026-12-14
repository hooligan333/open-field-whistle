// whistle: the pitch tracker. Portable, freestanding C++ (gnu++11 and c++17):
// no library, no / or %, no float, no 64-bit type, no constructor, no recursion, no allocation. Every array lives in
// the caller's WhTrack (the audio stage has 1 KiB of stack); all-zero bytes followed by wh_track_reset is a valid start.
// The right shift of a negative int32_t is relied on to be arithmetic (checked in wh_types.h and by the tests).
//
// Method: the difference function of YIN on three bands (44,100, 11,025 and 2,756.25 Hz), each a snapshot cut to 11
// bits (175 samples in bands 0 and 1, 110 in band 2; steps 2 to 5 use the newest 110). A round of 16 blocks: blocks
// 0-4 band 0's job, 5-9 band 1's, 10-14 band 2's, block 15 writes the answer. A job's blocks 0-3 do 10, 12, 12, 12 lags of
// the difference function; its block 4 finds the dip, and in bands 0 and 1 at lags of 23 or more takes d again
// over WH_W2 = 128 samples around it before the step between the samples.
//
// Host hooks (empty on the unit): WH_ASSERT(c) for the bounds, WH_COUNT_SQ(n) for the squared
// differences, WH_COUNT_SNAP(n) for the snapshot copies.
#pragma once
#include "wh_types.h"
#include "wh_tables.h"

#ifndef WH_ASSERT
#define WH_ASSERT(c) ((void)0)
#endif
#ifndef WH_COUNT_SQ
#define WH_COUNT_SQ(n) ((void)0)
#endif
#ifndef WH_COUNT_SNAP
#define WH_COUNT_SNAP(n) ((void)0)
#endif
#ifndef WH_TRACE
#define WH_TRACE(k, why) ((void)0)   // host only: why band k answered as it did, WH_WHY_*
#endif
#ifndef WH_TRACE_XSUB
#define WH_TRACE_XSUB(k, m, over) ((void)0)   // host only: wh_xsub's least margin of the dips at tau * i / m over clar
#endif

enum {
    WH_W = 64,             // the window of the difference function
    WH_LMAX = 46,          // the largest lag computed
    WH_N = 110,            // WH_W + WH_LMAX: the part of the snapshot steps 2 to 5 use (its newest)
    WH_LMIN = 10,          // the first lag searched
    WH_W2 = 128,           // the longer window between the samples, bands 0 and 1
    WH_N2 = 175,           // WH_W2 + WH_LMAX + 1: the whole snapshot of bands 0 and 1
    WH_S0 = WH_N2 - WH_N,  // where the newest 110 begin in the snapshot
    WH_W2_MIN = 23,        // the longer window is used when tau0 >= 23 (the short window holds under 3 periods)
    WH_W2_LAGS = 5,        // tau0-2..tau0+2, the smallest of the middle three becomes tau0 (wh_pick asserts 5)
    WH_W2_ON = 1,          // 1; set to 0 only by the mutation tests: the longer window off
    WH_RING01 = 256,       // the rings of bands 0 and 1 (powers of two)
    WH_RING2 = 128,        // the ring of band 2
    WH_LAGS = 12,          // lags of step 3 a block in a job's blocks 1 to 3 (block 4 has the longer window)
    WH_LAGS0 = 10,         // and in its block 0, which also takes the snapshot (10 + 3 * 12 = 46)
    WH_THR16 = 4,          // TUNE 2..4: the dip is under THR16/16 of the running mean (0.25)
    WH_GUARD256 = 26,      // TUNE 26..90: the guard against the octave below, 0.10 in 256ths
    WH_UP256 = 38,         // the guard against the octave above, 0.15 in 256ths (an addition to the method)
    WH_UP_ON = 1,          // 1; 0 gives the method without this guard
    WH_GATE4 = 10,         // TUNE 8..16: voiced when 4 * level > WH_GATE4 * floor (2.5: 8 dB over the room)
    WH_WARM = 8,           // rounds after a reset that only learn the room ...
    WH_WARM_TONE_ON = 1,   // ... 1: but a pitch found in two rounds in a row, within WH_WARM_PAIR cents, in them or in
                           // the WH_WARM_MORE rounds after them is a tone, not the room: the floor goes under it and the
                           // round is gated (a note sounding from the reset is heard). 0: the mutation tests
    WH_WARM_PAIR = 60,     // cents
    WH_WARM_MORE = 2,      // rounds
    WH_WARM_CAP = 5,       // the floor at most the tone's level >> 5 (30 dB under it)
    WH_CENTS_LO = 3500,    // pitches outside 3500..11000 cents are "no pitch"
    WH_CENTS_HI = 11000,
    WH_GUARD_ON = 1,       // 1; set to 0 only by the mutation tests
    WH_GATE_ON = 1         // 1; set to 0 only by the mutation tests
};
// Whistle 3: the hold, and (a) the cross-band check
enum {
    WH_HOLD_ON = 1,        // 1: the hold (a frame near the last voiced answer is voiced more easily); 0: the mutation tests
    WH_HOLD_TOL = 60,      // cents: "near" the last voiced answer
    WH_HOLD_AGE = 3,       // the hold lives this many frames after the last voiced answer (it bridges 2 unvoiced frames)
    WH_THR16_HOLD = 6,     // a held frame's dip: under 6/16 of the running mean (0.375; strict: WH_THR16)
    WH_GATE4_HOLD = 6,     // a held frame's gate: 4 * level > 6 * floor (1.5: 3.5 dB over the room; strict: WH_GATE4)
    WH_XB_ON = 1,          // 1: the cross-band check at block 15; 0: the mutation tests
    WH_XB_TOL = 90,        // cents: the band below's pitch this near f/2, f/3 or f/4 of the band above's (h3 measures flat)
    WH_XB_CLEAN = 24,      // ... and the band above's dip not clean: its clarity at least this (0.094) ...
    WH_XB_SLACK = 32,      // ... and the candidate's clarity under the band above's plus this (f/3, f/4) ...
    WH_XB_SLACK2 = 0,      // ... or plus this (f/2: the band below's own error is as likely, a period doubled) ...
    WH_XB_SUB = 24,        // ... and in the band below, the dips at tau * i / m (i < m) all at least this (0.094) over the
                           // dip at tau, measured between the samples: the band below is not periodic at f itself ...
    WH_XB_SUB3 = 32,       // ... for f/3 this (0.125): at lags of 3 to 5 samples the estimate is rough, a whistle reaches 31
    WH_LP = 7,             // the front end's low-pass shift (corner about 55 Hz) ...
    WH_LP_WHISTLE = 4,     // ... in WH_MODE_WHISTLE (corner about 440 Hz)
    WH_LEND1_WHISTLE = 27, // WH_MODE_WHISTLE: band 1 searches lags 10..27 (408 Hz and up) ...
    WH_LO_WHISTLE = 6750   // ... and answers nothing under 6750 cents (400 Hz)
};
// The range modes (wh_track_mode). The mode survives wh_track_reset; all-zero bytes are WH_MODE_ANY; a value other
// than WH_MODE_WHISTLE is any (whistle 5: whistle 3 and 4's mode voice, 2, is gone).
enum {
    WH_WIN = 4,            // blocks a window (5.8 ms; the round's 16 blocks hold 4, ending at its blocks 3, 7, 11, 15)
    WH_REA_ON = 1,         // 1: (a) a re-attack is flagged in the frame (WhFrame.rea); 0: the mutation tests
    WH_DIP5 = 3,           // a dip: a window's level under 3/5 (0.6) of the reference ...
    WH_DIP5_DARK = 4,      // ... or under 4/5 (0.8) when it is also darker (brightness under 7/8 of the reference's)
    WH_DIP_MIN = 2,        // windows: a dip this long or longer may end in a re-attack ...
    WH_DIP_LONG = 24,      // ... and one this long (139 ms) is no dip but a new level: the reference starts again
    WH_OPEN4 = 6,          // a re-attack opens: its level at least 6/4 (3.5 dB) of the lower of the two windows before it
                           // (a 3 ms opening may straddle two), and open: at
                           // least 4/5 of the reference or as bright as it; with evidence of articulation, one of:
    WH_ART_ON = 1,         // (1; 0: the mutation tests, a fast opening alone suffices)
    WH_DARK4 = 2,          //   a dark closure: a window of the dip under 2/4 of the reference's brightness (3/4: a room 6 dB
                           //   under a 9 dB dip darkens it, N15);
    WH_BURST4 = 5,         //   a bright burst: the opening window or the one before it over 5/4 of the reference's
                           //   brightness and of the dip's first window's (a burst brightens, a closure may be airy);
    WH_DEEP4 = 1,          //   a fast drop: from 0.8 of the reference to under 1/4 of it (12 dB) in the dip's first window
                           //   (a reverberant waver's dips fall from lower) ...
    WH_HEARD2 = 2,         //   ... and still heard: over 2 times the windows' floor (the room)
    WH_SOUND4 = 4,         // and the reference (a sound) at least 4 times (12 dB) the windows' floor (the room)
    WH_RISE_ON = 1,        // 1: (b) the bands' rises are computed (WhFrame.rage); 0: the mutation tests (none is seen)
    WH_RISE_SHIFT = 3      // (b) a band's tail moves 1/8 of the way to the round before's level a round, up and down
};
// The range modes (wh_track_mode). The mode survives wh_track_reset; all-zero bytes are WH_MODE_ANY; a value other
// than WH_MODE_WHISTLE is any (whistle 5: the mode voice of whistles 3 and 4 is gone).
enum { WH_MODE_ANY = 0, WH_MODE_WHISTLE = 1 };
enum { WH_WHY_VOICED, WH_WHY_SILENT, WH_WHY_NODIP, WH_WHY_PAST, WH_WHY_ABOVE, WH_WHY_RANGE, WH_WHY_WARM, WH_WHY_GATE,
       WH_WHY_OFF };

struct WhFrame {            // one answer, every 16 blocks (23.2 ms)
    uint16_t seq;           // counts answers, wraps
    uint8_t  voiced;        // 1: a pitch was found
    uint8_t  band;          // 0 high, 1 mid, 2 low: where it was found; unvoiced: the band of level
    uint16_t cents;         // 100 * MIDI note number (A4 = 440 Hz = 6900); valid when voiced
    uint16_t clarity;       // depth of the dip, 0 (perfect) .. 256 (none)
    uint32_t level;         // the level of the band that answered; unvoiced: that of the band that answered last (0 before)
    uint32_t floor;         // whistle 3: the room, the floor of the band whose level this is (0 before)
    uint8_t  rea;           // whistle 6: 0, or a re-attack in this frame's round: 1 + its window (0..3), the attack
                            // in the round's blocks 4 (rea - 1) .. 4 (rea - 1) + 3
    uint8_t  rdip;          // with rea: the closure before it, in windows (2..63)
    uint8_t  rage;          // whistle 6: rounds since the band of this answer rose (0: in this round; 255 at most)
    uint8_t  pad;
};

struct WhBand {
    uint32_t floor;         // the room's level
    uint8_t  pos;           // where the next sample goes in the band's ring
    uint8_t  warm;          // rounds seen since the reset, up to WH_WARM
    uint8_t  voiced;        // this round's answer
    uint8_t  near;          // whistle 3: this round's pitch is within WH_HOLD_TOL of the hold (the last voiced answer)
    uint16_t cents, clarity;
    uint32_t level;
    uint16_t pc;            // in the warm rounds: the last round's pitch when one was found, else 0
    uint8_t  xm;            // cross-band check: 2, 3 or 4 when this band hears f/m of the band above's f this round (wh_xcand) ...
    uint8_t  xg;            // ... 1 when that candidate passes this band's gate ...
    uint16_t xc, xcl;       // ... its cents and clarity
    uint32_t rtl, rlv;      // whistle 6: the rise's tail of the band's level, the round before's level ...
    uint8_t  rage;          // ... rounds since the band rose (255 at most)
    uint8_t  pad1;
    uint16_t pad2;
};

struct WhTrack {
    int32_t  r01[2][WH_RING01];  // the rings of bands 0 and 1: ring[pos - 1] the newest
    int32_t  r2[WH_RING2];       // the ring of band 2
    WhBand   b[3];
    int32_t  lp;            // the low-pass whose difference removes offset and rumble
    uint32_t i1[2], i2[2], z1[2], z2[2];   // the two decimators (wrap by design)
    uint8_t  ph[2];         // their phase 0..3
    uint8_t  step;          // the block of the round, 0..15
    uint8_t  lag;           // the next lag of the job
    uint8_t  live;          // 1: the job's snapshot holds a signal
    uint8_t  sh;            // its shift
    uint16_t seq;
    uint8_t  lastb;         // the band of the last voiced answer ...
    uint8_t  heard;         // ... 1 once there was one
    uint8_t  tone_ok;       // 1: the warm-tone rule may fire (wh_track_tone_ok; 1 after a reset)
    uint8_t  pad3;
    uint32_t lev;           // the job's level
    int16_t  s[WH_N2];      // the job's snapshot, s[0] the oldest; band 2 fills only s[WH_S0..]
    uint32_t d[WH_LMAX + 1];
    uint32_t S[WH_LMAX + 1];
    uint32_t e[5];          // d over WH_W2 samples at the lags around tau0
    uint16_t hc;            // whistle 3, the hold: the cents of the last voiced answer (0: none) ...
    uint8_t  hage;          // ... answers since it (0: the last answer was voiced)
    uint8_t  mode;          // WH_MODE_*: kept by wh_track_reset (wh_track_mode sets it)
    // whistle 6 (re-attack): the window's sums so far (wh_front adds a block's; wh_window reads them) ...
    uint32_t wsa, wsd, wmd; // ... of |y|, of the steps |y[n] - y[n-1]|, the largest step ...
    int32_t  yp;            // the last y (a step across blocks)
    // ... (a) the re-attack: the reference level (a window's sum of |y|) and brightness of the sound now; the
    // brightnesses in 4096ths (16 times wh_ratio256's 256ths, whistle 7: at most 4096, so 16 bits)
    uint32_t lref, lprev, lprev2, wfl;   // the reference, the last two windows' levels, the windows' floor (the room)
    uint16_t bref, bprev;   // ... the reference brightness, the last window's ...
    uint16_t bdip, pad7;    // ... the dip's first window's
    uint8_t  dipn;          // windows in the dip now (0: none), up to WH_DIP_LONG
    uint8_t  dev;           // the dip's evidence: 1 a dark window, 2 a fast drop deep and heard
    uint8_t  rea, rdip;     // this round's re-attack, as WhFrame's (written with the answer, then cleared)
};

static inline void wh_track_reset(WhTrack *t) {
    for (int i = 0; i < WH_RING01; i++) { t->r01[0][i] = 0; t->r01[1][i] = 0; }
    for (int i = 0; i < WH_RING2; i++) t->r2[i] = 0;
    for (int k = 0; k < 3; k++) {
        WhBand *b = &t->b[k];
        b->floor = 0; b->pos = 0; b->warm = 0; b->voiced = 0; b->near = 0;
        b->pc = 0; b->xm = 0; b->xg = 0; b->xc = 0; b->xcl = 256;
        b->cents = 0; b->clarity = 0; b->level = 0;
        b->rtl = 0; b->rlv = 0; b->rage = 255; b->pad1 = 0; b->pad2 = 0;
    }
    t->lp = 0;
    for (int k = 0; k < 2; k++) { t->i1[k] = 0; t->i2[k] = 0; t->z1[k] = 0; t->z2[k] = 0; t->ph[k] = 0; }
    t->step = 0; t->lag = 1; t->live = 0; t->sh = 0; t->seq = 0; t->lev = 0; t->lastb = 0; t->heard = 0; t->tone_ok = 1; t->pad3 = 0;
    t->d[0] = 0; t->S[0] = 0;
    t->hc = 0; t->hage = 255;
    t->wsa = 0; t->wsd = 0; t->wmd = 0; t->yp = 0;
    t->lref = 0; t->lprev = 0; t->lprev2 = 0; t->wfl = 0; t->bref = 0; t->dipn = 0; t->dev = 0; t->rea = 0; t->rdip = 0;
    t->bprev = 0; t->bdip = 0; t->pad7 = 0;
    if (t->mode > WH_MODE_WHISTLE) t->mode = WH_MODE_ANY;   // the mode is kept (all-zero bytes: WH_MODE_ANY)
}


// Whistle 3: the range mode, said once an arming (before or after wh_track_reset; the reset keeps it). WH_MODE_ANY (the
// default): bands 0, 1, 2. WH_MODE_WHISTLE: bands 0 and 1, nothing under 400 Hz, the front end's high-pass at about
// 440 Hz. Any other value is WH_MODE_ANY. A band that is off does no work (its five blocks of the round only feed its ring).
static inline void wh_track_mode(WhTrack *t, int m) {
    t->mode = (uint8_t)(m == WH_MODE_WHISTLE ? m : WH_MODE_ANY);
}
// 1 when band k is on in the mode
static inline int wh_band_on(const WhTrack *t, int k) {
    return (t->mode != WH_MODE_WHISTLE) | (k < 2);
}

// floor(256 * num / den) clamped to 256, by a shift-subtract loop. den > 0, num and den under 2^31.
static inline uint32_t wh_ratio256(uint32_t num, uint32_t den) {
    if (num >= den) return 256;
    uint32_t r = num, q = 0;
    for (int i = 0; i < 8; i++) {
        r <<= 1; q <<= 1;
        if (r >= den) { r -= den; q |= 1; }
    }
    return q;
}

// The offset between samples in 1/32 sample: round(16 * n / den) clamped to 16, for den > 0, n >= 0, both under
// 2^26 (the a, b, c of step 6 are under 2^24). The caller gives the sign.
static inline int32_t wh_off32(uint32_t n, uint32_t den) {
    if (n >= den) return 16;
    uint32_t r = n, q = 0;
    for (int i = 0; i < 5; i++) {
        r <<= 1; q <<= 1;
        if (r >= den) { r -= den; q |= 1; }
    }
    return (int32_t)((q + 1) >> 1);
}

// The offset of step 6 from a = d[tau0-1], b = d[tau0], c = d[tau0+1]: (a - c) / (2 (a - 2b + c)) in 1/32 sample,
// -16..16; 0 when the three do not make a dip.
static inline int32_t wh_offset(uint32_t a, uint32_t b, uint32_t c) {
    int32_t num = (int32_t)a - (int32_t)c;
    int32_t den = (int32_t)a - 2 * (int32_t)b + (int32_t)c;
    if (den <= 0) return 0;
    if (num >= 0) return wh_off32((uint32_t)num, (uint32_t)den);
    return -wh_off32((uint32_t)-num, (uint32_t)den);
}

// d'(tau) in 256ths, clamped to 256
static inline uint32_t wh_dn(const WhTrack *t, int tau) {
    if (t->S[tau] == 0) return 256;
    return wh_ratio256(t->d[tau] * (uint32_t)tau, t->S[tau]);
}

static inline int32_t *wh_ring(WhTrack *t, int k) { return k < 2 ? t->r01[k] : t->r2; }

static inline void wh_push(WhTrack *t, int k, int32_t v) {
    WhBand *b = &t->b[k];
    unsigned mask = k < 2 ? WH_RING01 - 1 : WH_RING2 - 1;
    wh_ring(t, k)[b->pos] = v;
    b->pos = (uint8_t)((b->pos + 1) & mask);
}

// Steps 1 and 2: the snapshot and the level. Bands 0 and 1 take their newest WH_N2 samples, band 2 its newest WH_N;
// the newest WH_N always end at s[WH_N2 - 1]. The shift is set by the largest of all the samples taken.
static inline void wh_snap(WhTrack *t, int band) {
    const int32_t *r = wh_ring(t, band);
    unsigned mask = band < 2 ? WH_RING01 - 1 : WH_RING2 - 1;
    int n0 = band < 2 ? 0 : WH_S0;
    unsigned k = (unsigned)(t->b[band].pos - (WH_N2 - n0)) & mask;
    uint32_t m = 0;
    for (int n = n0; n < WH_N2; n++) {
        int32_t v = r[(k + n - n0) & mask];
        uint32_t a = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
        if (a > m) m = a;
    }
    t->lag = 1; t->S[0] = 0; t->d[0] = 0;
    if (m < 16) { t->live = 0; t->lev = 0; t->sh = 0; return; }
    int sh = 0;
    while ((m >> sh) > 1023) sh++;
    for (int n = n0; n < WH_N2; n++) t->s[n] = (int16_t)(r[(k + n - n0) & mask] >> sh);
    WH_COUNT_SNAP(WH_N2 - n0);
    uint32_t sum = 0;
    for (int n = WH_S0 + 8; n < WH_N2; n++) {
        int32_t e = t->s[n] - t->s[n - 8];
        sum += (uint32_t)(e < 0 ? -e : e);
    }
    t->lev = sum > (0xFFFFFFFFu >> sh) ? 0xFFFFFFFFu : sum << sh;
    t->sh = (uint8_t)sh; t->live = 1;
}

// Step 3 for at most WH_LAGS lags.
static inline void wh_lags(WhTrack *t) {
    int tau = t->lag, end = tau + (tau == 1 ? WH_LAGS0 : WH_LAGS);
    if (end > WH_LMAX + 1) end = WH_LMAX + 1;
    for (; tau < end; tau++) {
        uint32_t acc = 0;
        const int16_t *p = t->s + WH_S0, *q = t->s + WH_S0 + tau;
        for (int j = 0; j < WH_W; j++) {
            int32_t e = p[j] - q[j];
            WH_ASSERT(e < 2048 && e > -2048);
            int16_t h = (int16_t)e;                    // 16 by 16 bits: the Blackfin's one-cycle multiply
            acc += (uint32_t)((int32_t)h * (int32_t)h);
        }
        WH_COUNT_SQ(WH_W);
        WH_ASSERT(acc < (1u << 28));
        t->d[tau] = acc >> 4;
        t->S[tau] = t->S[tau - 1] + t->d[tau];
        WH_ASSERT(t->S[tau] < (1u << 30));
    }
    t->lag = (uint8_t)tau;
}

// d over WH_W2 samples (shifted by 5, so on the scale of d) for n lags from lo, into e[at..at+n-1]. The bounds: a
// difference under 2^11, a square under 2^22, the sum of 128 under 2^29.
static inline void wh_long(WhTrack *t, int lo, int n, int at) {
    WH_ASSERT(at >= 0 && at + n <= 5);
    for (int i = 0; i < n; i++) {
        uint32_t acc = 0;
        const int16_t *p = t->s, *q = t->s + lo + i;
        WH_ASSERT(lo + i >= 1 && lo + i + WH_W2 <= WH_N2);
        for (int j = 0; j < WH_W2; j++) {
            int32_t e = p[j] - q[j];
            WH_ASSERT(e < 2048 && e > -2048);
            int16_t h = (int16_t)e;
            acc += (uint32_t)((int32_t)h * (int32_t)h);
        }
        WH_COUNT_SQ(WH_W2);
        WH_ASSERT(acc < (1u << 29));
        t->e[at + i] = acc >> 5;
    }
}

// Whistle 3, the hold: the lag of band k nearest the hold's pitch (a binary search of the cents table, which falls as the
// lag grows: 6 steps), then the smallest d of that lag and its two neighbours inside WH_LMIN..lend; returned when its
// dip is under WH_THR16_HOLD / 16 of the running mean, else 0. About 60 operations.
static inline int wh_hold_lag(const WhTrack *t, int k, int lend) {
    const uint32_t *d = t->d;
    int32_t want = (int32_t)t->hc + 2400 * k;
    int lo = WH_LMIN, hi = WH_LMAX - 1;
    while (lo < hi) {   // the integer lags 10..45: 6 steps
        int mid = (lo + hi) >> 1;
        if ((int32_t)WH_CENTS[32 * mid - WH_L32_MIN] > want) lo = mid + 1; else hi = mid;
    }
    if (lo > WH_LMIN && (int32_t)WH_CENTS[32 * (lo - 1) - WH_L32_MIN] - want < want - (int32_t)WH_CENTS[32 * lo - WH_L32_MIN]) lo--;
    int best = 0;
    for (int x = lo - 1; x <= lo + 1; x++)
        if (x >= WH_LMIN && x <= lend && (!best || d[x] < d[best])) best = x;
    if (best && d[best] * (uint32_t)best < (t->S[best] >> 4) * WH_THR16_HOLD) return best;
    return 0;
}

// The cross-band check, the sub-lag test: band k's d at the lags tau * i / m (i = 1 .. m - 1; for m = 4 the lag tau / 2 first,
// where a period of half the length would show), each at its least between the samples (a parabola through the
// smallest d of three), lies WH_XB_SUB (f/3: WH_XB_SUB3) over d(tau) on the scale of d' at tau: the band is not
// periodic at the shorter period. *left counts the lags the call may still test (wh_xcand: 3 a frame); a test cut
// short by it fails. About 170 instructions a lag (two wh_ratio256).
static inline int wh_subok(const WhTrack *t, int k, int tau, int32_t l32, int m, int *left) {
    static const uint8_t ord[3][3] = { { 1, 0, 0 }, { 1, 2, 0 }, { 2, 1, 3 } };   // the i to test, for m = 2, 3, 4
    const uint32_t *d = t->d;
    int32_t least = 256, need = m == 3 ? (int32_t)WH_XB_SUB3 : (int32_t)WH_XB_SUB;
    for (int j = 0; j < m - 1 && least >= need; j++) {
        if (*left <= 0) { least = -256; break; }
        --*left;
        int i = ord[m - 2][j];
        int32_t x = m == 3 ? (l32 * i * 21846) >> 16 : (l32 * i) >> (m == 2 ? 1 : 2);   // tau * i / m in 1/32 sample
        int n = (int)((x + 16) >> 5);
        if (n < 2) { least = -256; break; }
        WH_ASSERT(n + 2 <= WH_LMAX);
        if (d[n - 1] < d[n] && n > 2) n--; else if (d[n + 1] < d[n]) n++;   // the smallest of the three
        uint32_t a = d[n - 1], b = d[n], cc = d[n + 1], v = b;
        if (a > b && cc > b) {                    // b less the parabola's fall, (a - c)^2 / (8 (a - 2b + c)), r <= den
            uint32_t r = a > cc ? a - cc : cc - a, den = a - 2 * b + cc;
            uint32_t q = ((r >> 3) * wh_ratio256(r, den)) >> 8;
            v = q < b ? b - q : 0;
        }
        int32_t over = v > d[tau] ? (int32_t)wh_ratio256((v - d[tau]) * (uint32_t)tau, t->S[tau]) : 0;
        if (over < least) least = over;
    }
    (void)k;
    WH_TRACE_XSUB(k, m, least);
    return least >= need;
}

// The L32 (lag in 1/32 sample) whose table cents are nearest above c in band k: the cents table falls as L32 grows
// (11 steps). Returns 0 when c lies outside the table (the lag under 9.5 or over 46.5 samples).
static inline int32_t wh_l32_of(int k, int32_t c) {
    int32_t want = c + 2400 * k;
    if (want > (int32_t)WH_CENTS[0] || want < (int32_t)WH_CENTS[WH_L32_MAX - WH_L32_MIN]) return 0;
    int lo = WH_L32_MIN, hi = WH_L32_MAX;
    while (lo < hi) {   // the 1,169 L32 of the table: 11 steps
        int mid = (lo + hi) >> 1;
        if ((int32_t)WH_CENTS[mid - WH_L32_MIN] > want) lo = mid + 1; else hi = mid;
    }
    return lo;
}

// The cross-band check, in band k's own job (k = 1, 2), after its own pick: the band above (its job is done earlier in the
// round) is voiced at f with a dip that is not clean (clarity WH_XB_CLEAN or more), and in band
// 2's job band 0 is not voiced (band 1 answers the round). For m = 4, 3, 2 in turn: this band's lag of f/m (from the
// cents table) and its neighbours; the least d of them must be a local minimum under WH_THR16 / 16 of the running
// mean and under band above's clarity plus the slack of wh_xb, its pitch (between the samples)
// within WH_XB_TOL of f/m, and the sub-lag test must hold (3 lags in all a frame). The first m that holds is the
// candidate: b->xm, b->xc, b->xcl. Bounded: 2 table searches of 11 steps, 3 candidates of about 130 instructions,
// 3 sub-lags of about 170, one wh_dn: about 1,250 Blackfin instructions at most, in a job's last block.
static inline void wh_xcand(WhTrack *t, int k, int lend) {
    static const int16_t step[3] = { 1200, 1902, 2400 };
    WhBand *b = &t->b[k];
    const WhBand *a = &t->b[k - 1];
    const uint32_t *d = t->d;
    b->xm = 0; b->xg = 0;
    if (!WH_XB_ON || k < 1 || !t->live || !a->voiced || (k == 2 && t->b[0].voiced)) return;
    if (a->clarity < WH_XB_CLEAN) return;
    int32_t l2 = wh_l32_of(k, (int32_t)a->cents - 1200), l4 = 0;
    if (!l2) { l4 = wh_l32_of(k, (int32_t)a->cents - 2400); if (!l4) return; }
    int left = 3;
    for (int m = 4; m >= 2; m--) {
        int32_t lm = m == 4 ? (l4 ? l4 : 2 * l2) : m == 3 ? (l4 ? (l4 * 3) >> 2 : (l2 * 3) >> 1) : l2;
        if (m == 2 && l4) break;                                                    // f/2 above the table
        int n = (int)((lm + 16) >> 5);
        if (n > lend || n < WH_LMIN) continue;
        if (d[n - 1] < d[n] && n > WH_LMIN) n--; else if (d[n + 1] < d[n] && n < WH_LMAX - 1) n++;
        if (d[n - 1] < d[n] || d[n + 1] < d[n]) continue;                          // not a local minimum
        uint32_t dn = d[n] * (uint32_t)n;
        if (dn >= (t->S[n] >> 4) * WH_THR16) continue;                             // not a dip
        if (dn >= (t->S[n] >> 8) * (uint32_t)(a->clarity + (m == 2 ? (int)WH_XB_SLACK2 : (int)WH_XB_SLACK)))
            continue;                                                               // wh_xb would refuse it
        int32_t l32 = 32 * n + wh_offset(d[n - 1], d[n], d[n + 1]);
        if (l32 < WH_L32_MIN || l32 > WH_L32_MAX) continue;
        int32_t c = (int32_t)WH_CENTS[l32 - WH_L32_MIN] - 2400 * k, e = c - ((int32_t)a->cents - step[m - 2]);
        if (e > WH_XB_TOL || e < -WH_XB_TOL) continue;
        if ((t->mode == WH_MODE_WHISTLE && c < WH_LO_WHISTLE) || c < WH_CENTS_LO) continue;
        if (!wh_subok(t, k, n, l32, m, &left)) { if (left <= 0) return; continue; }
        b->xm = (uint8_t)m; b->xc = (uint16_t)c; b->xcl = (uint16_t)wh_dn(t, n);
        return;
    }
}

// Steps 4 to 8 for band k. Returns 1 when a pitch was found (*cents, *clar set), 0 for "no pitch". *dip is set to 1
// when step 4 found a dip (the gate's floor rises only when it did not).
static inline int wh_pick(WhTrack *t, int k, uint16_t *cents, uint16_t *clar, int *dip) {
    const uint32_t *d = t->d;
    int lend = k == 2 ? 42 : k == 1 && t->mode == WH_MODE_WHISTLE ? WH_LEND1_WHISTLE : 44, tau = 0, held = 0;
    *dip = 0;
    if (!t->live) { WH_TRACE(k, WH_WHY_SILENT); return 0; }
    for (int x = WH_LMIN; x <= lend; x++)
        if (d[x] * (uint32_t)x < (t->S[x] >> 4) * WH_THR16) { tau = x; break; }
    if (!tau) {
        // whistle 3, the hold: no dip under the strict threshold; a looser one near the last voiced answer is a held note
        if (WH_HOLD_ON && t->hage < WH_HOLD_AGE) tau = wh_hold_lag(t, k, lend);
        if (!tau) { WH_TRACE(k, WH_WHY_NODIP); return 0; }
        held = 1;
    }
    *dip = 1;
    while (tau < WH_LMAX - 1 && d[tau + 1] < d[tau]) tau++;
    if (tau == WH_LMAX - 1 && d[tau + 1] < d[tau]) { WH_TRACE(k, WH_WHY_PAST); return 0; }   // past the band: the band below owns it
    if (WH_GUARD_ON && !held && tau >= 8) {
        int h = tau >> 1, hb = h - 1;
        uint32_t best = wh_dn(t, h - 1);
        for (int x = h; x <= h + 1; x++) {
            uint32_t v = wh_dn(t, x);
            if (v < best) { best = v; hb = x; }
        }
        if (best < wh_dn(t, tau) + WH_GUARD256) {
            if (hb < WH_LMIN) { WH_TRACE(k, WH_WHY_ABOVE); return 0; }   // the band above owns that pitch
            while (hb > WH_LMIN && d[hb - 1] < d[hb]) hb--;
            while (hb < WH_LMAX - 1 && d[hb + 1] < d[hb]) hb++;
            tau = hb;
        }
    }
    // The guard against the octave above (an addition to the method): when the dip at twice the lag is
    // deeper by WH_UP256 than the one at tau, tau is half the period (a strong second harmonic); take twice the lag.
    if (WH_UP_ON && !held && 2 * tau <= WH_LMAX - 1) {
        int u = 2 * tau, ub = u - 1;
        uint32_t best = wh_dn(t, u - 1);
        for (int x = u; x <= u + 1; x++) {
            uint32_t v = wh_dn(t, x);
            if (v < best) { best = v; ub = x; }
        }
        if (best + WH_UP256 < wh_dn(t, tau)) {
            while (ub > WH_LMIN && d[ub - 1] < d[ub]) ub--;
            while (ub < WH_LMAX - 1 && d[ub + 1] < d[ub]) ub++;
            if (!(ub == WH_LMAX - 1 && d[ub + 1] < d[ub])) tau = ub;
        }
    }
    uint32_t da = d[tau - 1], db = d[tau], dc = d[tau + 1];
    // The longer window between the samples: in bands 0 and 1, when the short window holds under three
    // periods, d is taken again over WH_W2 samples around tau0 and step 6 uses those values. Whistle 7:
    // with 5 lags, the middle three first, then only the one outer lag step 6 reads (e[0] when tau0 moved to e[1],
    // e[4] when to e[3], none when it stayed): the same answers, 1 or 2 lags fewer.
    static_assert(WH_W2_LAGS == 5, "the long window's lags are tau0-2..tau0+2, e[0..4]");
    if (WH_W2_ON && k < 2 && tau >= WH_W2_MIN) {
        int lo = tau - 2, m = 2;                          // e[m] is tau0's: the smallest of the middle three becomes it
        wh_long(t, lo + 1, 3, 1);
        if (t->e[1] < t->e[m]) m = 1;
        if (t->e[3] < t->e[m]) m = 3;
        if (m == 1) wh_long(t, lo, 1, 0); else if (m == 3) wh_long(t, lo + 4, 1, 4);
        tau = lo + m; da = t->e[m - 1]; db = t->e[m]; dc = t->e[m + 1];
    }
    int32_t l32 = 32 * tau + wh_offset(da, db, dc);
    WH_ASSERT(l32 >= WH_L32_MIN && l32 <= WH_L32_MAX);
    if (l32 < WH_L32_MIN || l32 > WH_L32_MAX) { WH_TRACE(k, WH_WHY_RANGE); return 0; }
    int32_t c = (int32_t)WH_CENTS[l32 - WH_L32_MIN] - 2400 * k;
    if (c < WH_CENTS_LO || c > WH_CENTS_HI) { WH_TRACE(k, WH_WHY_RANGE); return 0; }
    if (t->mode == WH_MODE_WHISTLE && c < WH_LO_WHISTLE) { WH_TRACE(k, WH_WHY_RANGE); return 0; }
    if (held && (c > (int32_t)t->hc + WH_HOLD_TOL || c < (int32_t)t->hc - WH_HOLD_TOL)) {   // the hold's dip is not the note's
        *dip = 0; WH_TRACE(k, WH_WHY_NODIP); return 0;
    }
    *cents = (uint16_t)c;
    *clar = (uint16_t)wh_dn(t, tau);
    return 1;
}

// Whether the warm-tone rule (WH_WARM_TONE_ON) may fire: 1 after wh_track_reset. With 0 a warm round, and the
// WH_WARM_MORE rounds after them, learn the room exactly as the earlier tracker did (the floor from the level, no
// cap, the warm round not gated). The stage says each block whether the unit's own sound was quiet.
// A band's round reads it once, in wh_finish, the 5th, 10th or 15th call of each 16 (bands 0, 1, 2): the round uses
// the value of the last wh_track_tone_ok before the wh_track_block call that finishes it. Cost: one load and test.
static inline void wh_track_tone_ok(WhTrack *t, int ok) { t->tone_ok = (uint8_t)(ok != 0); }

// The job's last block: steps 4 to 8 and the gate.
static inline void wh_finish(WhTrack *t, int k) {
    WhBand *b = &t->b[k];
    if (!wh_band_on(t, k)) {   // whistle 3: a band the mode leaves out answers nothing and learns nothing
        b->voiced = 0; b->near = 0; b->cents = 0; b->clarity = 256; b->level = 0; b->xm = 0; b->xg = 0; b->rage = 255;
        WH_TRACE(k, WH_WHY_OFF);
        return;
    }
    uint16_t cents = 0, clar = 256;
    int dip;
    int found = wh_pick(t, k, &cents, &clar, &dip);
    if (k) wh_xcand(t, k, k == 2 ? 42 : t->mode == WH_MODE_WHISTLE ? WH_LEND1_WHISTLE : 44);
    uint32_t lev = t->lev, f = b->floor;
    int32_t dh = (int32_t)cents - (int32_t)t->hc;
    b->voiced = 0; b->cents = cents; b->clarity = clar; b->level = lev;
    // whistle 3, the hold: a pitch near the last voiced answer is gated against WH_GATE4_HOLD (a held note on a weak signal)
    b->near = (uint8_t)(WH_HOLD_ON && found && t->hage < WH_HOLD_AGE && dh <= WH_HOLD_TOL && dh >= -WH_HOLD_TOL);
    // whistle 6, the band's rise: its tail follows the round before's level by 1/8 a round (held back a round,
    // so an attack is not its own baseline; the first round seeds it); the rise is read below the warm rounds
    uint32_t tl = b->warm ? b->rtl : lev, h = b->warm ? b->rlv : lev;
    b->rlv = lev;
    b->rtl = h > tl ? tl + ((h - tl) >> WH_RISE_SHIFT) : tl - ((tl - h) >> WH_RISE_SHIFT);
    if (b->rage < 255) b->rage++;
    int settled = b->warm >= WH_WARM + WH_WARM_MORE;   // no rise in the warm rounds (a tone at the reset fills the rings)
    if (!settled) {   // the warm rounds learn the room; a tone in them is not the room
        int32_t dc = (int32_t)cents - (int32_t)b->pc;
        int pair = WH_WARM_TONE_ON && t->tone_ok && found && b->pc && dc <= WH_WARM_PAIR && dc >= -WH_WARM_PAIR;
        b->pc = found ? cents : 0;
        if (pair && f > lev >> WH_WARM_CAP) f = lev >> WH_WARM_CAP;   // a tone: gated against that, below
        if (b->warm++ < WH_WARM && !pair) {
            if (lev > f) f = lev;
            b->floor = f;
            WH_TRACE(k, WH_WHY_WARM);
            return;
        }
    }
    // voiced when 4 * lev > WH_GATE4 * floor, without overflow: both are cut by 5 bits when either is large
    uint32_t big = lev | f;
    int cut = big >= (1u << 27) ? 5 : 0;
    int over = ((lev >> cut) << 2) > (f >> cut) * (uint32_t)(b->near ? (int)WH_GATE4_HOLD : (int)WH_GATE4);
    if (found && (over || !WH_GATE_ON)) b->voiced = 1;
    if (b->xm) {   // cross-band check: the candidate's gate, with the hold's when it is near the last voiced answer
        int32_t dx = (int32_t)b->xc - (int32_t)t->hc;
        int nx = WH_HOLD_ON && t->hage < WH_HOLD_AGE && dx <= WH_HOLD_TOL && dx >= -WH_HOLD_TOL;
        b->xg = (uint8_t)(((lev >> cut) << 2) > (f >> cut) * (uint32_t)(nx ? (int)WH_GATE4_HOLD : (int)WH_GATE4) || !WH_GATE_ON);
    }
    if (found) WH_TRACE(k, b->voiced ? WH_WHY_VOICED : WH_WHY_GATE);
    // a rise: over the gate and at least 1.75 times the tail (in quarters: no overflow)
    if (WH_RISE_ON && settled && over && (lev >> 2) >= (tl >> 2) + (tl >> 3) + (tl >> 4)) b->rage = 0;
    // the room: down 1/4 of the way to a lower level; up 1/16 of the way when the band found no dip, only while the
    // tracker's last answer was unvoiced (whistle 7: while any band answers a note, no band learns that
    // note as its room); up 1/1024 in every round
    if (lev < f) f -= (f - lev) >> 2;
    if (!dip && lev > f && t->hage) f += (lev - f) >> 4;
    if (lev > f) f += (lev - f) >> 10;
    b->floor = f;
}

// The front end for one block of 64 frames.
// over its 256 samples) and its brightness br (the sum of its steps less its largest, over lv, in 4096ths: a click is
// one step and cannot carry it). Against the reference of the sound now (lref, bref: they follow the windows that are
// no dip, the level up by 1/4 a window and down by 1/16, the brightness by 1/8): a dip is a window under 0.6 of the
// level, or under 0.8 and darker. A dip of WH_DIP_MIN windows or more ending in a window that rises 6 dB at once and
// is open (0.8 of the level, or as bright) is a re-attack when the dip shows articulation: a dark window, a bright
// burst at the opening, or a fast drop (12 dB down in its first window) that is still heard over the room (the
// windows' floor wfl). The re-attack is told to the finder with the round's frame (rea, rdip); only a clean pitch
// after it splits a note there (wh_notes.h). A dip WH_DIP_LONG windows long is no dip but a new level. Whistle 7:
// the windows' floor is not taken from a dip's own windows (a closure is not the room); it falls at
// once to a lower window and rises by 1/256 of the way only from a window under 4 times it (no rise under a sound).
// The brightness is kept in 4096ths, so the reference's 1/8 steps come within 7/16 of a 256th of it (in 256ths they
// stalled up to 7 counts short). No loop but wh_ratio256's 8 rounds; about 110 operations a window.
static inline void wh_reattack(WhTrack *t, uint32_t lv, uint32_t sd, int wi) {
    uint32_t ref = t->lref, l1 = t->lprev, lp = l1 < t->lprev2 ? l1 : t->lprev2;   // the last window, the lower of two
    uint32_t br = (lv ? wh_ratio256(sd, lv) : 0) << 4, bref = t->bref, bp = t->bprev;   // 4096ths: at most 256 << 4
    WH_ASSERT(br <= 4096 && bref <= 4096 && bp <= 4096 && t->bdip <= 4096);
    t->lprev2 = t->lprev; t->lprev = lv; t->bprev = (uint16_t)br;
    // lv < 2^28 (256 samples of |y| < 2^20): 5 lv and 5 ref under 2^31, 4 wfl under 2^30 (wfl is a window's level or
    // under it); the brightnesses at most 4096: their products under 2^16
    int dark = br * 8 < bref * 7;
    int dip = lv * 5 < ref * WH_DIP5 || (lv * 5 < ref * WH_DIP5_DARK && dark);
    if (!dip || t->dipn >= WH_DIP_LONG) {   // the windows' floor: the room, from windows that are no closure
        if (lv < t->wfl || !t->wfl) t->wfl = lv; else if (lv < t->wfl * 4) t->wfl += (lv - t->wfl) >> 8;
    }
    if (dip && t->dipn < WH_DIP_LONG) {
        if (!t->dipn) {   // the dip's first window: a fast drop falls from a full level (0.8 of the reference) to deep
            t->dev = (uint8_t)(l1 * 5 >= ref * 4 && lv * 4 <= ref * WH_DEEP4 && lv >= t->wfl * WH_HEARD2 ? 2 : 0);
            t->bdip = (uint16_t)br;
        }
        t->dipn++;
        if (br * 4 < bref * WH_DARK4) t->dev |= 1;
        return;
    }
    if (dip) { t->lref = lv; t->bref = (uint16_t)br; t->dipn = 0; return; }   // a long dip: a new level (or the room)
    uint32_t bmax = br > bp ? br : bp, bbase = bref > t->bdip ? bref : t->bdip;   // a burst: brighter than the dip too
    if (t->dipn >= WH_DIP_MIN && lv * 4 >= lp * WH_OPEN4 && (lv * 5 >= ref * 4 || br >= bref) &&
        ref >= t->wfl * WH_SOUND4 && (t->dev || bmax * 4 > bbase * WH_BURST4 || !WH_ART_ON) && WH_REA_ON) {
        t->rea = (uint8_t)(1 + wi);
        t->rdip = (uint8_t)(t->dipn < 63 ? t->dipn : 63);
    }
    t->dipn = 0;
    if (lv > ref) t->lref = ref + ((lv - ref) >> 2); else t->lref = ref - ((ref - lv) >> 4);
    t->bref = (uint16_t)(br > bref ? bref + ((br - bref) >> 3) : bref - ((bref - br) >> 3));
}

// Whistle 6, at the end of each window of WH_WIN blocks (wh_track_block, the round's blocks 3, 7,
// 11 and 15; wi = 0..3 the window of the round): the window's sums are read and cleared.
static inline void wh_window(WhTrack *t, int wi) {
    uint32_t lv = t->wsa, sd = t->wsd - t->wmd;
    t->wsa = 0; t->wsd = 0; t->wmd = 0;
    wh_reattack(t, lv, sd, wi);
}

// The front end for one block of 64 frames.
static inline void wh_front(WhTrack *t, const int32_t *in128) {
    int lps = t->mode == WH_MODE_WHISTLE ? WH_LP_WHISTLE : WH_LP;
    // whistle 6: the window's sums so far: of |y|, of the steps, the largest step, the peak
    uint32_t sa = t->wsa, sd = t->wsd, md = t->wmd;
    int32_t yp = t->yp;
    for (int n = 0; n < 64; n++) {
        int32_t x = (in128[2 * n] >> 13) + (in128[2 * n + 1] >> 13);
        t->lp += (x - t->lp) >> lps;
        int32_t y = x - t->lp, e = y - yp;
        uint32_t a = (uint32_t)(y < 0 ? -y : y), b = (uint32_t)(e < 0 ? -e : e);
        yp = y;
        sa += a; sd += b;
        md = b > md ? b : md;
        wh_push(t, 0, y);
        t->i1[0] += (uint32_t)y; t->i2[0] += t->i1[0];
        if (++t->ph[0] < 4) continue;
        t->ph[0] = 0;
        uint32_t c1 = t->i2[0] - t->z1[0]; t->z1[0] = t->i2[0];
        uint32_t c2 = c1 - t->z2[0]; t->z2[0] = c1;
        int32_t y1 = (int32_t)c2 >> 2;
        wh_push(t, 1, y1);
        t->i1[1] += (uint32_t)y1; t->i2[1] += t->i1[1];
        if (++t->ph[1] < 4) continue;
        t->ph[1] = 0;
        c1 = t->i2[1] - t->z1[1]; t->z1[1] = t->i2[1];
        c2 = c1 - t->z2[1]; t->z2[1] = c1;
        wh_push(t, 2, (int32_t)c2 >> 2);
    }
    t->wsa = sa; t->wsd = sd; t->wmd = md; t->yp = yp;
}

// The cross-band check at block 15: band u, the band below the first voiced band b, found in its own job
// a candidate at f/2, f/3 or f/4 of b's f that passes its gate (wh_xcand); b's dip is not clean (clarity WH_XB_CLEAN
// or more: an overtone's dip is broken by the other harmonics, a whistle's is clean) and the candidate's clarity is
// under b's plus WH_XB_SLACK (f/2: WH_XB_SLACK2): b heard an overtone, u answers the pitch. About 10 operations a
// frame.
static inline int wh_xb(const WhBand *b, const WhBand *u) {
    if (!u->xm || !u->xg) return 0;
    return b->clarity >= WH_XB_CLEAN && u->xcl < b->clarity + (u->xm == 2 ? (int)WH_XB_SLACK2 : (int)WH_XB_SLACK);
}

static inline int wh_track_block(WhTrack *t, const int32_t *in128, WhFrame *out) {
    wh_front(t, in128);
    int st = t->step;
    t->step = (uint8_t)((st + 1) & 15);
    if ((st & (WH_WIN - 1)) == WH_WIN - 1) wh_window(t, st >> 2);   // whistle 6: a window ends (blocks 3, 7, 11, 15)
    if (st < 15) {
        int k = st < 5 ? 0 : st < 10 ? 1 : 2;
        int j = st - 5 * k;
        if (j == 0) { if (wh_band_on(t, k)) wh_snap(t, k); else t->live = 0; }
        if (t->live && j < 4) wh_lags(t);
        if (j == 4) wh_finish(t, k);
        return 0;
    }
    t->seq++;
    out->seq = t->seq; out->voiced = 0; out->band = 0; out->cents = 0; out->clarity = 256; out->level = 0; out->floor = 0;
    out->rea = t->rea; out->rdip = t->rdip; out->rage = 255; out->pad = 0;   // whistle 6: this round's re-attack
    t->rea = 0; t->rdip = 0;
    for (int k = 0; k < 3; k++) {
        const WhBand *b = &t->b[k];
        if (!b->voiced) continue;
        // The guard against the octave above, across bands (an addition): when the band below hears the
        // octave below with a dip deeper by WH_UP256, the period is the longer one.
        const WhBand *u = &t->b[k < 2 ? k + 1 : k];
        int32_t oc = (int32_t)u->cents + 1200 - (int32_t)b->cents;
        uint16_t c = b->cents, cl = b->clarity;
        if (WH_UP_ON && k < 2 && u->voiced && oc <= 100 && oc >= -100 && u->clarity + WH_UP256 < b->clarity) {
            b = u; k++; c = b->cents; cl = b->clarity;
        } else if (WH_XB_ON && k < 2 && wh_xb(b, u)) {   // cross-band check: b heard an overtone, u's candidate answers
            b = u; k++; c = b->xc; cl = b->xcl;
        }
        out->voiced = 1; out->band = (uint8_t)k; out->cents = c; out->clarity = cl;
        out->level = b->level; out->floor = b->floor;
        t->lastb = (uint8_t)k; t->heard = 1;
        break;
    }
    // unvoiced: the level, the floor and the number of the band that answered last (the floor since whistle 3):
    // the finder tells a stop from a dropout by them
    if (!out->voiced && t->heard) { out->band = t->lastb; out->level = t->b[t->lastb].level; out->floor = t->b[t->lastb].floor; }
    out->rage = t->b[out->band].rage;   // whistle 6
    if (out->voiced) { t->hc = out->cents; t->hage = 0; }   // whistle 3: the hold follows the voiced answers
    else if (t->hage < 255) t->hage++;
    return 1;
}
