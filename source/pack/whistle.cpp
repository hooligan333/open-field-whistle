// whistle, version 7: a level-6 pack, a sequencer for the
// synth that takes a melody from the microphone. A sound stage at the master's input reads the firmware's input
// block, finds the notes and hands them to the frame as words stamped in q (a 1/128 note) by the frame they began
// or ended in; the frame keeps the take as heard and tidies it at its end (one tuning, ornaments joined,
// the whistler's pulse fitted to the unit's when T4 says "tidy"), then lays it on the piece; the knobs mend single
// notes; a held key plays the piece in a loop. Whistle 3: with the scale auto the take's root found is
// the piece's; shift + T4 toggles the listening mode (any, whistle), kept in the file and handed to the tracker
// at each arming.
//
// Threads (H = the tree's module/build_r6e_card.h):
//   whistle_frame    display thread, once a frame (H:309): the take, the editor, the file, the log, the page.
//                    The only caller of op1f_log, op1f_read, op1f_write, op1f_paint_*, op1f_page_stand_in.
//   whistle_input    key thread or audio thread (H:452-459): only adds to its counts. Calls nothing.
//   whistle_shown    display thread, outside the frame call (H:333-334): one word. Calls nothing.
//   whistle_playing  the same: answers from two words. Calls nothing.
//   whistle_tick     the firmware's sequencer thread (H:327): note on, note off, mask, unmask only.
//   whistle_key      the thread that brings the key (key, audio or MIDI): note on, note off, mask, unmask only.
//   whistle_run      key thread, a MIDI handler's or the start thread: mask, unmask only.
//   whistle_block    audio thread, once a block of 64 frames (H:737): calls nothing.
// Freestanding: no standard library, no / or %, no float, no 64-bit type, no static constructor (every word starts
// at 0 in the zeroed data, or at a constant). The audio thread logs, allocates and waits for nothing. Note calls are
// never made inside a mask section. Large buffers are static.
//
// Host hooks (nothing in the pack's build): WH_BETWEEN(at) at every point where the design lets another
// thread come between (the numbers below, BETWEEN_*; the player's own points come as 10 + its WH_AT_*);
// WH_INPUT_BLOCK, the firmware's input block, which the host build replaces by a pointer its sim sets.

#include "build_r6e_card.h"
#include "../core/wh_types.h"
#include "../core/wh_tables.h"
#include "../core/wh_track.h"
#include "../core/wh_notes.h"

typedef unsigned int u32;

// The card the builder writes from recipe.json (pack/whistle_card.s), and the asks' numbers in its list.
extern "C" const Op1fCard op1f_card_whistle OP1F_NAMED("op1f_card_whistle");
#define CARD (&op1f_card_whistle)
enum { ASK_SEQUENCER = 0, ASK_STAGE = 1 };

// ==== HOST HOOKS ======================================================================================================
#ifndef WH_BETWEEN
#define WH_BETWEEN(at) ((void)0)
#endif
enum {
    BETWEEN_DROP_OFF = 1,      // key or tick: the drop's list taken, before each of its note offs
    BETWEEN_KEY_ADDED = 2,     // key, a down while listening: the entry added, before its note on
    BETWEEN_KEY_ON = 3,        // the same: after the note on, before `began` is written
    BETWEEN_KEY_UP = 4,        // key, an up: the entry taken out, before its note off
    BETWEEN_KEY_PLAY = 5,      // key, a down while not listening: before the mask
    BETWEEN_KEY_REPLACE = 6,   // key, a down whose key and from were held: the old entry taken out, before its note off
    BETWEEN_TICK_DROP = 9,     // tick: the drop done, before the player reads top, listen and aud
    BETWEEN_ARM_RESET = 20,    // frame, arming: after reset_ask, after ev_r, after the take's arm, after listen,
    BETWEEN_ARM_RING = 21,     //   after drop_ask
    BETWEEN_ARM_TAKE = 22,
    BETWEEN_ARM_LISTEN = 23,
    BETWEEN_ARM_DROP = 24,
    BETWEEN_END_CLOSE = 25,    // frame, the take's end: after the open note's close, after listen, after drop_ask
    BETWEEN_END_LISTEN = 26,   //   (the tidying comes next, on the frame's own words), after the copy into the piece
    BETWEEN_END_DROP = 27,
    BETWEEN_END_COPY = 28,
    BETWEEN_RING_WORD = 29,    // frame: before each word of the ring is taken
    BETWEEN_END_START = 30     // frame, the take's end: first, before live_cen and the ring's count are read
};
#ifndef WH_PLAY_BETWEEN
#define WH_PLAY_BETWEEN(at) WH_BETWEEN(10 + (at))
#endif

// The firmware's input block (found on a unit by a probe pack that logged it): 128 words, left and right in
// turn, Q1.31, OS 1.7.3 only. The pack's one firmware address, read and never written.
#ifndef WH_INPUT_BLOCK
#define WH_INPUT_BLOCK ((const int*)0x119025a0u)
#endif

// The parts. wh_edit.h's mask sections are the base's (the frame is the editor's only caller).
static u32 edit_was;
#define WH_MASK() (edit_was = op1f_mask())
#define WH_UNMASK() op1f_unmask(edit_was)
#include "../parts/wh_piece.h"
#include "../parts/wh_edit.h"
#include "../parts/wh_play.h"
#include "../parts/wh_take.h"
#include "../parts/wh_page.h"

// The listening modes are the tracker's (the page's words and the file's byte hold the same numbers).
static_assert(WH_MODE_ANY == 0 && WH_MODE_WHISTLE == 1 && WH_LISTEN_MODES == 2, "the modes' numbers");

static const char LOG_FILE[] = "op1f/whistle.cpp";             // the log shows "whistle"
static const char FILE_NAME[] = "whistle.bin";
enum { FRAME_LEVEL_4 = 40, BLOCK_LEVEL_6 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32, INPUT_LEVEL_4 = 40 };
enum {
    HELD_MOST = 8,             // the keys the pack holds
    FILE_ROOM = 280,           // read room: a file of 273 to 280 bytes is read and refused by its size
    READ_TRIES = 60,           // NOT_NOW or FAILED at the read: tried again each frame, so many times
    WRITE_QUIET = 90,          // frames without a change before a write
    WRITE_AGAIN = 60,          // frames after an OP1F_NOT_NOW before the next try
    STAGE_ZERO_END = 60,       // frames of op1f_stage answering 0 that end a take
    SILENT_BLOCKS = 689,       // a second of blocks: "no input"
    NOTICE_FRAMES = 180,       // three seconds of the notice after a take (it ended by itself; what the tidying did)
    EDIT_LOG_FRAMES = 30,      // at most one edit line in 30 frames
    TEN_SECONDS = 600,         // frames
    OPEN_NEAR = 150            // whistle 7: the running centre closes the open note when this near its note, cents
};

