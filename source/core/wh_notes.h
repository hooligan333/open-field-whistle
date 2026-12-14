// whistle: the note finder (a human whistle, a voice). Same rules as wh_track.h:
// freestanding, no / or %, no float, no 64-bit type, no constructor; all-zero bytes followed by wh_notes_reset is a
// valid start. Bounded work a frame (at most a few hundred steps), no array on the stack.
//
// It reads one WhFrame a call and says when a note begins and ends, and how many frames ago that truly happened.
// - A note is begun by WH_N_ON steady voiced frames (spread at most WH_TOL_STEADY). Before a note, every voiced frame
//   since WH_N_OFF unvoiced ones is its onset (a scoop or chirp), less leading frames under half the run's level.
// - It is held while frames stay near a centre that follows the sung pitch (the frames WH_N_ON - 1 old, so a new
//   note's first frames never pull it). The note's name plays no part in holding it.
// - A new note: WH_N_ON steady frames all at least WH_TOL_STEP from the centre on one side. The frames just before
//   them that moved that way (or were unvoiced) were the way there: the old note ended where the pitch left it, and
//   the new one begins there too when that way was shorter than WH_SLIDE frames, else at its first steady frame.
// - An end: one frame under a quarter of the note's level in its band that is also under WH_STOP_ROOM times the room,
//   or under a sixteenth of the note's level whatever the room (a tongued stop; the tracker writes a level
//   on unvoiced frames too, since whistle 3 the floor of that level's band); or WH_N_OFF unvoiced
//   frames (WH_N_DROP when each carries a level that is not such a stop: a dropout of the tracker, or a dip of the
//   whistle well over the room, bridged); or WH_LONG_OUT voiced frames in a row outside the hold window (a long slide
//   or a wander). Release frames under half the note's level are not the note's. The room of a band is its floor
//   between notes and the least floor since the note began while one sounds (the tracker's floor creeps up under a
//   held note: 9 to 17 dB in 2 s at 28 to 38 dB over the room; found for whistle 3).
// - A voice wavers 40 to 50 cents either way 3 to 7 times a second: a run nearer the centre than
//   WH_TOL_LEGATO begins a note only when its frames stay on that side WH_PATIENT frames; else it was a waver.
// - The name is given at the end: the mean of the middle half of the note's confirmed frames inside the hold window
//   (a histogram of 4-cent bins; WH_TRIM_MEAN), leaving out the frames before its first steady run (at least its
//   first WH_SKIP) and the frames its end was dated back over (end_cents, absolute), moved an octave when most of its
//   frames were an octave away (the tracker's flips); named against the reference tune; then tune moves a quarter of
//   that dev towards it.
// The caller stamps an ON with the time of the frame on_lag frames ago and an OFF with that of off_lag frames ago
// (it keeps the times of its last 16 frames), and takes the ended note's pitch from end_cents (dropped when end_note
// is 0); the running name, dev, tune and end_dev serve the page and that drop only.
#pragma once
#include "wh_types.h"
#include "wh_track.h"

enum { WH_EV_OFF = 1, WH_EV_ON = 2 };

enum {
    WH_N_ON = 3,           // steady voiced frames that begin a note (2..8)
    WH_TOL_STEADY = 60,    // cents: those frames' spread (largest less smallest) at most this; vibrato fits, a slide not
    WH_TOL_STEP = 50,      // cents: a steady run whose every frame is this far from the centre, on one side: a new note
    WH_TOL_STEP_GAP = 35,  // cents: the same for a run that follows a gap of 1 or 2 frames closely (a stop, a breath)
    WH_TOL_HOLD = 100,     // cents: frames within this of the centre are the note's: they move the centre and name it
    WH_TOL_DEP = 30,       // cents: frames before a new note this far from the centre towards it were the way there
    WH_TOL_SLIP = 60,      // cents: a frame this near the centre +-1200 or +-1902 is a slip of the tracker
    WH_N_OFF = 3,          // unvoiced frames in a row that end a note (fewer are a dropout of the tracker) ...
    WH_N_DROP = 8,         // ... but when each of them carries a level not under a quarter of the note's,
                           // the note sounds on: a dropout up to this long is bridged
    WH_DROP_ON = 1,        // 1; 0 only in the mutation tests: unvoiced frames' levels are not used to bridge
    WH_SLIDE = 6,          // frames: a shorter way between two notes joins them; a longer one leaves a gap
    WH_SETTLE = 8,         // frames: in the first of a note begun between notes, a new note's run on the side away
                           // from the note's first frame re-centres the note (the scoop settling) when ...
    WH_TOL_APPROACH = 5,   // ... that first frame lies this many cents or more the other side of the centre, ...
    WH_SETTLE_REACH = 150, // ... the run's mean is within this many cents of the centre, ...
    WH_LV_SETTLE = 4,      // ... and its loudest frame is no more than this many log steps (3 dB) under the note's
                           // level (whistle 7); else the run is judged as any other
    WH_LONG_OUT = 6,       // voiced frames in a row outside the hold window (not slips) end the note
    WH_TOL_LEGATO = 100,    // cents: a new note's run nearer the centre than this (and no gap just before) may be the
                           // waver of a voice (40..50 cents either way, 3..7 a second): it begins a note only when ...
    WH_PATIENT = 9,        // ... its frames stay WH_TOL_STEP or more on that side this many frames (the run's frames
                           // are not taken into the centre meanwhile); when one comes back it was a waver
    WH_WAVER_ON = 1,       // 1; 0 only in the mutation tests: no patience for a waver
    WH_DELAY = WH_N_ON - 1,  // frames: a frame is taken into the note this late (a new note's run never is)
    WH_CEN_SHIFT = 2,      // the centre moves 1/4 of the way to each confirmed frame of the note
    WH_SKIP = 2,           // a note's first frames that do not name it ...
    WH_HIST_RUN = 1,       // ... 1: nor any frame before its first steady run (the scoop); 0: only WH_SKIP
    WH_LV_HALF = 8,        // log level steps of 1/8 octave: 8 = half the level (onset and release trims)
    WH_LV_QUIET = 16,      // 16 = a quarter: a frame this far under the note's level is a gap in it, and a stop when
                           // it is also near the room (WH_STOP_ROOM) ...
    WH_LV_STOP = 32,       // ... 32 = a sixteenth: a frame this far under the note's level is a stop whatever the room
    WH_STOP_ROOM = 3,      // TUNE 3..6: a quiet frame under this many times the room is a stop (3: 9.5 dB)
    WH_ROOM_LEAST = 1,     // 1: the room is the band's least floor since the note began; 0 (as first designed, for
                           // the tuning table and the mutation tests only): the frame's own floor
    WH_ROOM_ON = 1,        // 1; 0 only in the mutation tests: every quiet frame is a stop (whistle 2's rule)
    WH_TRIM_MEAN = 1,      // the name's middle: 1 the mean of the middle half of its frames, 0 their median
    WH_BIN_SHIFT = 2,      // the name's histogram: bins of 4 cents ...
    WH_BINS = 96,          // ... 96 of them, +-192 cents around the note's first centre (the edges take the rest)
    WH_NOTE_LO = 36,       // notes outside 36..108 are not begun, and end with end_note 0 (both named against the
                           // reference of the moment: the first note's end sets it anew, so a note begun in range
                           // may end outside it)
    WH_NOTE_HI = 108,
    WH_REF_ON = 1,         // 1; 0 only in the mutation tests: the reference fixed at 0
    WH_NAME_END_ON = 1,    // 1; 0 only in the mutation tests: the name taken from the first steady frames
    WH_FOLLOW_ON = 1,      // 1; 0 only in the mutation tests: the hold centre fixed at the name
    WH_STEADY_ON = 1,      // 1; 0 only in the mutation tests: any frames (a slide's too) may begin a note
    WH_SETTLE_ON = 1,      // 1; 0 for measuring only: no settling of the onset
    // whistle 6: the tracker's re-attack (WhFrame.rea) splits a held note only when
    // the WH_N_ON frames after its frame (the new syllable, about 45 to 70 ms after the attack) are voiced, steady, on
    // the note's pitch (within WH_TOL_HOLD of its centre) and one of them is clean (clarity WH_REA_CLEAN or less): the
    // old note ends at the closure, the new one begins at the frame after the re-attack's. Else it is dropped.
    WH_REA_SPLIT = 1,      // 1; 0 only in the mutation tests: the flag is not read
    WH_REA_CLEAN = 24,     // a clean pitch reading (a whistle's dip is 0 to 10)
    WH_REA_PITCH = 1       // 1; 0 only in the mutation tests: no pitch is waited for (the split at the next frame)
};

