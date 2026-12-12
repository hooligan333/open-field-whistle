# whistle

A sequencer that takes its notes from the microphone: whistle, hum or sing a tune, mend it with the knobs, and hold a key to play it in a loop. For OS 1.7.3; built for open-field 0.46 (base 67).

![whistle's page with a piece of 14 notes, rendered by the build](pictures/whistle-roll.png)

> Version 5 is a test build: it has not run on a unit yet. TESTING.md in the repository says what to try.

## Choose it

1. In the synth, open the list of sequencers.
2. Choose **whistle** (the last one) with `blue`.

The page shows a roll: time runs left to right, pitch upward.

> The synth's sound must not be amp or vocoder: those take the input for themselves.

## Record a take

`T1`

1. Let the unit go quiet and press `T1`. Wait for "whistle a note to start".
2. Whistle, hum or sing. Your first note starts the take and is beat one.
3. Press `T1` to end the take.

A take also ends at 64 notes or 32 bars. A take with no note keeps the old piece. While recording, `T2` to `T4` and the knobs do nothing.

![Recording: the note heard, its tuning, the level, the beat dots and the mode, rendered by the build](pictures/whistle-recording.png)

> If the page says "no input: choose mic", open the input screen (`shift` and the mic key) and choose the microphone.

## Play it

Hold a keyboard key. The piece plays in a loop from its start, its first note sounding as the key. With no piece, the synth plays as usual.

## Mend a note

- `blue`: choose a note
- `ochre`: its pitch, a semitone a step, or a scale step when a scale is set; you hear it as you turn
- `grey`: its start, one grid step a click
- `red`: its length, one grid step a click

`T2` adds a copy of the chosen note right after it. `T3` deletes the chosen note.

## Clear the piece

`shift` + `T3`

The piece is cleared. The settings stay.

## Settings

hold `shift`

- `blue`: grid: 1/4, 1/8, 1/16 (the default), 1/32
- `ochre`: scale: off, major, minor, maj pent, min pent, blues, auto
- `grey`: root note, C to B
- `red`: the piece's length, up to 32 bars

![shift held: the settings, and the mode over T4, rendered by the build](pictures/whistle-shift-mode.png)

The grid and the scale only change how notes sound and show: set them back and your notes are as you made them.

> Auto (experimental) picks the key after each take. Set the scale by hand if you know it.

## Tidy or raw

`T4`

For the next take. Tidy (the default) fits your steady pulse to the unit's tempo. Raw keeps the notes as heard.

## Listening mode

`shift` + `T4`

Toggles **whistle** and **any**. Whistle ignores low sounds such as a room drone; any hears everything.
