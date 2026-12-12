# whistle

whistle is a sequencer for the OP-1 Field that listens to you. Whistle, hum or sing a tune at the unit: whistle turns
it into timed notes, lets the four knobs mend single notes, and plays the piece in a loop while you hold a key.

Version 5, `whistle.pack`, 67,852 bytes, SHA-256 `93ed6e8380be16324e6c258c93c432c306664fea22caec3f1a211dfe3877760b`.
It was built against open-field 0.46 (commit 36d3d96, base 67). It is a level-6 pack: a sequencer and a sound stage
that listens at the master's input. It plays only through the base's note calls and changes no place of the firmware.

**Versions 3, 4 and 5 have not run on a unit yet.** It was built and tested on a computer and started once in an emulator.
Versions 1 and 2 ran on one unit. Treat version 5 as a test build: [TESTING.md](../TESTING.md) says what to try.

Keys and knobs are named by place: `T1` to `T4` are the four keys under the screen, from the left. The knobs, from
the left, are blue, ochre, grey and orange.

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
  by hand when you know the key.**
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

1. Press `T1`. The page shows "wait" for a moment while it sets up. Then it says "whistle a note to start".
2. Whistle, hum or sing. **The first note you make starts the take and is beat one.**
   Four dots at the right show the beat at the unit's tempo from the moment it listens; the first note you make is beat one. Nothing clicks: the microphone would hear it.
3. The page shows the note it hears, how sharp or flat it is, and the level.
4. Press `T1` again to end the take.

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

- **Tidy:** at the end of a take, the pack finds your own steady pulse and fits it to the unit's tempo. A tune
  whistled evenly at any pace plays evenly. Your pulse becomes the unit's 1/8, 1/4 or half note, whichever is
  nearest. So the piece may play a little slower or faster than you whistled. For three seconds the page says
  "tidied: you whistled at 124" (the number is yours) or "no steady pulse: kept as heard". Each note lasts to the
  next one when the pause between them is one beat or less. A longer pause stays a rest. A take that followed the
  beat dots is not moved.
- **Raw:** the notes as heard against the unit's tempo, with the lengths as sung.
- `T4` changes the NEXT take, not the piece. It does nothing during a take. It is kept with the piece.
- Takes of one or two notes are never fitted. Three notes are fitted when they are evenly spaced, or one gap is
  twice the other. A long take that would pass 32 bars when fitted is kept as heard.

## The grid and the scale do not spoil your notes

whistle keeps every note as you made it. The grid and the scale only pull the notes on the way to the page and the
sound. So you can set the grid to 1/4, listen, and set it back to 1/16: your notes are as they were. The same goes
for the scale.

## Tips

- **Leave the input switch OFF.** The pack hears the microphone anyway. With the switch on, the wait after `T1` may
  last two seconds.
- Whistle evenly at your own pace, with small gaps between notes. To repeat a note, leave a small pause.
- **Let the unit's own sound die away before `T1`.** When the unit sounded in the last two seconds (a key, the
  piece, a knob's note), the pack is careful so that it does not take the synth's tail for your first note: it
  waits until the sound has been gone for half a second, and whatever sounds in the first fifth of a second after
  `T1` it takes for the room. A note begun in that moment can be missed up to its first pause. A long reverb or
  delay on the master that still rings after two seconds can be heard as a note: wait for it.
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
half after a change. Version 5 writes the form WHS4 and reads what versions 1 to 4 kept (a piece kept in mode "voice" comes back in mode "any"). Version 2 cannot read
WHS4: going back to it empties the piece, and its next write replaces `whistle.bin`.

## What is known, and what is not

Known from the unit (version 1, OS 1.7.3, open-field 0.46):

- It loads and runs beside 55 other packs.
- Its listening cost stayed inside what it declared.
- The page drew in 2.8 ms a frame on average.
- Whistled and hummed tunes are heard.

Known from the unit (version 2): the faults that version 3 answers (above).

Checked on the computer for version 5: the tests of the tracker (193), the take (192), the player (76), the editor (61)
and the page (83), and the host's tests with a whole-pack simulation (1,456), 0 failed. One start in an emulator: placed as version 5, the
stage declared at 38,000 cycles, no error line.

Not known yet:

- Version 3 itself has never been on a unit.
- Whether the fewer splits and overtone jumps hold up for your whistle and voice.
- Whether the auto scale is any use in practice.
- How the tidying feels to play.
- Octave leaps on hummed notes, seen with version 1, are not explained.
- How the wait after `T1` feels, right after the unit's own sound and from quiet.

Limits: one piece, at most 64 notes and 32 bars. A very short note (a tenth of a second) can be missed.

## Taking it off

Switch the unit to disk mode (`shift` + `COM`, then `T4`) and delete `whistle.pack` from the `packs` folder. Leave
disk mode, switch off and on. If the unit does not come up, hold the **help** key (the message-bubble key just right
of the volume knob) while switching on. The unit then starts without packs.

## Files

The pack's source and recipe are in `source/`; [source/BUILDING.md](../source/BUILDING.md) says how it is built.