struct WhNotes {            // plain data; the fields a caller reads:
    uint8_t  sounding;      // 1 while a note is held
    uint8_t  note;          // its running name (MIDI, for the page); at an OFF the final name of the note that ended
    int16_t  dev;           // the running name's distance from the reference, cents (the page)
    int16_t  tune;          // the reference's offset from A = 440, cents, -50..+50 (the names above; the take tunes
                            // from end_cents itself)
    uint8_t  on_lag;        // with WH_EV_ON: the note's first frame was this many frames ago (0..15)
    uint8_t  off_lag;       // with WH_EV_OFF: the frame after the ended note's last was this many frames ago (0..15)
    uint8_t  end_note;      // with WH_EV_OFF: the ended note's final name; 0 when outside 36..108 (drop it); the
                            // take keeps end_cents, not this name
    uint8_t  has_ref;       // 1 once a note has set the reference
    int16_t  end_dev;       // with WH_EV_OFF: the ended note's final distance from the reference, cents (the page)
    uint16_t end_cents;     // with WH_EV_OFF: the ended note's middle pitch, absolute cents (as WhFrame.cents)
    /* private state */
    uint8_t  head;          // the ring's newest frame
    uint8_t  run;           // voiced (not quiet) frames in a row, up to 15
    uint8_t  gap;           // unvoiced frames in a row inside a note
    uint8_t  outn;          // voiced frames in a row outside the hold window, slips not counted
    uint8_t  slip;          // octave or twelfth slips in a row
    uint8_t  pend;          // the newest frames of the note not yet confirmed (taken into its centre and name)
    uint8_t  age;           // the newest frame's index in the note (its first frame is 0), up to 255
    uint8_t  sgap;          // frames since the last gap frame in the note, up to 255
    uint8_t  von;           // between notes: frames since the onset's first voiced frame (0: none yet), up to 16:
                            // the increments stop at 15, the long-out end sets dep + 1 <= 16; the onset's lag is
                            // von - 1 <= 15 and every ring index is masked & 15, so the 16-slot ring is never left
    uint8_t  ugap;          // between notes: unvoiced frames in a row
    uint8_t  hfrom;         // the index in the note of its first frame that may name it
    uint8_t  need;          // 1 after a note ended in a long slide: the next begins at its first steady frame
    uint8_t  gnl;           // the frames of the gap that carry no level (the tracker wrote 0)
    int8_t   wait;          // waiting on a run nearer than WH_TOL_LEGATO: its voiced frames so far, signed by its side
    uint8_t  wgap;          // whistle 7: the gap frames bridged since that wait began, up to 16 (the run
                            // kept out of the note is |wait| + wgap frames)
    uint8_t  setl;          // 1 when the note's centre was moved to a run in its first frames (a scoop settling)
    uint8_t  rq;            // whistle 6: 1 + the frames since a re-attack's frame in this note (0: none waited on)
    uint16_t nr;            // whistle 3: bit k set when the frame of ring slot k was under WH_STOP_ROOM x the room
    uint16_t cln;           // whistle 6: bit k set when the frame of ring slot k was voiced with a clean pitch
    uint32_t room[3];       // the room of each band: between notes the floor of the newest frame's band (the others 0:
                            // not known), while a note sounds the least floor seen since it began
    int16_t  lvl[3];        // the note's level in each band of the tracker, log steps x4 (0: not heard there yet);
                            // the bands' levels differ for one sound (band 1 reads about 15 dB higher than band 0)
    uint16_t anchor;        // cents of the histogram's bin 0
    int32_t  cen;           // the hold centre, cents x16
    uint16_t nh;            // frames in the histogram
    uint16_t nin;           // confirmed frames inside the hold window, up to 65535
    uint16_t nup, ndn;      // confirmed frames an octave above and below the centre (a tracker's flips)
    uint16_t first;         // the steady run's mean when the note began (the name of WH_NAME_END_ON = 0)
    uint8_t  rqw, rqd;      // whistle 6: the re-attack waited on: its window in its frame's round, its closure (windows)
    uint8_t  reon;          // whistle 6: 1 when the running note began at a re-attack (the take keeps them apart)
    uint8_t  sil;           // whistle 7: 1 when the running note was begun between notes (not by a step, a
                            // leap or a re-attack): only such a note may settle
    uint16_t c[16];         // the ring of the newest 16 frames: cents, 0 when unvoiced
    uint8_t  lg[16];        // and their log levels (0 when not known: the tracker writes 0 on unvoiced frames)
    uint8_t  bd[16];        // and their bands
    uint8_t  hb[16];        // whistle 7: and 1 + the histogram bin each was counted in (0: not counted)
    uint8_t  hist[WH_BINS]; // the note's confirmed frames by pitch
};