// ==== THE WORDS SHARED BETWEEN THREADS (each one writer, or written inside the mask) ===========
// frame -> stage, key, tick. mode_ask: the arming's listening mode, written before reset_ask moves; the stage
// hands it to the tracker before the reset it takes (the tracker stays the audio thread's alone).
static volatile u32 listen, reset_ask, drop_ask, aud, mode_ask;
// the piece: the frame writes (more than one word inside the mask); tick and key read. The empty state at start
// (wh_piece.h: n 0, loop 32, quant 1, scale 0, root 0, tidy 1).
static WhPiece piece = { { 0 }, 0u, 32u, 1u, 0u, 0u, 1u };
// stage -> frame. live_q: the stage's time in q (16 bits); live_period: the period it was handed last.
static volatile u32 live_cin;   // whistle 6: the count-in's beats done since the reset (4: over)
static volatile u32 live_cen;   // whistle 7: the running note's centre, absolute cents (0: none)
static volatile u32 stage_calls, ev[WH_RING], ev_w, live_a, live_b, live_level, live_tune, live_q, live_period,
                    voiced_frames, zero_blocks, reset_done;   // reset_done: the reset_ask the stage last took
// key, tick (the drop), run (the emptying): each inside the mask. held[]: newest last.
struct Held { u32 key, from, note, velocity, listening, began, serial; };
static volatile Held held[HELD_MOST];
static volatile u32 held_n, top, keys_down, key_events, generation, drop_seen, key_serial;
// run (inside the mask) -> tick, frame, playing
static volatile u32 epoch;
// tick -> frame, playing (playing and unit are volatile in WhPlay; epoch_seen is read by `playing` only)
static WhPlay play;
// shown -> frame
static volatile u32 shown_word;
// input (only adds) -> frame
static volatile u32 in_t[4], in_clear, in_mode, in_turn[4], in_turn_s[4];   // in_t: T1 to T4; in_mode: shift + T4

// ==== THE STAGE (audio thread) ====================================================================================
static WhTrack track;                 // the cores' states: static, not on the audio thread's stack
static WhNotes notes;
static WhListen lis;                  // whistle 6: the count-in's listener, between the two
static WhStage stage;
static u32 reset_seen;
static u32 tone_at_reset;    // the audio thread's own: 1 when the arming was a quiet one

static inline void ring_put(u32 word) {
    ev[ev_w & (u32)(WH_RING - 1)] = word;  // the word first, then the count: the frame reads the count first
    ev_w = ev_w + 1u;
}

extern "C" void whistle_block(const Op1fBlock* now) OP1F_NAMED("whistle_block");
extern "C" void whistle_block(const Op1fBlock* now) {
    stage_calls = stage_calls + 1u;                                        // 1
    // Only blocks of 64 frames at level 6 are known. The card needs level 6, whose stage is handed 64 frames in every
    // call (H:735-739), so no other block comes; if one did, it is left out whole: its buffers are not read, and the
    // quiet run neither grows nor breaks.
    if (now->bytes < (u32)BLOCK_LEVEL_6 || now->frames != 64u) return;
    // In every call, listening or not: `left` is a copy of the unit's own sum before the master effect
    // (a stage that listens is handed one in every call). The quiet run and key_now; the only reading of `left`.
    wh_stage_sum(&stage, now->left, keys_down, key_events);
    if (listen == 0u) return;
    u32 r = reset_ask;                                                     // 2
    if (r != reset_seen) {
        reset_seen = r;
        wh_track_mode(&track, (int)mode_ask);                              // the arming's mode, before the reset
        wh_track_reset(&track);
        wh_notes_reset(&notes);
        wh_listen_reset(&lis);
        tone_at_reset = wh_stage_tone_ok(&stage);                          // quiet or careful, said once an arming
        wh_stage_reset(&stage);                                            // q, acc, frame times, zero_blocks 0; the mute set
        live_cen = 0;                                                      // no note sounds yet in this take
    }
    u32 period = now->period;
    u32 t = wh_stage_time(&stage, period);                                 // 3: the time in q
    live_q = t;                                                            // every call (the take's clock)
    live_period = period;
    u32 phase = wh_stage_cin(&stage);                                      // whistle 6: the count-in; its end ends the arming's mute
    live_cin = stage.cin;
    u32 muted = wh_stage_mute(&stage, now->left, keys_down, key_events);  // 4
    const int* in = WH_INPUT_BLOCK;
    zero_blocks = wh_stage_silence(&stage, in);                            // 5
    reset_done = reset_seen;                                               // this take's zero_blocks written
    WhFrame f;
    wh_track_tone_ok(&track, (int)tone_at_reset);                          // as the arming was, for all its warm rounds
    if (!wh_track_block(&track, (const int32_t*)in, &f)) return;          // 6: every 16th call answers
    // 7. Whistle 7: the arming's mute silences frames only after the count-in; in it
    // they reach the listener and the finder as heard (nothing said in the count-in makes an event). A key's mute
    // silences them in the count-in too, so the key's own note is not learned there as a drone.
    if (muted && (phase == 2u || wh_stage_key_mute(&stage))) f.voiced = 0;
    wh_listen_frame(&lis, &f, (int)phase);                                 // whistle 6: the drones learned, then silence
    wh_stage_frame(&stage, t);                                             // this frame's time
    u32 e = wh_listen_events(&lis, wh_notes_frame(&notes, &f), &notes);   // none in the count-in; then the first must rise
    // An off first, stamped with the time of the frame off_lag back, its value the ended note's sung pitch in
    // cents (0: the finder drops it); then an on, stamped on_lag back, its value the running note (for the page).
    if (e & (u32)WH_EV_OFF)
        ring_put(wh_event_word(WH_KIND_OFF, notes.end_note != 0u ? (u32)notes.end_cents : 0u, wh_stage_stamp(&stage, notes.off_lag)));
    if (e & (u32)WH_EV_ON)                                                 // whistle 6: a re-attack's on says so
        ring_put(wh_event_word(WH_KIND_ON, (u32)notes.note | (notes.reon ? (u32)WH_EV_REATTACK : 0u), wh_stage_stamp(&stage, notes.on_lag)));
    live_a = ((u32)f.seq & 0xffu) << 24 | muted << 18 | ((u32)notes.sounding & 1u) << 17 | ((u32)f.voiced & 1u) << 16 |
             ((u32)f.cents & 0xffffu);
    live_b = (u32)notes.note << 16 | ((u32)(int)notes.dev & 0xffffu);
    live_level = f.level;
    live_tune = (u32)(int)notes.tune;
    live_cen = notes.sounding && notes.cen > 0 ? (u32)(notes.cen >> 4) : 0u;   // whistle 7: one word, after the frame's words
    if (f.voiced && !muted) voiced_frames = voiced_frames + 1u;
}

