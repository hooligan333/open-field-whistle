# whistle

whistle is a sequencer for the OP-1 Field that listens to you. Whistle, hum or sing a tune at the unit: whistle turns
it into timed notes, lets the four knobs mend single notes, and plays the piece in a loop while you hold a key.

Version 7, `whistle.pack`, 75,208 bytes, SHA-256 `219df02d97a059235131858d0ec58f3ea76733e8ad311d7f78c08c97238bcc89`.
It was built against open-field 0.46 (commit 36d3d96, base 67). It is a level-6 pack: a sequencer and a sound stage
that listens at the master's input. It plays only through the base's note calls and changes no place of the firmware.

**Versions 3 to 7 have not run on a unit yet.** It was built and tested on a computer and started once in an emulator.
Versions 1 and 2 ran on one unit. Treat version 7 as a test build: [TESTING.md](../TESTING.md) says what to try.

Keys and knobs are named by place: `T1` to `T4` are the four keys under the screen, from the left. The knobs, from
the left, are blue, ochre, grey and orange.

## New in version 7

- **The first note right after the count-in is heard whole, at every tempo.** When the unit had sounded just before
  `T1`, the pack's care at the start could outlast a fast count-in and cut or lose a first note. That care now ends
  with the count-in. A key pressed during the take still makes the page say "wait", as before.
- **A take whistled at the unit's tempo is put on the unit's own grid, with no stretch.** Follow the dots and the
  piece plays at the unit's tempo. The page then says "tidied: you whistled at" and the unit's own tempo.
- **With tidy, a short extra note on a note's count is made one note with it** (a blip before a note), with the
  pitch and length of the longer of the two.
- **With tidy, a pause longer than half a beat stays a rest** (version 6: a beat). A shorter one is run over: the
  note before it lasts to the next. So a quarter rest stays, and an eighth rest stays when the note before it was
  short.
- **The tuning follows you more closely**: a quarter of version 6's pull to the keys' own tuning.
- **A note still sounding when you press `T1` to end the take keeps the pitch you sang.**
- **Fewer lost notes.** While a note sounds, the room's level no longer rises fast: fewer notes are lost in legato
  steps between low and high. A short note before a legato step is no longer swallowed by the next one.
- **One new log line a take**, before the `whistle: tidy:` line:
  `whistle: take: first note at <q> q from T1, unit at <bpm>`. It says where your first note fell against the dots
  (a beat is 32 q; at 160 bpm or slower the count-in ends 128 q after `T1`). It does not move the take.
- On the test recordings it was checked on (six recordings, 192 written notes), scale set by hand, tidy on: 176
  notes right and on the right slot (version 6: 88). Right names: 132 with no scale, 172 with scale auto, 185 with
  the scale by hand (version 6: 135, 148, 176). Loops of 4 bars: 12 of 12, the six with no scale and with the scale by hand (version 6: 5).
- **Open:** with tidy, one of two fast notes (a sixteenth pair in a run of eighths) can become one note. Version 6
  did not do this. `T4`'s raw side keeps both. See "What is known, and what is not".

## New in version 6

Version 6 was not released on its own; its changes come with version 7.

- **A count-in before each take.** `T1` shows "count-in 4", "3", "2", "1" at the unit's tempo (each beat at least 0.375 s), with the dots. Nothing you make during it starts the take. After it the page says "whistle a note to start"; the take starts on the first note that rises out of the room, and that note is beat one.
- **The room and any steady drone are learned during the count-in.** A steady tone (a fan, a fridge, an organ note) makes no notes for the whole take, in both modes. Whistling at its pitch, clearly louder (6 dB), still counts. A drone that starts in the middle of a take is not learned. A note held from the count-in starts nothing until you stop and start again.
- **Tongued repeats on one pitch become separate notes**, also in a reverberant room, when the new start has a puff of breath or a dark closure. A slow dip, a waver or a tremolo stays one note; very soft re-attacks still merge. The tidying keeps such repeats apart.
- **The first notes of a take are no longer lost** while the room is learned.

## New in version 5

- **No "voice" mode.** `shift` + `T4` now toggles the listening mode between any and whistle (not while recording).
  "voice" gave the same notes as "any" on the test recordings. "whistle" stays: it ignores low sounds such as a room
  drone. The notes in any and in whistle are exactly as in version 4. A piece saved in mode "voice" by version 3 or 4
  loads as "any".

## New in version 4

- **The beat dots run while it listens.** Four dots at the right show the beat at the unit's tempo from the moment it listens; the first note you make is beat one.

## New in version 3

The round with version 2 on a unit found one long note split into several, the tracker stuck on an overtone, and a
steady low sound (B2, about 117 Hz) taken as a note. Version 3 answers that.

- **Fewer split notes.** A long note ends on a level drop only when the sound falls close to the room's own level.
  A breath dip of up to about 18 dB stays one note. To repeat a note, leave a real short silence.
- **Fewer overtone jumps.** The tracker checks whether a lower band hears the real, lower pitch before it trusts a
  higher one, and holds a note through brief weak spots.