// round(32768 / n) for n = 1..8: the mean of n values is (sum * WH_RECIP15[n] + 16384) >> 15
static const uint16_t WH_RECIP15[9] = { 0, 32768, 16384, 10923, 8192, 6554, 5461, 4681, 4096 };

// v / 100 rounded down, for v in 0..12,800 (proved for every v by the tests)
static inline int32_t wh_div100(int32_t v) { return (int32_t)(((uint32_t)v * 5243u) >> 19); }

static inline int32_t wh_mean(const uint16_t *h, int k) {
    uint32_t s = 0;
    for (int i = 0; i < k; i++) s += h[i];
    return (int32_t)((s * WH_RECIP15[k] + 16384u) >> 15);
}

static inline int32_t wh_abs(int32_t v) { return v < 0 ? -v : v; }

// a / b rounded to nearest, by a shift-subtract loop (a < 2^24, 0 < b < 2^16; 0 when b is 0)
static inline uint32_t wh_udiv(uint32_t a, uint32_t b) {
    if (!b) return 0;
    a += b >> 1;
    uint32_t q = 0;
    for (int i = 15; i >= 0; i--)
        if ((a >> i) >= b) { a -= b << i; q |= 1u << i; }
    return q;
}

// round(8 * log2((16 + i) / 16)) for i = 0..15
static const uint8_t WH_LOG16[16] = { 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 6, 7, 7, 8 };

// 1 + 8 * log2(level / 16) to the nearest step of 1/8 octave (0.75 dB): 1..225; 0 only for level 0
static inline int32_t wh_loglev(uint32_t v) {
    if (v == 0) return 0;
    if (v < 16u) return 1;
    int32_t e = 0;
    while (v >= 32u) { v >>= 1; e++; }
    return 1 + 8 * e + WH_LOG16[v - 16u];
}

static inline int wh_slot(const WhNotes *n, int a) { return (n->head - a) & 15; }   // the ring slot of age a

// A frame under a quarter of the note's level in its band: a gap in the note.
static inline int wh_quiet(const WhNotes *n, int k) {
    int32_t l = n->lvl[n->bd[k] < 3 ? n->bd[k] : 0];
    return n->lg[k] && l && n->lg[k] * 4 + 4 * WH_LV_QUIET < l;
}
// A quiet frame that ends the note: near the room (under WH_STOP_ROOM times it), or under a sixteenth of the
// note's level. Other quiet frames are a dip, bridged as a dropout.
static inline int wh_stop(const WhNotes *n, int k) {
    int32_t l = n->lvl[n->bd[k] < 3 ? n->bd[k] : 0];
    return wh_quiet(n, k) && (!WH_ROOM_ON || ((n->nr >> k) & 1) || n->lg[k] * 4 + 4 * WH_LV_STOP < l);
}

static inline void wh_notes_reset(WhNotes *n) {
    n->sounding = 0; n->note = 0; n->dev = 0; n->tune = 0;
    n->on_lag = 0; n->off_lag = 0; n->end_note = 0; n->has_ref = 0; n->end_dev = 0; n->end_cents = 0;
    n->head = 0; n->run = 0; n->gap = 0; n->outn = 0; n->slip = 0; n->pend = 0; n->age = 0; n->need = 0; n->sgap = 255; n->hfrom = 0; n->von = 0; n->ugap = 0;
    n->gnl = 0; n->wait = 0; n->wgap = 0; n->setl = 0; n->rq = 0; n->nr = 0; n->cln = 0; n->rqw = 0; n->rqd = 0; n->reon = 0; n->sil = 0; n->room[0] = 0; n->room[1] = 0; n->room[2] = 0;
    n->lvl[0] = 0; n->lvl[1] = 0; n->lvl[2] = 0; n->anchor = 0; n->cen = 0; n->nh = 0; n->nin = 0; n->nup = 0; n->ndn = 0; n->first = 0;
    for (int i = 0; i < 16; i++) { n->c[i] = 0; n->lg[i] = 0; n->bd[i] = 0; n->hb[i] = 0; }
    for (int i = 0; i < WH_BINS; i++) n->hist[i] = 0;
}

// The newest WH_N_ON frames are steady: *mean their mean, lev[b] their loudest log level x4 in band b (an attack
// frame among them does not lower it; 0 when none is in that band). They are voiced (the caller counted the run).
static inline int wh_steady(const WhNotes *n, int32_t *mean, int32_t *lev) {
    uint32_t s = 0;
    int32_t lo = 0x7fff, hi = 0;
    lev[0] = 0; lev[1] = 0; lev[2] = 0;
    for (int a = 0; a < WH_N_ON; a++) {
        int k = wh_slot(n, a), b = n->bd[k] < 3 ? n->bd[k] : 0;
        int32_t c = n->c[k];
        s += (uint32_t)c;
        if (4 * n->lg[k] > lev[b]) lev[b] = 4 * n->lg[k];
        if (c < lo) lo = c;
        if (c > hi) hi = c;
    }
    *mean = (int32_t)((s * WH_RECIP15[WH_N_ON] + 16384u) >> 15);
    return !WH_STEADY_ON || hi - lo <= WH_TOL_STEADY;
}