// ==== THE KEYS, THE TICK, RUN, PLAYING ========================================================================
// Inside the mask: top and keys_down found again from the list.
// The flags of a listening key's own note: a key that came from MIDI is not sent back out over MIDI;
// its end is given the same flags as its begin.
static inline u32 key_flags(u32 from) { return from == (u32)OP1F_FROM_MIDI ? (u32)OP1F_NOTE_NO_MIDI : 0u; }

static inline void held_found_again() {
    u32 n = held_n, t = 0;
    for (u32 i = 0; i < n; i++)
        if (!held[i].listening) t = (generation & 0xffffu) << 16 | (held[i].velocity & 0xffu) << 8 | (held[i].note & 0xffu);
    top = t;
    keys_down = n;
}

// The drop: when drop_ask moved, the list emptied inside the mask and the notes of the entries with `began`
// ended after it. The key callback and the tick both call it first; whichever comes first acts once.
static void drop_if_asked() {
    if (drop_ask == drop_seen) return;
    u32 ended[HELD_MOST], k = 0;
    u32 was = op1f_mask();
    u32 d = drop_ask;
    if (d != drop_seen) {
        u32 n = held_n;
        for (u32 i = 0; i < n && i < (u32)HELD_MOST; i++)
            if (held[i].began) ended[k++] = key_flags(held[i].from) << 8 | (held[i].note & 0xffu);   // its flags kept
        held_n = 0; top = 0; keys_down = 0;
        drop_seen = d;
    }
    op1f_unmask(was);
    for (u32 i = 0; i < k; i++) {
        WH_BETWEEN(BETWEEN_DROP_OFF);
        (void)op1f_note_off(CARD, ended[i] & 0xffu, ended[i] >> 8);
    }
}

static inline void held_add(u32 key, u32 from, u32 note, u32 velocity, u32 listening, u32 serial) {   // inside the mask
    u32 n = held_n;
    held[n].key = key; held[n].from = from; held[n].note = note; held[n].velocity = velocity;
    held[n].listening = listening; held[n].began = 0; held[n].serial = serial;
    held_n = n + 1u;
}

// Inside the mask: the entry matched by `key` and `from` (a keyboard key and a MIDI note can share a key), or
// held_n when there is none.
static inline u32 held_find(u32 key, u32 from) {
    u32 n = held_n;
    for (u32 i = 0; i < n; i++)
        if (held[i].key == key && held[i].from == from) return i;
    return n;
}

// Inside the mask: entry i taken out, the newer ones moved down, top and keys_down found again.
static inline void held_take_out(u32 i) {
    u32 n = held_n;
    for (u32 j = i + 1u; j < n; j++) {
        held[j - 1u].key = held[j].key; held[j - 1u].from = held[j].from; held[j - 1u].note = held[j].note;
        held[j - 1u].velocity = held[j].velocity; held[j - 1u].listening = held[j].listening;
        held[j - 1u].began = held[j].began; held[j - 1u].serial = held[j].serial;
    }
    held_n = n - 1u;
    held_found_again();
}

// A down whose key and from are already in the list takes that entry's place (a MIDI source can send two downs
// and one up): the old entry taken out inside the mask, its note ended after the mask if it had `began`.
static void held_replace(u32 key, u32 from) {
    u32 began = 0, note = 0;
    u32 was = op1f_mask();
    u32 i = held_find(key, from);
    if (i < held_n) { began = held[i].began; note = held[i].note; held_take_out(i); }
    op1f_unmask(was);
    if (!began) return;
    WH_BETWEEN(BETWEEN_KEY_REPLACE);
    (void)op1f_note_off(CARD, note, key_flags(from));                     // as it was begun
}

static int key_down(const Op1fKey* event) {
    u32 key = (u32)event->key, from = event->from, note = event->note, velocity = event->velocity;
    if (note > 127u || velocity == 0u || velocity > 127u) return 0;
    held_replace(key, from);                                               // then the down goes on as any down
    if (listen == 0u) {
        if (piece.n == 0u) return 0;                                      // no piece: the keyboard plays the synth
        WH_BETWEEN(BETWEEN_KEY_PLAY);
        u32 was = op1f_mask();
        u32 n = held_n, any = 0;
        if (n >= (u32)HELD_MOST) { op1f_unmask(was); return 0; }        // a ninth key
        for (u32 i = 0; i < n; i++)
            if (!held[i].listening) any = 1;
        if (!any) {
            u32 g = (generation + 1u) & 0xffffu;
            generation = g != 0u ? g : 1u;
        }
        held_add(key, from, note, velocity, 0, 0);
        held_found_again();
        op1f_unmask(was);
        return 1;
    }
    u32 was = op1f_mask();                                                 // listening: the pack sounds the key
    key_events = key_events + 1u;                                          // the stage's mute begins here
    if (held_n >= (u32)HELD_MOST) { op1f_unmask(was); return 0; }
    u32 serial = key_serial + 1u;
    key_serial = serial;
    held_add(key, from, note, velocity, 1, serial);
    held_found_again();
    op1f_unmask(was);
    WH_BETWEEN(BETWEEN_KEY_ADDED);
    int on = op1f_note_on(CARD, note, velocity, key_flags(from));       // from MIDI: not sent back out
    WH_BETWEEN(BETWEEN_KEY_ON);
    if (on == 0) return 1;                                                 // refused: began stays 0
    u32 found = 0;
    was = op1f_mask();
    u32 n = held_n;
    for (u32 i = 0; i < n; i++)
        if (held[i].serial == serial && held[i].listening) { held[i].began = 1; found = 1; }
    op1f_unmask(was);
    if (!found) (void)op1f_note_off(CARD, note, key_flags(from));         // a drop or a STOP came between
    return 1;
}