- **Listening mode.** `shift` + `T4` toggles any and whistle (not while recording). With `shift` held, the word
  over `T4` shows the mode. While recording the page shows "mode whistle" or "mode any". "whistle" ignores low
  sounds (a room drone, a hum). "any" is as before. It is kept with the piece. (Version 3 and 4 also had "voice"; it is gone in version 5.)
- **Scale "auto"** (last in the scale list, `shift` + ochre knob). At the take's end the pack picks the key and sets
  the root; the knobs' line shows e.g. "auto G". It is experimental: on the test recordings it was checked on, it
  named fewer notes right (143 of 192) than a scale and root set by hand (171 of 192; no scale: 132). **Set the scale
  by hand when you know the key.** (Version 7: 172 with auto, 185 by hand.)
- The sound stage declares 38,000 cycles a call (version 2: 30,000).
- The file it keeps is now in the form WHS4 (see "What is kept").

## What it needs

- open-field 0.46, base 67, on OS 1.7.3.
- It reads the unit's input at one place in that firmware's memory (named once, in `source/pack/whistle.cpp`). The
  place was found by a probe pack that logged the input block on a unit with OS 1.7.3: once the input source is the
  microphone, it holds the live microphone, also with the input switch off. On any other firmware that place may
  hold something else: the pack does not belong there.
- The synth's sound must not be an `amp` or a `vocoder` sound: those take the input for themselves.

## Choosing it

Go to the synth. Open the list of sequencers. `whistle` is the last one. Choose it with the blue knob. Its page
shows a roll: time runs left to right, pitch runs upward. With no piece yet the page says "no piece: T1 records".

## Recording

1. Press `T1`. The page counts in: "count-in 4", "3", "2", "1", a beat each at the unit's tempo (0.375 s at the
   least), the four dots with it from the press. Keep quiet: it learns the room, and any steady drone, then. Then it
   says "whistle a note to start", and (at 160 bpm or slower) the first dot is lit again.
2. Whistle, hum or sing. **The first note you make after the count-in starts the take and is beat one**, also when
   it is a pickup (a note before the bar). The dots go on at the unit's tempo. Whistle with them and the take keeps
   the unit's tempo (see "T4: tidy or raw"). Nothing clicks: the microphone would hear it.
3. The page shows the note it hears, how sharp or flat it is, and the level.
4. Press `T1` again to end the take. A note still sounding then is kept, at the pitch you sang.

A take also ends by itself at 64 notes or at 32 bars (four beats a bar), when you leave the page, or when you switch
the sequencer off. A take with at least one note replaces the piece. **A take with no note leaves the piece as it
was.** The piece is as long as the whole bars that hold it.

## Playing

Hold a key of the keyboard. The piece plays from its start, in a loop, for as long as you hold. Let go and it
stops. The piece is moved so that **its first note sounds as the key you pressed**. So an octave key plays it an
octave away, and the high register of a whistle does not matter. With no piece, the keyboard plays the synth as it
always does.

## The knobs

They work when you are not recording.

| Knob | On its own: the chosen note | With `shift`: the settings |
| --- | --- | --- |
| blue | chooses a note (it lights up) | the grid: 1/4, 1/8, 1/16, 1/32 (it starts at 1/16) |
| ochre | the note's pitch: a semitone a step, or a step of the scale when one is set. It sounds as you turn. | the scale: off, major, minor, maj pent, min pent, blues, auto |
| grey | the note's start, one grid step a click | the root note, C to B |
| orange | the note's length, one grid step a click | the piece's length in bars |

- **`shift` + `T4`** toggles the listening mode: any, whistle (not while recording).
- **`T2`** adds a copy of the chosen note right after it. **`T3`** deletes the chosen note. **`shift` + `T3`**
  clears the whole piece. The grid, scale and root stay.
- The line at the foot of the page names the four knobs. The labels over `T1` to `T3` show what they do now.
- Raising note 1 with its knob is heard as the other notes going down against it. The first note always sounds as
  the key.

## T4: tidy or raw

The label over `T4` says which. **Tidy** is on at first.

- **Tidy:** at the end of a take, the pack finds your steady pulse. Whistled at the unit's tempo (with the dots),
  the notes are put on the unit's own grid as they are, and for three seconds the page says "tidied: you whistled
  at 120" with the unit's own tempo. At a pace of your own, your pulse becomes the unit's 1/8, 1/4 or half note,
  whichever is nearest, so the piece may play a little slower or faster than you whistled; the page says "tidied:
  you whistled at 124" (the number is yours). Else: "no steady pulse: kept as heard".
- In a fitted take, two notes on one count become one, with the pitch and length of the longer. This mends a blip
  before a note; it can also take one of two fast notes (see "What is known, and what is not").
- With tidy, each note lasts to the next one when the pause between them is half a beat or less. A longer pause
  stays a rest.
- **Raw:** the notes as heard against the unit's tempo, with the lengths as sung. Notes on one count are not made
  one, so both of two fast notes stay. As with tidy, a very short note (160 ms or less) that touches a note at
  least twice as long and within about a semitone is joined to it, and touching notes of one name are one note (a
  tongued repeat stays apart).