// A name against the reference: the note number, and *dev the distance from it.
static inline int32_t wh_name(const WhNotes *n, int32_t pitch, int32_t *dev) {
    int32_t tune = WH_REF_ON ? n->tune : 0;
    int32_t v = pitch - tune + 50;
    if (v < 0) v = 0;
    if (v > 12800) v = 12800;
    int32_t note = wh_div100(v);
    *dev = pitch - 100 * note - tune;
    return note;
}

// Counts cents c in the name's histogram; returns its bin (0..WH_BINS - 1).
static inline int wh_hist_add(WhNotes *n, int32_t c) {
    int32_t b = (c - (int32_t)n->anchor) >> WH_BIN_SHIFT;
    if (b < 0) b = 0;
    if (b > WH_BINS - 1) b = WH_BINS - 1;
    if (n->hist[b] == 255) {   // a long note: halve every count (the shape stays)
        n->nh = 0;
        for (int i = 0; i < WH_BINS; i++) { n->hist[i] = (uint8_t)(n->hist[i] >> 1); n->nh = (uint16_t)(n->nh + n->hist[i]); }
    }
    n->hist[b]++;
    n->nh++;
    return (int)b;
}

// The frame of age a is the note's: when voiced, not quiet and inside the hold window, it moves the centre and the
// level, and (from the note's frame hfrom on) goes into the name's histogram, its ring slot keeping the bin.
static inline void wh_confirm(WhNotes *n, int a) {
    int k = wh_slot(n, a);
    if (!n->c[k] || wh_quiet(n, k)) return;
    int32_t c = n->c[k], e = c - (n->cen >> 4);
    if (wh_abs(e - 1200) <= WH_TOL_SLIP && n->nup < 65535) n->nup++;
    if (wh_abs(e + 1200) <= WH_TOL_SLIP && n->ndn < 65535) n->ndn++;
    if (wh_abs(e) > WH_TOL_HOLD) return;
    if (n->nin < 65535) n->nin++;
    if (WH_FOLLOW_ON) n->cen += ((c << 4) - n->cen) >> WH_CEN_SHIFT;
    int b = n->bd[k] < 3 ? n->bd[k] : 0;
    n->lvl[b] = (int16_t)(n->lvl[b] ? n->lvl[b] + ((n->lg[k] * 4 - n->lvl[b]) >> 2) : n->lg[k] * 4);
    if ((int)n->age - a >= n->hfrom) n->hb[k] = (uint8_t)(1 + wh_hist_add(n, c));
}

// Begin a note whose first frame is lag frames old, from a steady run of mean `mean` and level `lev`; sil 1 when
// it is begun between notes (0: by a step, a leap or a re-attack).
static inline void wh_begin(WhNotes *n, int lag, int32_t mean, const int32_t *lev, int sil) {
    n->sounding = 1;
    n->cen = mean << 4;
    n->first = (uint16_t)mean;
    n->lvl[0] = (int16_t)lev[0]; n->lvl[1] = (int16_t)lev[1]; n->lvl[2] = (int16_t)lev[2];
    int32_t an = mean - (WH_BINS << (WH_BIN_SHIFT - 1));
    n->anchor = (uint16_t)(an < 0 ? 0 : an);
    for (int i = 0; i < WH_BINS; i++) n->hist[i] = 0;
    for (int i = 0; i < 16; i++) n->hb[i] = 0;
    n->nh = 0; n->nin = 0; n->nup = 0; n->ndn = 0;
    n->hfrom = (uint8_t)(WH_HIST_RUN && lag - (WH_N_ON - 1) > WH_SKIP ? lag - (WH_N_ON - 1) : WH_SKIP);
    n->age = (uint8_t)lag; n->pend = 0; n->gap = 0; n->gnl = 0; n->wait = 0; n->wgap = 0; n->setl = 0; n->outn = 0; n->slip = 0; n->need = 0; n->sgap = 255;
    n->rq = 0; n->reon = 0; n->sil = (uint8_t)sil;
    for (int a = lag; a >= 0; a--) wh_confirm(n, a);
    if (WH_REF_ON && !n->has_ref) n->tune = (int16_t)(mean - 100 * wh_div100(mean + 50));   // until the first end
    if (!WH_FOLLOW_ON) {   // the mutation: the centre fixed at the name
        int32_t d, nt = wh_name(n, mean, &d);
        n->cen = (100 * nt + (WH_REF_ON ? n->tune : 0)) << 4;
    }
    int32_t d, nt = wh_name(n, mean, &d);
    n->note = (uint8_t)nt; n->dev = (int16_t)d;
    n->on_lag = (uint8_t)lag;
}