static void key_up(const Op1fKey* event) {                               // matched by key and from
    u32 found = 0, began = 0, note = 0;
    u32 was = op1f_mask();
    u32 i = held_find((u32)event->key, event->from);
    if (i < held_n) { began = held[i].began; note = held[i].note; found = 1; held_take_out(i); }
    op1f_unmask(was);
    WH_BETWEEN(BETWEEN_KEY_UP);
    if (found && began) (void)op1f_note_off(CARD, note, key_flags(event->from));   // as it was begun
}

extern "C" int whistle_key(const Op1fKey* event) OP1F_NAMED("whistle_key");
extern "C" int whistle_key(const Op1fKey* event) {
    if (event->bytes < (u32)KEY_LEVEL_5) return 0;
    drop_if_asked();
    if (event->what == (u32)OP1F_DOWN) return key_down(event);
    if (event->what == (u32)OP1F_UP) key_up(event);
    return 1;
}

// The player's calls (wh_play.h): the base's note calls and the single-word read of the epoch.
static int play_on(unsigned note, unsigned velocity) { return op1f_note_on(CARD, note, velocity, 0); }
static void play_off(unsigned note) { (void)op1f_note_off(CARD, note, 0); }
static unsigned play_epoch() { return epoch; }
static const WhCalls CALLS = { play_on, play_off, play_epoch };

extern "C" void whistle_tick(const Op1fTick* now) OP1F_NAMED("whistle_tick");
extern "C" void whistle_tick(const Op1fTick* now) {
    u32 jumped = now->bytes >= (u32)TICK_LEVEL_5 ? now->jumped : 0u;
    drop_if_asked();
    WH_BETWEEN(BETWEEN_TICK_DROP);
    wh_play_tick(&play, &piece, &CALLS, top, listen, aud, jumped);       // the epoch is read first in there
}

extern "C" void whistle_run(unsigned host, unsigned how) OP1F_NAMED("whistle_run");
extern "C" void whistle_run(unsigned host, unsigned how) {
    (void)host;
    if (how != (u32)OP1F_RUN_STOP) return;                                // ON does nothing
    u32 was = op1f_mask();
    epoch = epoch + 1u;
    held_n = 0; top = 0; keys_down = 0;                                    // the base ends the notes after we return
    op1f_unmask(was);
}

extern "C" int whistle_playing(unsigned host) OP1F_NAMED("whistle_playing");
extern "C" int whistle_playing(unsigned host) {
    (void)host;
    if (play.epoch_seen != epoch) return 0;
    return play.playing != 0u ? 1 : 0;
}

// ==== SHOWN ===========================================================================================================
extern "C" void whistle_shown(unsigned where, unsigned how) OP1F_NAMED("whistle_shown");
extern "C" void whistle_shown(unsigned where, unsigned how) {
    (void)where;
    shown_word = how;
}

// ==== 7. INPUT ========================================================================================================
extern "C" int whistle_input(const Op1fInput* event) OP1F_NAMED("whistle_input");
extern "C" int whistle_input(const Op1fInput* event) {
    if (event->bytes < (u32)INPUT_LEVEL_4 || event->mine == 0u) return 0;
    u32 what = event->what, key = event->key;
    if (what == (u32)OP1F_TURN) {
        if (key > 3u) return 0;
        if (event->shift) in_turn_s[key] = in_turn_s[key] + (u32)event->turn;
        else in_turn[key] = in_turn[key] + (u32)event->turn;
        return 1;
    }
    if (!((key >= 6u && key <= 9u) || (key >= 54u && key <= 57u) || (key >= 61u && key <= 64u))) return 0;
    if (what == (u32)OP1F_DOWN && key >= 6u && key <= 9u) in_t[key - 6u] = in_t[key - 6u] + 1u;   // T1 to T4
    else if (what == (u32)OP1F_DOWN_SHIFT && key == 8u) in_clear = in_clear + 1u;
    else if (what == (u32)OP1F_DOWN_SHIFT && key == 9u) in_mode = in_mode + 1u;     // shift + T4
    return 1;
}

// ==== THE FRAME (display thread): THE TAKE, THE EDITOR, KEPT, THE PAGE, THE LOG ====================
static WhTake take;                    // the notes as heard (start, length in q, cents), the state, t0, the open note
static u32 heard[WH_NOTES_MOST];       // the same notes as note words, for the page (wh_take_heard at each close)
static u32 tidy_out[WH_NOTES_MOST];    // the tidied words (wh_take_tidy) for wh_edit_take
static WhTidy tidy_rep;                // what the tidying did: the log's line and the notice
static u32 fno;                        // the frame's own count of its calls
static u32 sel;
static u32 ev_r;
static u32 seen_t[4], seen_clear, seen_mode, seen_turn[4], seen_turn_s[4];   // the copies of the input's counts
static u32 listen_mode;                // the listening mode, 0..2 (WH_MODE_*), kept in the file
static u32 page_taken;
// the take's frame-side words
static u32 take_epoch, stage_zero, said_stage, said_input, last_heard, ten_at, ten_calls, ten_voiced;
static u32 notice, notice_until, notice_bpm;
// keeping
static u32 read_done, read_tries, no_write, dirty, changed_at, write_stuck, retry_at;
static unsigned char file_buf[FILE_ROOM];
// the log's own
static u32 was_playing, aud_n;
static u32 edit_pending, edit_logged_at;
static char edit_text[48];
static char lb[96];
static void* canvas_now;

enum { END_T1 = 1, END_PAGE, END_SEQ_OFF, END_STOP, END_STAGE, END_64, END_32 };
static const char END_WHY[8][20] = { "", "T1", "the page left", "the sequencer off", "a stop", "the stage", "64 notes",
                                     "32 bars" };
static const char FILE_WHY[17][24] = { "", "size", "magic", "notes", "grid", "scale", "root", "length", "padding",
                                       "a note's top bits", "a pitch", "a note's length", "a start", "the order",
                                       "a word after the notes", "tidy", "mode" };

static inline void log_line(int level, int line, const char* text) { op1f_log(level, LOG_FILE, line, "%s", text); }
static inline u32 bars_of(u32 loop) { return loop >> 5; }
static inline void mark_changed() { dirty = 1; changed_at = fno; write_stuck = 0; }

// The log: "whistle: heard 7234 cents F#5, at 12 q, len 30 q", one a note as heard, at its close.
static void log_heard(u32 i) {
    u32 sharp = 0, c = take.ct[i], p = wh_take_name(c, &sharp);
    char* b = wh_put_name(lb, p);
    *b = 0;
    op1f_log(3, LOG_FILE, 4, "whistle: heard %u cents %s, at %u q, len %u q", c, lb, take.st[i], take.ln[i]);
}
// What a ring word or the finish did: a note kept is made a word for the page and logged.
static void take_did(u32 did) {
    if (!(did & (u32)WH_TK_CLOSED) || take.tk_n == 0u) return;
    u32 i = take.tk_n - 1u;
    heard[i] = wh_take_heard(&take, i);
    log_heard(i);
}

