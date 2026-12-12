# whistle

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field on OS 1.7.3: **a sequencer that takes its notes from the microphone: whistle, hum or sing a tune, mend single notes with the knobs, and hold a key to play it in a loop.**

![whistle's page with a piece of 14 notes](pictures/whistle-roll.png)

The page with a piece of 14 notes in 4 bars, note 1 chosen. The build's render of the page: the pack's own drawing code with the base's letters, run on a computer and enlarged 2 times. It is not a photo of the unit.

## Status

- **A test build.** This is version 5, `whistle.pack`, 67,852 bytes, SHA-256 `93ed6e8380be16324e6c258c93c432c306664fea22caec3f1a211dfe3877760b`. It is here so that people can test it. It is not listed on open-field's install page.
- **Versions 3, 4 and 5 have not run on a unit yet.** It was built and checked on a computer (the tests of its parts and a whole-pack simulation, 0 failed) and started once in an emulator, with no error line.
- **Versions 1 and 2 ran on one unit**, by hand (OP-1 Field, OS 1.7.3, open-field 0.46). Version 1 loaded beside 55 other packs, kept its listening inside the cost it declares, and heard whistled and hummed tunes, but its notes came out messy. Version 2's round found one long note split into several, the tracker stuck on an overtone, and a steady low drone (B2, about 117 Hz) taken as a note. Version 3 answers that round.
- **It needs open-field 0.46 (base 67) on OS 1.7.3.** It reads the unit's input at one place in the firmware's memory. That place was found by a probe pack that logged the input block on a unit with OS 1.7.3: it holds the live microphone. On other firmware that place may hold something else, so the pack does not belong there.
- **The synth's sound must not be `amp` or `vocoder`.** Those take the input for themselves.

## Install

1. Switch the unit to disk mode (`shift` + `COM`, then `T4`).
2. Copy `whistle.pack` into the `packs` folder (replace an older `whistle.pack`).
3. Leave disk mode, switch the unit off and on.

If the unit does not start with it, hold the **help** key (the message-bubble key just right of the volume knob) while switching on. The unit then starts with no packs. Delete `whistle.pack` from `packs` in disk mode and restart.

To take it off, delete `whistle.pack` from `packs` in disk mode and restart.

## Use

Keys and knobs are named by place: `T1` to `T4` are the four keys under the screen, from the left. The knobs, from the left, are blue, ochre, grey and orange.

Go to the synth and open the list of sequencers. `whistle` is the last one: choose it with the blue knob. Its page shows a roll: time runs left to right, pitch upward. With no piece yet the page says "no piece: T1 records".

**Recording.** Press `T1`. The page says "wait" for a moment, then "whistle a note to start". Whistle, hum or sing: **the first note you make starts the take and is beat one.** Four dots at the right show the beat at the unit's tempo from the moment it listens; the first note you make is beat one (nothing clicks: the microphone would hear it). The page shows the note it hears, how sharp or flat it is, and the level. Press `T1` again to end the take. A take also ends by itself at 64 notes or 32 bars. A take with no note leaves the piece as it was.

![whistle recording in mode whistle](pictures/whistle-recording.png)

Recording: A6 heard, the beat dots at the first beat, "mode whistle" under them. The build's render of the page, enlarged 2 times.

**Playing.** Hold a key of the keyboard: the piece plays from its start, in a loop, as long as you hold. Its first note sounds as the key you pressed, so the high register of a whistle does not matter. With no piece, the keyboard plays the synth as usual.

**The knobs** (not while recording):

| Knob | On its own: the chosen note | With `shift`: the settings |
| --- | --- | --- |
| blue | chooses a note | the grid: 1/4, 1/8, 1/16, 1/32 (it starts at 1/16) |
| ochre | the note's pitch: a semitone a step, or a step of the scale when one is set; it sounds as you turn | the scale (list below) |
| grey | the note's start, one grid step a click | the root note, C to B |
| orange | the note's length, one grid step a click | the piece's length in bars |

**The keys:** `T1` records and ends a take. `T2` adds a copy of the chosen note right after it. `T3` deletes the chosen note; `shift` + `T3` clears the whole piece (the grid, scale and root stay). `T4` switches **tidy** and **raw** for the next take: tidy fits your own steady pulse to the unit's tempo (the page then says e.g. "tidied: you whistled at 124"); raw keeps the notes as heard.

**`shift` + `T4`: the listening mode.** It toggles any and whistle (not while recording). "whistle" ignores low sounds (a room drone, a hum). "any" listens to everything. A piece saved in the old mode "voice" loads as "any". With `shift` held, the word over `T4` shows the mode. It is kept with the piece.

![shift held: the word over T4 shows the mode](pictures/whistle-shift-mode.png)

`shift` held: the knobs' line shows the settings and the word over `T4` shows the mode, "whistle". The build's render of the page, enlarged 2 times.

**The scale list** (`shift` + ochre knob): off, major, minor, maj pent, min pent, blues, auto. The grid and the scale only pull the notes on the way to the page and the sound: set them back and your notes are as they were. **auto is experimental:** at the end of a take the pack picks the key and sets the root, and the knobs' line shows e.g. "auto G". On the test recordings it was checked on, auto named 143 of 192 notes right, the scale and root set by hand 171, no scale 132. **Set the scale by hand when you know the key.**

![scale auto: the knobs' line shows auto G](pictures/whistle-scale-auto.png)

The scale auto after a take: "auto G" and "root G" on the knobs' line. The build's render of the page, enlarged 2 times.

**Tips**

- Leave the input switch off: the pack hears the microphone anyway. If the page says "no input: choose mic", open the input screen (`shift` + the mic key) and choose the microphone.
- Whistle evenly, with small gaps between notes. To repeat a note, leave a real short silence.
- Let the unit's own sound die away before `T1`: the pack waits until it has been gone for half a second, and a long reverb or delay can be heard as a note.
- The tape's sound is heard too: wear headphones to whistle along to the tape.
- A note sung exactly between two keys can land on either. Set a scale to pull it to the side you meant.

The piece and its settings are kept in a file of the pack's own folder and are there after a restart. [docs/whistle.md](docs/whistle.md) has the full guide.

## Limits

- One piece, at most 64 notes and 32 bars, four beats a bar. A very short note (a tenth of a second) can be missed.
- Keys played while you record sound, but the pack does not hear them.
- Only for OS 1.7.3 with open-field 0.46, and not with an `amp` or `vocoder` sound (above).

## Testing

Tests on a unit are what this build needs. [TESTING.md](TESTING.md) says what to try, what to report and how to copy the unit's log files. Report with the issue form [Test report](.github/ISSUE_TEMPLATE/test-report.md) (on GitHub: **Issues**, **New issue**, **Test report**).

## Files

| Path | What |
| --- | --- |
| `whistle.pack` | The pack, version 5 |
| `source/` | Its source and recipe; [source/BUILDING.md](source/BUILDING.md) says how to build it |
| `docs/whistle.md` | The full guide |
| `TESTING.md` | What to try and what to report |
| `.github/ISSUE_TEMPLATE/test-report.md` | The test report form |
| `changes.json` | What version 5 brings |
| `pictures/` | The build's renders of the page |
| `LICENSE` | MIT |

## Build

Copy `source/` into an open-field tree as `examples/whistle/` and build `examples/whistle/pack/recipe.json` with `tools/pack_build.py build3`; [source/BUILDING.md](source/BUILDING.md) gives the tree, the toolchain and the command. Built this way against open-field 0.46 (commit 36d3d96, base 67), it comes out byte for byte as the file here.

Unofficial; not made, endorsed or supported by Teenage Engineering. MIT licence.