// End the note: its last frame is off_lag + 1 frames old. The frames from off_lag on are not the note's: those
// already counted leave the name's histogram (whistle 7; at most 16 steps).
static inline void wh_end(WhNotes *n, int off_lag) {
    for (int a = (int)n->pend - 1; a > off_lag; a--) wh_confirm(n, a);
    n->pend = 0;
    for (int a = 0; a <= off_lag && a <= 15 && a <= (int)n->age; a++) {
        int k = wh_slot(n, a);
        if (n->hb[k] && n->hist[n->hb[k] - 1]) { n->hist[n->hb[k] - 1]--; n->nh--; }
        n->hb[k] = 0;
    }
    int32_t pitch = n->cen >> 4;
    if (!WH_NAME_END_ON) {
        pitch = n->first;
    } else if (n->nh && !WH_TRIM_MEAN) {   // the median of the histogram
        uint32_t half = ((uint32_t)n->nh + 1u) >> 1, cum = 0;
        int b = 0;
        for (; b < WH_BINS - 1; b++) { cum += n->hist[b]; if (cum >= half) break; }
        pitch = (int32_t)n->anchor + (b << WH_BIN_SHIFT) + (1 << (WH_BIN_SHIFT - 1));
    } else if (n->nh) {   // the mean of the middle half of the histogram (a quarter cut off at each end)
        uint32_t lo = (uint32_t)n->nh >> 2, hi = (uint32_t)n->nh - lo, cum = 0, cnt = 0, sum = 0;
        for (int b = 0; b < WH_BINS; b++) {
            uint32_t h = n->hist[b], a0 = cum, a1 = cum + h;   // this bin holds ranks a0 .. a1 - 1
            cum = a1;
            if (a1 <= lo || a0 >= hi) continue;
            uint32_t take = (a1 < hi ? a1 : hi) - (a0 > lo ? a0 : lo);
            cnt += take;
            sum += take * (uint32_t)((b << WH_BIN_SHIFT) + (1 << (WH_BIN_SHIFT - 1)));
        }
        pitch = (int32_t)n->anchor + (int32_t)wh_udiv(sum, cnt);
    }
    if (n->nup > n->nin && n->nup >= n->ndn) pitch += 1200;   // most frames an octave away: that octave names it
    else if (n->ndn > n->nin) pitch -= 1200;
    n->end_cents = (uint16_t)pitch;
    if (WH_REF_ON && !n->has_ref) { n->tune = (int16_t)(pitch - 100 * wh_div100(pitch + 50)); }
    int32_t dev, note = wh_name(n, pitch, &dev);
    if (WH_REF_ON && n->has_ref) {
        int32_t tune = n->tune + ((dev < 0 ? dev + 3 : dev) >> 2);   // a quarter of dev, rounded towards zero
        if (tune > 50) tune = 50;
        if (tune < -50) tune = -50;
        n->tune = (int16_t)tune;
    }
    n->has_ref = 1;
    n->end_note = (uint8_t)(note >= WH_NOTE_LO && note <= WH_NOTE_HI ? note : 0);
    n->end_dev = (int16_t)dev;
    n->note = (uint8_t)note; n->dev = (int16_t)dev;
    n->off_lag = (uint8_t)off_lag;
    n->sounding = 0;
    n->gap = 0; n->gnl = 0; n->wait = 0; n->wgap = 0; n->setl = 0; n->outn = 0; n->slip = 0; n->von = 0; n->ugap = 0; n->rq = 0;
}

// The note ends at a gap whose first frame is off frames old: release frames under half the note's level before it
// were not the note's either. The note's first frame (age) always stays its own (whistle 7).
static inline int wh_trim_end(const WhNotes *n, int off) {
    while (off < 15 && off + 1 < (int)n->age) {
        int k = wh_slot(n, off + 1);
        int32_t l = n->lvl[n->bd[k] < 3 ? n->bd[k] : 0];
        if (!n->c[k] || !l || n->lg[k] * 4 + 4 * WH_LV_HALF >= l) break;
        off++;
    }
    return off;
}

// The onset begins lag frames ago; leading frames under half the run's loudest (an attack) are not the note's yet.
static inline int wh_trim_on(const WhNotes *n, int lag, const int32_t *lev) {
    while (lag > 0) {
        int k = wh_slot(n, lag);
        int32_t l = lev[n->bd[k] < 3 ? n->bd[k] : 0];
        if (n->c[k] && (!l || n->lg[k] * 4 + 4 * WH_LV_HALF >= l)) break;
        lag--;
    }
    return lag;
}

// The way from the old note to the new, walked back from age `from`: frames unvoiced or quiet, or more than
// WH_TOL_DEP from the centre ce on the new note's side (slips are passed over). Returns the oldest frame's age on it
// (from - 1 when none); *gapat the newest frame of a gap at its old end, -1 when the way began voiced.
static inline int wh_way(const WhNotes *n, int from, int side, int32_t ce, int *gapat) {
    int dep = from - 1;
    *gapat = -1;
    for (int a = from; a <= 15 && a <= (int)n->age; a++) {
        int k = wh_slot(n, a);
        int32_t e = (int32_t)n->c[k] - ce, ae = wh_abs(e);
        if (!n->c[k] || wh_quiet(n, k)) { if (*gapat < 0) *gapat = a; dep = a; continue; }
        if (wh_abs(ae - 1200) <= WH_TOL_SLIP || wh_abs(ae - 1902) <= WH_TOL_SLIP) continue;   // a slip: no sign
        if (side * e > WH_TOL_DEP) { dep = a; *gapat = -1; continue; }   // on the way (a gap newer is no stop)
        break;
    }
    return dep;
}

static inline int wh_in_range(const WhNotes *n, int32_t mean) {
    int32_t d, nt = wh_name(n, mean, &d);
    return nt >= WH_NOTE_LO && nt <= WH_NOTE_HI;
}