// A unit's tempo from a q's length in samples times 2^14 (as wh_take_tidy takes it: outside 20..400 bpm, 120):
// 44,100 x 60 x 2^14 / 32 / q14, to the nearest.
static u32 bpm_of_q14(u32 q14) {
    if (q14 < ((u32)WH_PERIOD_400 >> 4) * 3u || q14 > ((u32)WH_PERIOD_20 >> 4) * 3u) q14 = ((u32)WH_PERIOD_120 >> 4) * 3u;
    return wh_tk_div(1354752000u + (q14 >> 1), q14, 0);
}
// v as a whole and its hundredths or thousandths (by the shift-and-subtract of wh_take.h: no / in the pack).
static inline u32 whole_of(u32 v, u32 d) { return wh_tk_div(v, d, 0); }

// The take's line, one a take: "whistle: tidy: tuning <offset> cents; pulse <P> units, whistled at <bpm>,
// x<ratio>; <N> notes, <B> bars", or "...; no steady pulse (error <e>); ...", or "...; off; ...". With tidy on
// and one or two notes (no pulse is sought): "...; too few notes; ...".
// Kept out of line: inlined in take_end, bfin-elf-g++ 8 bundled one pair of its instructions differently with -g,
// which the project's check of the counted instructions against the line table refuses.
__attribute__((noinline)) static void log_tidy(u32 bpm) {
    u32 how = tidy_rep.how, n = tidy_rep.n;
    int off = tidy_rep.offset;
    if (how == (u32)WH_TIDY_FITTED) {
        u32 p100 = (tidy_rep.pulse_fx * 25u + 128u) >> 8, pw = whole_of(p100, 100u);
        op1f_log(3, LOG_FILE, 10, "whistle: tidy: tuning %d cents; pulse %u.%02u units, whistled at %u, x%u; %u notes, %u bars",
                 off, pw, p100 - 100u * pw, bpm, tidy_rep.ratio100, n, bars_of(tidy_rep.loop));
    } else if (how == (u32)WH_TIDY_NO_PULSE) {
        u32 e = tidy_rep.err1000, ew = whole_of(e, 1000u);
        op1f_log(3, LOG_FILE, 10, "whistle: tidy: tuning %d cents; no steady pulse (error %u.%03u); %u notes, %u bars", off, ew,
                 e - 1000u * ew, n, bars_of(tidy_rep.loop));
    } else if (how == (u32)WH_TIDY_LONG)
        op1f_log(3, LOG_FILE, 10, "whistle: tidy: tuning %d cents; too long when fitted: kept as heard; %u notes, %u bars", off, n,
                 bars_of(tidy_rep.loop));
    else if (how == (u32)WH_TIDY_FEW)
        op1f_log(3, LOG_FILE, 10, "whistle: tidy: tuning %d cents; too few notes; %u notes, %u bars", off, n, bars_of(tidy_rep.loop));
    else op1f_log(3, LOG_FILE, 10, "whistle: tidy: tuning %d cents; off; %u notes, %u bars", off, n, bars_of(tidy_rep.loop));
}

// The take's tempo handed over, the notes as heard tidied into tidy_out (the piece's scale, root and
// tidy as they stand), the report in tidy_rep. Out: the words made. Kept out of line: its stack apart from take_end's.
__attribute__((noinline)) static u32 tidy_take(u32 q14) {
    wh_take_tempo(&take, q14);
    return wh_take_tidy(&take, piece.scale, piece.root, piece.tidy, tidy_out, &tidy_rep);
}

// The take's end: the open note closed at live_q (whistle 7: with the stage's running centre,
// live_cen, when it is within 150 cents of the note's running note and no word came after ring_empty took the ring,
// else with 100 x that note; live_cen is read first, then ev_w; the stage writes a frame's words before
// its live_cen, so a centre read while ev_w is still ev_r is the open note's, never a later note's); listen 0; drop_ask
// moved; when the take kept a note, its line (where the first note fell, t0 in q from the arming's reset, and
// the unit's tempo), the notes as heard tidied (ornaments and names always; the pulse and the lengths with the piece's tidy as it
// stood at this end) and the words copied (one mask section, in wh_edit_take; with the scale auto and three notes or
// more the root found too). The notice: the take's own end (64 notes, 32 bars), else what the tidying did
// ("tidied: you whistled at N"; "no steady pulse: kept as heard", also for a take too long when fitted),
// nothing with tidy off or with one or two notes (none sought: WH_TIDY_FEW).
static void take_end(u32 why) {
    WH_BETWEEN(BETWEEN_END_START);
    u32 lc = live_cen, c0 = 100u * take.o_note;
    if (ev_w != ev_r) lc = 0u;                                             // a word after the ring was taken: lc may be its note's
    if (take.open && lc != 0u && lc + (u32)OPEN_NEAR >= c0 && lc <= c0 + (u32)OPEN_NEAR) take_did(wh_take_close_at(&take, live_q, lc));
    take_did(wh_take_finish(&take, live_q));
    WH_BETWEEN(BETWEEN_END_CLOSE);
    listen = 0;
    WH_BETWEEN(BETWEEN_END_LISTEN);
    drop_ask = drop_ask + 1u;
    WH_BETWEEN(BETWEEN_END_DROP);
    u32 n = take.tk_n, m = 0, hint = WH_HINT_NONE, bpm = 0;
    if (n != 0u) {
        u32 q14 = wh_q14(live_period);                                     // the stage's q, as it counted last
        u32 unit = bpm_of_q14(q14);
        // t0 is the stage's 16-bit time: a first note 65,536 q or more after the arming (17 minutes at 120) is said
        // wrapped, modulo 65,536
        op1f_log(3, LOG_FILE, 11, "whistle: take: first note at %u q from T1, unit at %u", take.t0, unit);
        m = tidy_take(q14);
        u32 v = unit * tidy_rep.ratio100 + 50u;
        bpm = whole_of(v, 100u);
        log_tidy(bpm);
        if (tidy_rep.how == (u32)WH_TIDY_FITTED) hint = WH_HINT_TIDIED;
        else if (tidy_rep.how == (u32)WH_TIDY_NO_PULSE) hint = WH_HINT_NO_PULSE;
        // A take too long when fitted is kept as heard; the page has no other text than this notice for it.
        else if (tidy_rep.how == (u32)WH_TIDY_LONG) hint = WH_HINT_NO_PULSE;
    }
    if (m != 0u && wh_edit_take(&piece, tidy_out, m, tidy_rep.loop, tidy_rep.found ? tidy_rep.root : (u32)WH_ROOT_KEEP)) {
        sel = 0;
        mark_changed();
        WH_BETWEEN(BETWEEN_END_COPY);
        op1f_log(3, LOG_FILE, 2, "whistle: record: off, %u notes, %u bars (%s)", piece.n, bars_of(piece.loop), END_WHY[why]);
    } else {
        hint = WH_HINT_NONE;
        op1f_log(3, LOG_FILE, 2, "whistle: record: off, nothing heard: the piece stays (%s)", END_WHY[why]);
    }
    if (why == (u32)END_64 || why == (u32)END_32) hint = why == (u32)END_64 ? (u32)WH_HINT_ENDED_64 : (u32)WH_HINT_ENDED_32;
    notice = hint;
    notice_bpm = bpm < 20u ? 20u : bpm > 400u ? 400u : bpm;
    notice_until = fno + (u32)NOTICE_FRAMES;
}

