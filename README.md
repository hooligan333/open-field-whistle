# whistle

whistle is an [open-field](https://github.com/LaP0573/open-field) sequencer for the OP-1 Field that takes its notes from the microphone: whistle, hum or sing a tune, mend it with the knobs, and hold a key to play it in a loop. This is a test build, not yet run on a unit. Get `whistle.pack` from the latest pre-release, [version 5](https://github.com/hooligan333/open-field-whistle/releases).

![whistle's page with a piece of 14 notes](pictures/whistle-roll.png)

## Requirements

- OS 1.7.3 with open-field 0.46 (base 67). Not for other firmware: it reads the microphone at a fixed place in the memory of OS 1.7.3.
- The synth's sound must not be `amp` or `vocoder`: those take the input for themselves.

## Install and remove

1. Switch the unit to disk mode (`shift` + `COM`, then `T4`).
2. Copy `whistle.pack` into the `packs` folder, replacing an older one.
3. Leave disk mode and switch the unit off and on.

To remove it, delete `whistle.pack` from `packs` in disk mode and restart. If the unit does not start, hold the **help** key (the message-bubble key right of the volume knob) while switching on: it starts with no packs.

The piece and its settings are kept in `whistle.bin` in the pack's folder. Version 2 cannot read this file: going back to it empties the piece.

## Quick start

1. In the synth, open the list of sequencers and choose `whistle` (the last one) with the blue knob.
2. Let the unit go quiet and press `T1`. Wait for "whistle a note to start".
3. Whistle, hum or sing. Your first note starts the take and is beat one.
4. Press `T1` to end the take.
5. Hold a key: the piece plays in a loop, its first note on that key.

## Controls

`T1` to `T4` are the keys under the screen, from the left. The knobs, from the left, are blue, ochre, grey and red.

| Control | What it does |
| --- | --- |
| `T1` | Start a take (the sequencer must be on). Press again to end it. A take also ends at 64 notes or 32 bars. A take with no note keeps the old piece. |
| `T2` | Add a copy of the chosen note right after it. |
| `T3` | Delete the chosen note. |
| `T4` | Tidy or raw, for the next take. Tidy (the default) fits your steady pulse to the unit's tempo. Raw keeps the notes as heard. |
| `shift` + `T3` | Clear the piece. The settings stay. |
| `shift` + `T4` | Listening mode: whistle ignores low sounds such as a room drone; any hears everything. |
| blue knob | Choose a note. |
| ochre knob | The chosen note's pitch: a semitone a step, or a scale step when a scale is set. You hear it as you turn. |
| grey knob | The chosen note's start, one grid step a click. |
| red knob | The chosen note's length, one grid step a click. |
| `shift` + blue knob | Grid: 1/4, 1/8, 1/16 (the default), 1/32. |
| `shift` + ochre knob | Scale: off, major, minor, maj pent, min pent, blues, auto. Auto (experimental) picks the key after each take; set the scale by hand if you know it. |
| `shift` + grey knob | Root note, C to B. |
| `shift` + red knob | The piece's length, up to 32 bars. |
| `shift` + `T1`, `shift` + `T2`, a knob pressed | Nothing. |
| a keyboard key, held | Play the piece in a loop from its start; its first note sounds as the key. With no piece, the synth plays as usual. While recording, keys sound but the pack does not hear them. |
| any `T` key but `T1`, or any knob, while recording | Nothing (its word on the page goes dim). |

The grid and scale only change how notes sound and show: set them back and your notes are as you made them.

## The screen

- Top: the count of notes and bars, and REC or PLAY. Above the roll: the chosen note, its start and length.
- While recording: the note heard, how sharp or flat it is, the level, four beat dots at the unit's tempo, and the mode.
- Foot: what each knob and key does now. With `shift` held: the settings, and the mode over `T4`.
- "no input: choose mic": open the input screen (`shift` + mic key) and choose the microphone.

![recording](pictures/whistle-recording.png) ![shift held](pictures/whistle-shift-mode.png) ![scale auto](pictures/whistle-scale-auto.png)

[docs/whistle.md](docs/whistle.md) has the full guide and tips.

## Testing

[TESTING.md](TESTING.md) says what to try. Report with the [Test report](.github/ISSUE_TEMPLATE/test-report.md) issue form.

## Building from source

See [source/BUILDING.md](source/BUILDING.md).

## License

MIT, see [LICENSE](LICENSE). Unofficial; not made, endorsed or supported by Teenage Engineering.
