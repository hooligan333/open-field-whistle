# whistle

A sequencer that takes its notes from the microphone: whistle, hum or sing a tune, mend it with the knobs, and hold a key to play it in a loop. For OS 1.7.3; built for open-field 0.46 (base 67).

![whistle's page with a piece of 14 notes, rendered by the build](pictures/whistle-roll.png)

> Version 7 is a test build: it has not run on a unit yet. TESTING.md in the repository says what to try.

## Choose it

1. In the synth, open the list of sequencers.
2. Choose **whistle** (the last one) with `blue`.

The page shows a roll: time runs left to right, pitch upward.

> The synth's sound must not be amp or vocoder: those take the input for themselves.

## Record a take

`T1`

1. Let the unit go quiet and press `T1`. The page counts in four beats ("count-in 4" to "1"). Keep quiet until it says "whistle a note to start".
2. Whistle, hum or sing. Your first note starts the take and is beat one. Begin on a dot and keep with the dots.
3. Press `T1` to end the take. A note still sounding is kept, at the pitch you sang.

A steady drone or hum in the room is learned during the count-in and ignored for the whole take. A take also ends at 64 notes or 32 bars. A take with no note keeps the old piece. While recording, `T2` to `T4` and the knobs do nothing.

![The count-in, rendered by the build](pictures/whistle-count-in.png)

![Recording: the note heard, its tuning, the level, the beat dots and the mode, rendered by the build](pictures/whistle-recording.png)

> If the page says "no input: choose mic", open the input screen (`shift` and the mic key) and choose the microphone.

## Play it

Hold a keyboard key. The piece plays in a loop from its start, its first note sounding as the key. With no piece, the synth plays as usual.

## Mend a note

- `blue`: choose a note
- `ochre`: its pitch, a semitone a step, or a scale step when a scale is set; you hear it as you turn
- `grey`: its start, one grid step a click
- `orange`: its length, one grid step a click

`T2` adds a copy of the chosen note right after it. `T3` deletes the chosen note.

## Clear the piece

`shift` + `T3`

The piece is cleared. The settings stay.

## Settings

hold `shift`

- `blue`: grid: 1/4, 1/8, 1/16 (the default), 1/32
- `ochre`: scale: off, major, minor, maj pent, min pent, blues, auto
- `grey`: root note, C to B
- `orange`: the piece's length, up to 32 bars

![shift held: the settings, and the mode over T4, rendered by the build](pictures/whistle-shift-mode.png)

The grid and the scale only change how notes sound and show: set them back and your notes are as you made them.

> Auto (experimental) picks the key after each take. Set the scale by hand if you know it.

## Tidy or raw

`T4`

For the next take. Tidy (the default) puts a take whistled with the dots on the unit's grid, and the page says **tidied: you whistled at** and the unit's tempo. A take at a pace of your own is fitted to the unit's tempo when its pulse is steady, else kept as heard. With tidy, a pause longer than half a beat stays a rest. Raw keeps the notes as heard.

> For a tune with fast pairs of notes (two sixteenths among eighths), set raw: tidy can make one note of such a pair.

## Listening mode

`shift` + `T4`

Toggles **whistle** and **any**. Whistle ignores low sounds such as a room drone; any hears everything.

Re-attack and count-in ideas after Mic Trigger by erhenius (reimplemented; no code taken).