// T1 while off: arming, in the design's order. The listening mode handed to the stage first.
static void take_arm() {
    mode_ask = listen_mode;
    reset_ask = reset_ask + 1u;
    WH_BETWEEN(BETWEEN_ARM_RESET);
    ev_r = ev_w;
    WH_BETWEEN(BETWEEN_ARM_RING);
    wh_take_arm(&take);
    WH_BETWEEN(BETWEEN_ARM_TAKE);
    listen = 1;
    WH_BETWEEN(BETWEEN_ARM_LISTEN);
    drop_ask = drop_ask + 1u;
    WH_BETWEEN(BETWEEN_ARM_DROP);
    take_epoch = epoch;
    stage_zero = 0; said_stage = 0; said_input = 0; last_heard = 0;
    ten_at = fno; ten_calls = stage_calls; ten_voiced = voiced_frames;
    notice = 0;
    op1f_log(3, LOG_FILE, 2, "whistle: record: armed, mode %s", wh_mode_name(listen_mode));
}

// The ring emptied (while listening).
static void ring_empty() {
    u32 w_ = ev_w, lost = 0;
    ev_r = wh_ring_mark(w_, ev_r, &lost);
    if (lost) op1f_log(2, LOG_FILE, 3, "whistle: %u events were lost (the frame stood too long)", lost);
    while (ev_r != w_) {
        WH_BETWEEN(BETWEEN_RING_WORD);
        u32 word = ev[ev_r & (u32)(WH_RING - 1)];
        ev_r = ev_r + 1u;
        take_did(wh_take_word(&take, word));
        u32 note = wh_ev_value(word) & ~(u32)WH_EV_REATTACK;
        if (wh_ev_kind(word) == (u32)WH_KIND_ON && note >= (u32)WH_PITCH_LO && note <= (u32)WH_PITCH_HI) last_heard = note;
    }
}

// The pending edit's line, composed at the edit, said at most once in 30 frames.
static void edit_note_line(const char* what, u32 index) {
    char* b = edit_text;
    b = wh_put_s(b, "note "); b = wh_put_n(b, index + 1u); b = wh_put_s(b, ": "); b = wh_put_s(b, what); *b = 0;
}
static void edit_said(const char* text) {
    char* b = edit_text;
    b = wh_put_s(b, text); *b = 0;
    edit_pending = 1;
}
static void edit_note_value(u32 kind) {     // 1 pitch, 2 start, 3 len: the chosen note's pulled value
    u32 n = piece.n;
    if (n == 0u) return;
    u32 s = sel < n ? sel : n - 1u, w = piece.notes[s], q = piece.quant, loop = piece.loop;
    char v[24], *b = v;
    if (kind == 1u) { b = wh_put_s(b, "pitch "); b = wh_put_name(b, (u32)wh_pull_note(w, piece.scale, piece.root)); }
    else if (kind == 2u) { b = wh_put_s(b, "start "); b = wh_put_at(b, wh_snap_start(w, q, loop)); }
    else { b = wh_put_s(b, "len "); b = wh_put_len(b, wh_snap_len(w, q), q); }
    *b = 0;
    edit_note_line(v, s);
    edit_pending = 1;
}

// The editor: the knobs' steps (the turn rule of wh_steps), T2, T3, shift + T3; and T4: tidy switched
// once for each press (an even count in one frame leaves it), kept with the piece, for the NEXT take; shift + T4
// (any, whistle): the listening mode toggled once a press, kept in the file, for the next arming.
static void editor(const u32* turn, const u32* turn_s, u32 add, u32 del, u32 clear, u32 t4, u32 modes) {
    int s = wh_steps(turn[0], &seen_turn[0]);
    if (s) sel = wh_edit_select(&piece, sel, s);
    s = wh_steps(turn[1], &seen_turn[1]);
    if (s) {
        u32 p = wh_edit_pitch(&piece, sel, s);
        if (p) {
            aud_n = aud_n + 1u;
            aud = (aud_n & 0xffffffu) << 8 | p;                           // the tick sounds it when nothing plays
            mark_changed(); edit_note_value(1);
        }
    }
    s = wh_steps(turn[2], &seen_turn[2]);
    if (s && piece.n != 0u) {
        u32 before = piece.notes[sel < piece.n ? sel : piece.n - 1u];
        sel = wh_edit_start(&piece, sel, s);
        if (piece.notes[sel] != before) { mark_changed(); edit_note_value(2); }
    }
    s = wh_steps(turn[3], &seen_turn[3]);
    if (s && wh_edit_len(&piece, sel, s)) { mark_changed(); edit_note_value(3); }
    s = wh_steps(turn_s[0], &seen_turn_s[0]);
    if (s && wh_edit_quant(&piece, s)) {
        mark_changed();
        char* b = wh_put_s(lb, "grid 1/"); b = wh_put_grid(b, piece.quant); *b = 0; edit_said(lb);
    }
    s = wh_steps(turn_s[1], &seen_turn_s[1]);
    if (s && wh_edit_scale(&piece, s)) {
        mark_changed();
        u32 sc = piece.scale;
        char* b = wh_put_s(lb, "scale ");
        b = sc ? wh_put_scale(b, sc, piece.root) : wh_put_s(b, "off");   // the scale auto: "auto G"
        *b = 0;
        edit_said(lb);
    }
    s = wh_steps(turn_s[2], &seen_turn_s[2]);
    if (s && wh_edit_root(&piece, s)) {
        mark_changed();
        char* b = wh_put_s(lb, "root "); b = wh_put_name(b, piece.root + 12u); b[-1] = 0; edit_said(lb);
    }
    s = wh_steps(turn_s[3], &seen_turn_s[3]);
    if (s && wh_edit_bars(&piece, s)) {
        mark_changed();
        char* b = wh_put_n(lb, bars_of(piece.loop)); b = wh_put_s(b, " bars"); *b = 0; edit_said(lb);
    }
    if (add) {
        u32 n0 = piece.n;
        sel = wh_edit_add(&piece, sel);
        if (piece.n != n0) { mark_changed(); edit_note_line("added", sel); edit_pending = 1; }
    }
    if (del && piece.n != 0u) {
        u32 was = sel < piece.n ? sel : piece.n - 1u;
        sel = wh_edit_delete(&piece, sel);
        mark_changed(); edit_note_line("deleted", was); edit_pending = 1;
    }
    if (clear) {
        sel = wh_edit_clear(&piece);
        mark_changed(); edit_said("cleared");
    }
    if (t4 & 1u) {
        u32 v = wh_edit_tidy(&piece);
        mark_changed(); edit_said(v ? "next take: tidy" : "next take: raw");
    }
    if (modes) {
        u32 m = wh_edit_mode(listen_mode, modes);
        if (m != listen_mode) {
            listen_mode = m;
            mark_changed();
            char* b = wh_put_s(lb, "mode "); b = wh_put_s(b, wh_mode_name(m)); *b = 0; edit_said(lb);
        }
    }
}