static inline unsigned wh_notes_frame(WhNotes *n, const WhFrame *f) {
    n->head = (uint8_t)((n->head + 1) & 15);
    int h = n->head;
    n->c[h] = f->voiced ? f->cents : 0;
    n->hb[h] = 0;
    int32_t l = wh_loglev(f->level);   // an unvoiced frame's level is used when the tracker gives one (today: 0)
    n->lg[h] = (uint8_t)(f->voiced && l < 1 ? 1 : l);
    n->bd[h] = f->band < 3 ? f->band : 0;   // unvoiced: the band whose level it carries (0 when none)
    {   // the room of the frame's band, and whether the frame is near it (under WH_STOP_ROOM times it)
        int b = n->bd[h];
        uint32_t fl = f->floor, lv = f->level;
        if (!WH_ROOM_LEAST || !n->sounding) {   // between notes: the newest frame's floor; the other bands not known
            n->room[0] = 0; n->room[1] = 0; n->room[2] = 0; n->room[b] = fl;
        } else if (fl && (!n->room[b] || fl < n->room[b])) {
            n->room[b] = fl;                     // in a note: its least floor (the floor creeps up under the note)
        }
        uint32_t rm = n->room[b];
        int cut = rm >= (1u << 28) ? 4 : 0;      // WH_STOP_ROOM * rm under 2^32
        int nearr = rm && (lv >> cut) < (rm >> cut) * (uint32_t)WH_STOP_ROOM;
        n->nr = (uint16_t)((n->nr & ~(1u << h)) | ((unsigned)nearr << h));
    }
    n->cln = (uint16_t)((n->cln & ~(1u << h)) | ((unsigned)(f->voiced && f->clarity <= WH_REA_CLEAN) << h));
    int32_t mean, lev[3];

    if (!n->sounding) {
        if (!n->c[h]) {   // fewer than WH_N_OFF unvoiced frames inside an onset are a dropout
            n->run = 0;
            if (n->ugap < 255) n->ugap++;
            if (n->ugap >= WH_N_OFF) { n->von = 0; n->need = 0; }
            else if (n->von && n->von < 15) n->von++;
            return 0;
        }
        n->ugap = 0;
        if (n->von < 15) n->von++;
        if (n->run < 15) n->run++;
        if (n->run < WH_N_ON || !wh_steady(n, &mean, lev) || !wh_in_range(n, mean)) return 0;
        int lag = n->need ? WH_N_ON - 1 : wh_trim_on(n, n->von - 1, lev);
        wh_begin(n, lag, mean, lev, 1);
        return WH_EV_ON;
    }

    if (n->age < 255) n->age++;
    if (n->pend < 16) n->pend++;
    if (f->rea && WH_REA_SPLIT) { n->rq = 1; n->rqw = (uint8_t)(f->rea - 1); n->rqd = f->rdip; }   // whistle 6
    else if (n->rq) n->rq = (uint8_t)(n->rq < 255 ? n->rq + 1 : 255);
    if (!n->c[h] || wh_quiet(n, h)) {   // a gap: a dropout, a stop or the end
        n->gap++;
        n->run = 0;
        int q = wh_quiet(n, h), st = q && (wh_stop(n, h) ||                 // a quiet frame off the note's
                                            (n->c[h] && wh_abs((int32_t)n->c[h] - (n->cen >> 4)) > WH_TOL_HOLD));   // pitch ends it (legato step)
        if (n->wait && n->wgap < 16) n->wgap++;                         // whistle 7: a gap inside a waited run
        if (q) n->sgap = 0;                                             // a quiet frame not near the room is a
        if (st || !n->lg[h] || !WH_DROP_ON) { n->sgap = 0; n->gnl++; }  // dip; with a level and not quiet: a dropout:
        if (st || n->gap >= (n->gnl ? WH_N_OFF : WH_N_DROP)) {          // the note sounds on
            wh_end(n, wh_trim_end(n, n->gap - 1));
            return WH_EV_OFF;
        }
        return 0;
    }
    if (n->run < 15) n->run++;
    if (n->sgap < 255) n->sgap++;
    int32_t c = n->c[h], ce = n->cen >> 4, d = c - ce, ad = wh_abs(d);
    int slipf = wh_abs(ad - 1200) <= WH_TOL_SLIP || wh_abs(ad - 1902) <= WH_TOL_SLIP;
    n->slip = (uint8_t)(slipf ? (n->slip < 255 ? n->slip + 1 : 255) : 0);
    if (n->wait) {   // waiting on a run: it goes on while its frames stay on its side
        int ws = n->wait > 0 ? 1 : -1;
        if (ws * d >= WH_TOL_STEP && !slipf) n->wait = (int8_t)(n->wait + (n->wait < 15 && n->wait > -15 ? ws : 0));
        else n->wait = 0;   // it came back: a waver
    }

    if (n->rq > (WH_REA_PITCH ? WH_N_ON : 1)) {   // whistle 6: the re-attack's new syllable, WH_N_ON frames on
        int wa = WH_REA_PITCH ? WH_N_ON : 1;
        unsigned ring = (unsigned)n->cln | ((unsigned)n->cln << 16);   // the newest WH_N_ON slots' clean bits
        int clean = !WH_REA_PITCH || ((ring >> (h + 16 - (WH_N_ON - 1))) & ((1u << WH_N_ON) - 1)) != 0;
        int ok = n->rq == wa + 1 && n->run >= wa && clean;
        n->rq = 0;
        if (ok && WH_REA_PITCH) ok = wh_steady(n, &mean, lev);
        else if (ok) { mean = c; lev[0] = 4 * n->lg[h]; lev[1] = lev[0]; lev[2] = lev[0]; }   // the mutation: this frame
        if (ok && wh_abs(mean - ce) <= WH_TOL_HOLD && wh_in_range(n, mean)) {
            // the new note's first frame: the one after the re-attack's (wa frames ago, its age wa - 1); the old note's
            // end: the first frame whose snapshot (the start of its round) lies in the closure, rqd windows before the
            // attack's window rqw of the re-attack's round: ceil((rqw - rqd) / 4) rounds after that frame; never
            // after the new note's first frame (whistle 7)
            int on = wa - 1, off = wa - ((n->rqw - n->rqd + 3) >> 2);
            if (off > 15) off = 15;
            if (off < on) off = on;
            if (off < (int)n->age) {   // the old note keeps a frame
                wh_end(n, wh_trim_end(n, off));
                wh_begin(n, on, mean, lev, 0);
                n->reon = 1;
                return WH_EV_OFF | WH_EV_ON;
            }
        }
    }
    if (n->run >= WH_N_ON && wh_steady(n, &mean, lev)) {   // a new note?
        int up = 0, down = 0;
        int32_t step = n->sgap <= WH_N_ON + 2 ? WH_TOL_STEP_GAP : WH_TOL_STEP;   // just after a gap: a smaller step
        for (int a = 0; a < WH_N_ON; a++) {
            int32_t e = (int32_t)n->c[wh_slot(n, a)] - ce;
            up += e >= step;
            down += e <= -step;
        }
        int32_t am = wh_abs(mean - ce);
        int slipm = wh_abs(am - 1200) <= WH_TOL_SLIP || wh_abs(am - 1902) <= WH_TOL_SLIP;
        int side = up == WH_N_ON ? 1 : -1;
        int settle = 0;
        if (WH_SETTLE_ON && n->sil && (int)n->age - (WH_N_ON - 1) < WH_SETTLE && n->age <= 15) {   // the scoop still
            int32_t c0 = n->c[wh_slot(n, n->age)];                                                  // settling?
            settle = c0 && side * (ce - c0) >= WH_TOL_APPROACH && am <= WH_SETTLE_REACH &&
                     lev[n->bd[h]] + 4 * WH_LV_SETTLE >= n->lvl[n->bd[h]];
        }
        if ((up == WH_N_ON || down == WH_N_ON) && settle && !slipm) {
            n->cen = mean << 4;
            n->setl = 1;   // (or a voice's waver from its first frames: then it may swing twice as far back)
            ce = mean; d = c - ce; ad = wh_abs(d);
            if (WH_HIST_RUN) {   // the frames before were the scoop: the name starts again from this run
                int32_t an = mean - (WH_BINS << (WH_BIN_SHIFT - 1));
                n->anchor = (uint16_t)(an < 0 ? 0 : an);
                for (int i = 0; i < WH_BINS; i++) n->hist[i] = 0;
                for (int i = 0; i < 16; i++) n->hb[i] = 0;
                n->nh = 0;
                n->hfrom = (uint8_t)(n->age - (WH_N_ON - 1));
            }
        } else if ((up == WH_N_ON || down == WH_N_ON) && wh_in_range(n, mean)) {
            int run = WH_N_ON;   // the frames of the run on the new note's side
            if (WH_WAVER_ON && !slipm && am < (n->setl ? 2 * WH_TOL_LEGATO : WH_TOL_LEGATO) &&
                step == WH_TOL_STEP) {   // a waver, or a step?
                if (!n->wait) { n->wait = (int8_t)(side * WH_N_ON); n->wgap = 0; }
                run = n->wait * side;
                if (run < WH_PATIENT) goto held;
            }
            int gapat;
            int dep = wh_way(n, run, side, ce, &gapat);
            // an octave or a twelfth away: a leap when a way led there (a slide, a gap), else a slip of the tracker
            // unless it lasts 2 * WH_N_ON frames: then the leap was at the slips' first frame (whistle 7;
            // slip <= age, the clamp only bounds)
            if (slipm && n->slip < 2 * WH_N_ON && dep < WH_N_ON) goto held;
            int on, leap = 0;
            if (slipm && dep < WH_N_ON) {
                dep = n->slip - 1;
                if (dep > 15) dep = 15;
                if (dep >= (int)n->age) dep = (int)n->age - 1;
                leap = 1;
            }
            if (gapat >= 0) on = wh_trim_on(n, gapat - 1, lev);
            else on = leap || dep - (run - 1) < WH_SLIDE ? dep : run - 1;
            wh_end(n, dep);
            wh_begin(n, on, mean, lev, 0);
            return WH_EV_OFF | WH_EV_ON;
        }
    }
held:
    n->gap = 0; n->gnl = 0;
    if (ad <= WH_TOL_HOLD) {
        n->outn = 0;
    } else if (!slipf && ++n->outn >= WH_LONG_OUT) {   // a long slide or a wander: the note ended where it left
        int gapat, dep = wh_way(n, 1, d > 0 ? 1 : -1, ce, &gapat), near = 0;
        wh_end(n, dep);
        while (WH_WAVER_ON && near < dep) {   // the newest frames near this one: a new note wavering ...
            int32_t ca = n->c[wh_slot(n, near + 1)];
            if (!ca || wh_abs(ca - c) > WH_TOL_HOLD) break;
            near++;
        }
        if (near >= WH_N_ON - 1 && dep - near < WH_SLIDE - 2) n->von = (uint8_t)(dep + 1);   // ... after a short way:
        else n->need = 1;   // its onset is the way. A long slide: the next note begins at its first steady frame
        return WH_EV_OFF;
    }
    int keep = n->wait < 0 ? -n->wait : n->wait;   // a run waited on is not taken into the note yet, nor the gap
    if (keep) keep += n->wgap;                     // frames inside it
    while (n->pend > WH_DELAY && n->pend > keep) { wh_confirm(n, n->pend - 1); n->pend--; }
    int32_t dv, nt = wh_name(n, n->cen >> 4, &dv);
    n->note = (uint8_t)nt; n->dev = (int16_t)dv;
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Whistle 6: the count-in's listener, between the tracker and the finder. The
// stage says each frame where the take is: 0 the count-in's first beats, 1 its last 2 beats (the drones' window), 2
// after it. During the count-in it learns the steady tones and lets no event out. A tone: a pitch within WH_DRONE_TOL
// cents of its running mean, in one band, not begun at a rise of its band (WhFrame.rage), nor reached with no
// unvoiced frame between from a tone of its band that was (whistle 7: the second note of a legato hum;
// a real drone first heard right after such a hum is not learned either); a drone: such tones of one band within
// 2 WH_DRONE_TOL of each other (a weak tone's pitch wanders) voiced together in WH_DRONE_COVER4 / 4 of the window's
// frames or more. After the count-in a frame at a drone's pitch, in its band, not over twice the drone's loudest level
// in the window (6 dB, WH_DRONE_SHIFT) is silence (the room's level); and until the take has begun, an on is let out
// only when the note began after the count-in and rose: its band rose within its on_lag + WH_RISE_NEAR rounds, or a
// frame of the WH_RISE_NEAR before its first was silence (the count-in's frames included, as they were voiced) and the
// note is louder than the band's drones (a note over a drone in its own band rises from it by less than the band's
// rise).
enum {
    WH_DRONES = 4,          // tones kept during the count-in
    WH_DRONE_TOL = 50,      // cents
    WH_DRONE_SHIFT = 1,     // a frame at a drone's pitch counts when its level >> 1 is over the drone's (6 dB)
    WH_DRONE_COVER4 = 1,    // a drone: voiced at its pitch in 1/4 of the window's frames or more
    WH_RISE_NEAR = 4,       // rounds
    WH_DRONE_ON = 1,        // 1; 0 only in the mutation tests: no frame is silenced
    WH_CIN_ON = 1,          // 1; 0 only in the mutation tests: the count-in lets the events out (a note begun in it too)
    WH_START_RISE = 1       // 1; 0 only in the mutation tests: any on starts the take
};
struct WhTone {
    uint16_t c;             // cents (0: an empty slot)
    uint8_t  band, born;    // its band; 1 when its first frame was at a rise (rage <= WH_RISE_NEAR), or followed a
                            // frame of such a tone of its band (whistle 7)
    uint16_t n, isd;        // its frames in the window; 1 when kept as a drone (after the count-in)
    uint32_t lev;           // its loudest level in the window
};
struct WhListen {
    WhTone   d[WH_DRONES];
    uint16_t wn;            // the window's frames
    uint8_t  phase, drones; // the last frame's phase; the drones kept
    uint8_t  rage, aft;     // the last frame's WhFrame.rage; frames since the count-in ended (255 at most)
    uint32_t vh;            // the frames' voicing, as the finder read them: bit i, i frames ago
    uint32_t lev;           // the last frame's level, before the drone rule
    uint32_t dlev[3];       // each band's loudest drone (0: none)
    uint8_t  band, last;    // the last frame's band; in the count-in, 1 + the slot of the tone the last frame fed (0:
                            // that frame was unvoiced; whistle 7)
    uint16_t pad2;
    uint8_t  started, pad;  // 1 once an on was let out after the count-in
};
static inline void wh_listen_reset(WhListen *L) {
    for (int i = 0; i < WH_DRONES; i++) { L->d[i].c = 0; L->d[i].band = 0; L->d[i].born = 0; L->d[i].n = 0; L->d[i].isd = 0; L->d[i].lev = 0; }
    L->wn = 0; L->phase = 0; L->drones = 0; L->rage = 255; L->aft = 0; L->vh = 0; L->lev = 0;
    L->dlev[0] = 0; L->dlev[1] = 0; L->dlev[2] = 0; L->band = 0; L->last = 0; L->pad2 = 0; L->started = 0; L->pad = 0;
}
// The frame, before the finder (phase as above). At most about 60 operations.
static inline void wh_listen_frame(WhListen *L, WhFrame *f, int phase) {
    L->rage = f->rage; L->lev = f->level; L->band = f->band;
    L->vh <<= 1;
    if (phase < 2) {
        L->vh |= f->voiced ? 1u : 0u;   // whistle 7: the count-in's frames as heard (a note held over its end)
        L->phase = (uint8_t)phase;
        if (phase == 1 && L->wn < 65535) L->wn++;
        if (!f->voiced) { L->last = 0; return; }
        int k = -1, e = -1, w = 0;
        for (int i = 0; i < WH_DRONES; i++) {
            if (!L->d[i].c) { if (e < 0) e = i; continue; }
            if (k < 0 && L->d[i].band == f->band && wh_abs((int32_t)f->cents - (int32_t)L->d[i].c) <= WH_DRONE_TOL) k = i;
            if (L->d[i].n < L->d[w].n || !L->d[w].c) w = i;
        }
        if (k < 0) {   // a new tone: an empty slot, else the one with the fewest frames in the window (the lowest slot
                       // among equals: slot 0 in the first beats); born when the last frame fed a born tone of its band,
                       // that slot's own too (its born is read before the new tone takes the slot)
            k = e >= 0 ? e : w;
            int lk = (int)L->last - 1;
            int inh = lk >= 0 && L->d[lk].c && L->d[lk].born && L->d[lk].band == f->band;
            L->d[k].c = f->cents; L->d[k].band = f->band; L->d[k].born = (uint8_t)(f->rage <= WH_RISE_NEAR || inh);
            L->d[k].n = 0; L->d[k].lev = 0;
        }
        L->d[k].c = (uint16_t)((int32_t)L->d[k].c + (((int32_t)f->cents - (int32_t)L->d[k].c) >> 3));
        L->last = (uint8_t)(k + 1);
        if (phase == 1) {
            if (L->d[k].n < 65535) L->d[k].n++;
            if (f->level > L->d[k].lev) L->d[k].lev = f->level;
        }
        return;
    }
    if (L->phase < 2) {   // the count-in ended: the drones settled (at most 16 pairs)
        int m = 0;
        for (int i = 0; i < WH_DRONES; i++) {
            const WhTone *a = &L->d[i];
            uint32_t n = 0;
            for (int j = 0; j < WH_DRONES; j++) {
                const WhTone *o = &L->d[j];
                if (o->c && !o->born && o->band == a->band && wh_abs((int32_t)o->c - (int32_t)a->c) <= 2 * WH_DRONE_TOL) n += o->n;
            }
            int dr = a->c && !a->born && L->wn && n * 4u >= (uint32_t)L->wn * WH_DRONE_COVER4;
            L->d[i].isd = (uint16_t)dr; m += dr;
            if (dr && a->band < 3 && a->lev > L->dlev[a->band]) L->dlev[a->band] = a->lev;
        }
        L->drones = (uint8_t)m; L->phase = 2;
    }
    if (L->aft < 255) L->aft++;
    L->vh |= f->voiced;
    if (!WH_DRONE_ON || !L->drones || !f->voiced) return;
    for (int i = 0; i < WH_DRONES; i++)
        if (L->d[i].isd && L->d[i].band == f->band && wh_abs((int32_t)f->cents - (int32_t)L->d[i].c) <= WH_DRONE_TOL &&
            (f->level >> WH_DRONE_SHIFT) <= L->d[i].lev) {
            f->voiced = 0; f->cents = 0; f->clarity = 256; f->level = f->floor;   // silence: the room's level
            L->vh &= ~1u;
            return;
        }
}
// The finder's events for the frame, after it: none in the count-in; after it, until the take began, an on only when
// it rose.
static inline unsigned wh_listen_events(WhListen *L, unsigned ev, const WhNotes *n) {
    if (L->phase < 2 && WH_CIN_ON) return 0;
    if (L->started) return ev;
    ev &= ~(unsigned)WH_EV_OFF;   // a note before the take's first (begun in the count-in, or not risen) ends unheard
    unsigned lag = n->on_lag, gap = ~(L->vh >> (lag + 1)) & ((1u << WH_RISE_NEAR) - 1u);
    if (L->band < 3 && L->lev <= L->dlev[L->band]) gap = 0;   // a drone's frame let through is not a note's rise
    if ((ev & WH_EV_ON) && ((WH_START_RISE && (unsigned)L->rage > lag + WH_RISE_NEAR && !gap) || (WH_CIN_ON && lag >= L->aft)))
        ev &= ~(unsigned)WH_EV_ON;   // not risen, or begun in the count-in
    if (ev & WH_EV_ON) L->started = 1;
    return ev;
}
