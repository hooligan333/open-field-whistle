# Testing whistle 5

Thank you for trying it. Versions 3, 4 and 5 have not run on a unit yet, so every report helps, also "it worked". A round takes
about half an hour. Read [README.md](README.md) first (install, the keys, the knobs).

`T1` to `T4` are the four keys under the screen, from the left. The knobs, from the left: blue, ochre, grey, orange.

## Before you start

- You need an OP-1 Field with OS 1.7.3 and open-field 0.46 (base 67). Write down the text the start screen shows
  (for example `1.7.3 - open-field 0.46`).
- A synth sound that is not `amp` or `vocoder`. Input switch off, input source the microphone. Note the input gain.
- Note the tempo you test at, and where: a quiet room, or one with a fridge, a fan or traffic.

## What to try

Give each step a letter in your report and say ok, odd, failed or not done.

- **A. Putting it on.** Copy `whistle.pack` into `packs` in disk mode, switch off and on. Did the unit come up? If it
  did not, hold the help key while switching on and say so.
- **B. The page.** Synth, sequencer list, `whistle`. Hold `shift`: the word over `T4` shows the listening mode, "any" or "whistle" (`shift` + `T4` toggles them). A piece saved in the old mode "voice" shows "any".
- **B2. The dots before a note.** Press `T1`. When "whistle a note to start" shows, stay silent for two bars. The four dots at the right should run at the unit's tempo before any note. Then whistle a note: it is beat one. Say if the dots ran and kept the tempo.
- **C. Whistled tunes.** Mode "whistle" (`shift` + `T4`). Set the scale and root by hand (`shift` + ochre knob,
  `shift` + grey knob). For each tune: `T1`, whistle it, `T1`, then hold a key to play it back. Simple tunes are
  best, for example:
  1. C D E F G F E D, slowly (60 bpm), C major.
  2. G F# E F# E D E D, 80 bpm, G major.
  3. D F E G F A G E, 80 bpm, D minor.
- **D. Hummed and sung tunes.** Mode "any". The same tunes hummed, then sung, the scale set by hand.
- **E. Mode "any" with a whistle.** One whistled tune in mode "any", then the same tune in mode "whistle". Same notes?
- **F. Scale by hand against auto.** Record the same tune twice: once with the scale and root set by hand, once with
  the scale "auto" (last in the list). After the auto take the knobs' line shows e.g. "auto G": which key did it
  choose? Did more or fewer notes come out right than by hand?
- **G. One long note.** Whistle one note held for 3 to 4 seconds, then hum one. Expected: one note each. How many
  notes does the roll show?
- **H. Repeated notes.** The same note twice with a short, clear stop between: expected two notes. Then the same note
  twice with a soft re-attack and no real silence: it may become one note. Which did you get?
- **I. A room with background hum.** Only if there is a steady hum or drone in the room. Mode "any": `T1`, wait 5
  seconds, whistle one note, `T1`. Then the same in mode "whistle". Did the hum become a note in either?
- **J. Tidy and raw.** `T4` alone switches tidy and raw for the next take. Record one tune each way. After a tidy take
  the page says "tidied: you whistled at ..." or "no steady pulse: kept as heard": which?
- **K. The mode while recording.** Press `T1`, then `shift` + `T4`: the mode must not change (the page shows "mode whistle" or "mode any"). Press `T1` to end.
- **L. Off and on.** Set mode "whistle", switch the unit off and on, choose `whistle`: is the piece there, still in
  mode "whistle"?

## What to report

For each take (C to J):

- What you did: the tune, whistled, hummed or sung, the mode, the scale (by hand or auto), the tempo, tidy or raw.
- What it recorded: how many notes against how many you made, and whether it sounded like what you did.
- **Split notes:** one note you held that came out as several.
- **Notes an octave or more too high** (or too low).
- **Notes you did not make**, and notes you made that are missing.
- **Timing:** does it play back evenly? Are notes early, late, too long or too short?

Then the start-screen text, the letters A to L with ok, odd, failed or not done, and anything else that was odd.

## The unit's log files

The unit writes a log file at every start. The lines whistle writes are tagged `whistle` and say `whistle:` after
the tag. They help most when they come from the starts in which you tested.

1. Switch the unit to disk mode: `shift` + `COM`, then `T4`.
2. On the computer, open the `logs` folder at the top of the unit's disk. It shows the 64 newest log files; the
   newest one is the current start.
3. Copy the newest log files, those of the starts you tested in, and leave disk mode.

The install page of open-field, when connected to the unit, also has a **save logs** button that downloads the last
three start logs as a `.zip`.

The logs are plain text. Look through them before you attach them; if you would rather not attach whole files, paste
the lines that contain `whistle`.

## Sending it

Open an issue with the form [Test report](.github/ISSUE_TEMPLATE/test-report.md) (on GitHub: **Issues**, **New
issue**, **Test report**) and attach the log files.