// The file, the read: at the first frame, again each frame on NOT_NOW or FAILED up to 60 times.
static void file_read_step() {
    int r = op1f_read(CARD, 0, FILE_NAME, file_buf, (u32)FILE_ROOM);
    if (r >= 0) {
        u32 md = 0;
        int why = wh_file_read(&piece, file_buf, (u32)r, &md);
        sel = 0;
        if (why == 0) {
            listen_mode = md;
            op1f_log(3, LOG_FILE, 1, "whistle: on (version 7). %u notes, %u bars read from whistle.bin; mode %s", piece.n,
                     bars_of(piece.loop), wh_mode_name(md));
        } else {
            wh_edit_empty(&piece);
            listen_mode = 0;
            op1f_log(2, LOG_FILE, 1, "whistle: on (version 7). the file is not used (%s)",
                     FILE_WHY[why > 0 && why < 17 ? why : 1]);
        }
        read_done = 1;
    } else if (r == OP1F_NO_FILE) {
        log_line(3, 1, "whistle: on (version 7). no file yet");
        read_done = 1;
    } else if (r == OP1F_TOO_LARGE) {
        log_line(2, 1, "whistle: on (version 7). the file is not used (too large)");
        read_done = 1;
    } else {
        read_tries = read_tries + 1u;
        if ((r != OP1F_NOT_NOW && r != OP1F_FAILED) || read_tries >= (u32)READ_TRIES) {
            op1f_log(2, LOG_FILE, 1, "whistle: on (version 7). the file could not be read (%d)", r);
            no_write = 1;                                                  // nothing written at this start
            read_done = 1;
        }
    }
}

// The file, the write: 90 quiet frames out of disk mode, or at once at the power popup.
static void keep_step(const Op1fFrame* now) {
    if (!read_done || no_write || !dirty || write_stuck) return;
    if (!now->popup && (fno - changed_at < (u32)WRITE_QUIET || now->disk || (int)(fno - retry_at) < 0)) return;
    wh_file_make(&piece, listen_mode, file_buf);
    int r = op1f_write(CARD, 0, FILE_NAME, file_buf, (u32)WH_FILE_BYTES);
    if (r == (int)WH_FILE_BYTES) {
        dirty = 0;
        op1f_log(3, LOG_FILE, 7, "whistle: kept %u notes", piece.n);
    } else if (r == OP1F_NOT_NOW) retry_at = fno + (u32)WRITE_AGAIN;
    else {
        write_stuck = 1;                                                   // no more tries until the next change
        op1f_log(2, LOG_FILE, 7, "whistle: the file was not written (%d)", r);
    }
}

// The input's silence count, as 0 until the stage took this take's reset: before that the
// word still holds the last take's count.
static inline u32 zero_now() { return reset_done == reset_ask ? zero_blocks : 0u; }

// The log: the lines said from words (the take's notices, the ten seconds, play and stop, the pending edit).
static void log_step() {
    if (take.state != (u32)WH_TAKE_OFF) {
        if (!said_input && zero_now() >= (u32)SILENT_BLOCKS) {
            said_input = 1;
            log_line(2, 5, "whistle: no input for a second: the source gives silence");
        }
        if (fno - ten_at >= (u32)TEN_SECONDS) {
            u32 c = stage_calls, v = voiced_frames, a = live_a, p = live_period >> 4, bpm = 0, d = 451584000u;
            if (p) {    // 44,100 x 60 x 2^14 / 96 / (period >> 4): beats a minute, by shifts and subtractions
                u32 q = 0, r = 0;
                for (int i = 31; i >= 0; i--) {
                    r = r << 1 | ((d >> i) & 1u);
                    if (r >= p) { r -= p; q |= 1u << i; }
                }
                bpm = q;
            }
            op1f_log(3, LOG_FILE, 6, "whistle: 10 s: rounds %u voiced %u notes %u tune %d level %u muted %u tempo %u",
                     c - ten_calls, v - ten_voiced, take.tk_n, (int)live_tune, live_level, (a >> 18) & 1u, bpm);
            ten_at = fno; ten_calls = c; ten_voiced = v;
        }
    }
    u32 pl = (u32)whistle_playing(0);
    if (pl && !was_playing) {
        char* b = wh_put_name(lb, top & 0xffu); *b = 0;
        op1f_log(3, LOG_FILE, 9, "whistle: play from %s", lb);
    } else if (!pl && was_playing) log_line(3, 9, "whistle: stopped");
    was_playing = pl;
    if (edit_pending && fno - edit_logged_at >= (u32)EDIT_LOG_FRAMES) {
        op1f_log(3, LOG_FILE, 8, "whistle: %s", edit_text);
        edit_pending = 0;
        edit_logged_at = fno;
    }
}