- `T4` changes the NEXT take, not the piece. It does nothing during a take. It is kept with the piece.
- Takes of one or two notes are never fitted. Three notes are fitted when they are evenly spaced, or one gap is
  twice the other. A long take that would pass 32 bars when fitted is kept as heard.

## The grid and the scale do not spoil your notes

whistle keeps every note as you made it. The grid and the scale only pull the notes on the way to the page and the
sound. So you can set the grid to 1/4, listen, and set it back to 1/16: your notes are as they were. The same goes
for the scale.

## Tips

- **Leave the input switch OFF.** The pack hears the microphone anyway.
- **Whistle with the dots.** Begin on a dot (the first one after the count-in is the easiest) and keep the unit's
  tempo: the take then keeps it with no stretch. To repeat a note, leave a small pause. For a rest, stop for more
  than half a beat.
- **A tune with fast pairs of notes** (two sixteenths in a run of eighths): set `T4` to raw. Tidy can make one note
  of such a pair.
- **Let the unit's own sound die away before `T1`.** The count-in covers the tail of a sound the unit made just
  before `T1` (a key, the piece, a knob's note): nothing heard in the count-in starts the take. A long reverb or
  delay on the master that still rings after the count-in can be heard as a note: wait for it.
- Keys played while you record sound, but the pack does not hear them. The page says "wait" until the sound has
  died away (at least half a second, at most five seconds).
- The tape's sound does not stop the listening. To whistle along to the tape, wear headphones.
- A note sung exactly between two keys can land on either. Set a scale to pull it to the side you sang.
- If the input gives silence for a second, the page says "no input: choose mic". Open the input screen (`shift` +
  the mic key) and choose the microphone as the source. A unit can start with another source, such as USB; the
  probe pack saw the input block all zero then.
- With the input gain at 7.0, the probe pack heard whistles of 950 to 2,060 Hz.

## What is kept

The piece and the settings (grid, scale, root, bars, tidy or raw, and the listening mode) are kept in a file,
`whistle.bin`, in the pack's own folder. They are there after a restart. The file is written about a second and a
half after a change. Version 7 writes the form WHS4 and reads what earlier versions kept (a piece kept in mode "voice" comes back in mode "any"). Versions 3 to 6 read what version 7 keeps. Version 2 cannot read
WHS4: going back to it empties the piece, and its next write replaces `whistle.bin`.

## What is known, and what is not

Known from the unit (version 1, OS 1.7.3, open-field 0.46):

- It loads and runs beside 55 other packs.
- Its listening cost stayed inside what it declared.
- The page drew in 2.8 ms a frame on average.
- Whistled and hummed tunes are heard.

Known from the unit (version 2): the faults that version 3 answers (above).

Checked on the computer for version 7: the tests of the tracker and note finder (305), the take (248), the player
(76), the editor (61) and the page (85), and the host's tests with a whole-pack simulation (1,600), 0 failed. One
start in an emulator: placed as version 7, the stage declared at 38,000 cycles, no error line naming whistle.

Not known yet:

- Versions 3 to 7 have never been on a unit. How the count-in feels, whether it learns your room's drones, and
  whether tongued repeats split on your whistle (all new in version 6) are untried.
- Whether the fewer splits and overtone jumps hold up for your whistle and voice.
- Whether the auto scale is any use in practice.
- How the tidying feels to play.
- Octave leaps on hummed notes, seen with version 1, are not explained. Rich low tones can still be read an octave
  low.

Open in version 7, measured on a computer on made takes:

- **One of two fast notes can be lost in a fitted take** (tidy on). With 12 eighths and one sixteenth pair, a note
  was lost in 3.3% of made takes with 10 ms of scatter in the starts, and in 19.8% with 20 ms. Version 6 lost none.
  `T4`'s raw side keeps both.
- **A take at another tempo than the unit's is more often kept as heard** than in version 6. Steady made eighths
  are fitted rightly in 72% (version 6: 82%), wrongly in 0.7% (2.3%).
- **A take that slows down** (a ritardando of 25%) is kept as heard. Version 6 straightened it.
- **Triplets and swing** are not handled: they are straightened onto the 1/16 grid or kept as heard.
- A long line with no break: after 4 to 8 s, softer notes can be lost (the line is taken for the room).
- A semitone step shorter than the pack's patience can be missed. A note near a drone's pitch can be chopped up.

Limits: one piece, at most 64 notes and 32 bars. A very short note (a tenth of a second) can be missed.

## Taking it off

Switch the unit to disk mode (`shift` + `COM`, then `T4`) and delete `whistle.pack` from the `packs` folder. Leave
disk mode, switch off and on. If the unit does not come up, hold the **help** key (the message-bubble key just right
of the volume knob) while switching on. The unit then starts without packs.

## Files

The pack's source and recipe are in `source/`; [source/BUILDING.md](../source/BUILDING.md) says how it is built.

Re-attack and count-in ideas after Mic Trigger by erhenius (reimplemented; no code taken).