// The page, painted whole through wh_page.h, bound to the base's paint calls with this frame's canvas.
static void pt_box(int x, int y, int w, int h, unsigned c) { op1f_paint_box(canvas_now, x, y, w, h, c); }
static void pt_line(int x0, int y0, int x1, int y1, int width, unsigned c) { op1f_paint_line(canvas_now, x0, y0, x1, y1, width, c); }
static void pt_text(int x, int y, const char* text, unsigned c, int scale) { (void)op1f_paint_text(canvas_now, x, y, text, c, scale); }
static const WhPaint PAINT = { pt_box, pt_line, pt_text };
static WhView view;

static void page_paint(const Op1fFrame* now, u32 seq_off) {
    u32 lq = live_q, a = live_a, b = live_b;
    u32 state = take.state, sounding = (a >> 17) & 1u, muted = (a >> 18) & 1u;
    view.piece = &piece;
    view.sel = sel;
    view.take = state;
    view.tk = heard;                                                       // the take as heard, in q
    view.tk_n = take.tk_n;
    view.open = wh_take_open_note(&take, lq);
    view.t_q = wh_take_time(&take, lq);
    view.beat = 0u;
    u32 live_note = b >> 16;
    view.sounding = sounding && last_heard != 0u ? 1u : 0u;
    view.live_note = view.sounding ? live_note : last_heard;
    int c = (int)(a & 0xffffu) - 100 * (int)live_note - (int)live_tune;
    view.cents = c < -50 ? -50 : c > 50 ? 50 : c;
    view.level = live_level;
    view.muted = muted;
    // whistle 6: armed, the count-in from T1 (the stage's, once it took this arming's reset), then
    // "whistle a note to start"; the dots from T1 (beat one at the press): the count-in's beats, then the unit's
    u32 cin = reset_done == reset_ask ? live_cin : 0u;
    if (cin > (u32)WH_CIN_BEATS) cin = WH_CIN_BEATS;
    u32 hint = WH_HINT_NONE;
    if (state != (u32)WH_TAKE_OFF) {
        if (stage_zero) hint = WH_HINT_STAGE_OFF;
        else if (zero_now() >= (u32)SILENT_BLOCKS) hint = WH_HINT_NO_INPUT;
        else if (state == (u32)WH_TAKE_ARMED && cin < (u32)WH_CIN_BEATS) hint = WH_HINT_CIN;
        else if (muted) hint = WH_HINT_WAIT;
        else if (state == (u32)WH_TAKE_ARMED) hint = WH_HINT_ARMED;
    } else if (notice && (int)(fno - notice_until) < 0) hint = notice;
    view.hint = hint;
    view.cin = (u32)WH_CIN_BEATS - cin;
    if (state == (u32)WH_TAKE_ARMED) {   // no note yet; running: the take's own time (the first note is beat one)
        view.t_q = cin < (u32)WH_CIN_BEATS ? cin << 5 : reset_done == reset_ask ? lq : 0u;
        view.beat = 1u;
    }
    view.bpm = notice_bpm;
    view.shift = now->shift != 0u;
    view.seq_off = seq_off;
    view.playing = (u32)whistle_playing(0);
    view.unit = play.unit;
    view.mode = listen_mode;
    canvas_now = now->canvas;
    wh_page_paint(&view, &PAINT);
    canvas_now = 0;
}

extern "C" void whistle_frame(const Op1fFrame* now) OP1F_NAMED("whistle_frame");
extern "C" void whistle_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    fno = fno + 1u;
    // (1) the file's read, until it is settled
    if (!read_done) file_read_step();
    // (2) the page's stand-in, again each frame until taken
    if (!page_taken && op1f_page_stand_in(CARD, (u32)ASK_SEQUENCER, 0) == 1) page_taken = 1u;
    // (3) the input's counts: each copied once; the T keys' differences taken now, the knobs' at (7)
    u32 dt[4], turn[4], turn_s[4];
    for (u32 k = 0; k < 4u; k++) { u32 c = in_t[k]; dt[k] = c - seen_t[k]; seen_t[k] = c; }
    u32 cc = in_clear, dclear = cc - seen_clear;
    seen_clear = cc;
    u32 cm = in_mode, dmode = cm - seen_mode;
    seen_mode = cm;
    for (u32 k = 0; k < 4u; k++) { turn[k] = in_turn[k]; turn_s[k] = in_turn_s[k]; }
    u32 mine = now->page == CARD, shown = shown_word;
    u32 shown_ok = (shown & (u32)OP1F_SHOWN_UP) && !(shown & (u32)OP1F_SHOWN_OFF);
    // (4) while listening, the ring emptied
    if (listen) ring_empty();
    // (5) the take's end causes
    u32 t1_used = 0;
    if (take.state != (u32)WH_TAKE_OFF) {
        if (op1f_stage(CARD, (u32)ASK_STAGE)) stage_zero = 0;
        else {
            stage_zero = stage_zero + 1u;
            if (!said_stage) { said_stage = 1; log_line(2, 5, "whistle: the stage is not called: left aside or switched off"); }
        }
        u32 why = 0, own = wh_take_end_cause(&take, live_q);
        if (dt[0]) { why = END_T1; t1_used = 1; }
        else if (!mine) why = END_PAGE;
        else if (!shown_ok) why = END_SEQ_OFF;
        else if (epoch != take_epoch) why = END_STOP;
        else if (stage_zero >= (u32)STAGE_ZERO_END) why = END_STAGE;
        else if (own == (u32)WH_END_64_NOTES) why = END_64;
        else if (own == (u32)WH_END_32_BARS) why = END_32;
        if (why) take_end(why);
    }
    // (6) T1 while off arms: this card's page, the sequencer shown and on
    if (dt[0] && !t1_used && take.state == (u32)WH_TAKE_OFF && read_done && mine && shown_ok) take_arm();
    // (7) the editor and T4; while a take is armed or running (or the file not yet settled) the differences are thrown
    // away: T4 and shift + T4 too (their words are dim on the page then; the take is tidied as T4 stood when it was
    // armed, and listens in the mode it was armed in)
    if (take.state == (u32)WH_TAKE_OFF && read_done) editor(turn, turn_s, dt[1], dt[2], dclear, dt[3], dmode);
    else for (u32 k = 0; k < 4u; k++) { seen_turn[k] = turn[k]; seen_turn_s[k] = turn_s[k]; }
    // (8) keeping
    keep_step(now);
    // (9) the log
    log_step();
    // (10) the paint
    if (mine && now->canvas) page_paint(now, (shown & (u32)OP1F_SHOWN_OFF) ? 1u : 0u);
}
