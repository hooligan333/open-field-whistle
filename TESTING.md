# Testing whistle 7

Thank you for trying it. Versions 3 to 7 have not run on a unit yet, so every report helps, also "it worked". A round takes
about 45 minutes. Read [README.md](README.md) first (install, the keys, the knobs).

`T1` to `T4` are the four keys under the screen, from the left. The knobs, from the left: blue, ochre, grey, orange.

## Before you start

- You need an OP-1 Field with OS 1.7.3 and open-field 0.46 (base 67). Write down the text the start screen shows
  (for example `1.7.3 - open-field 0.46`).
- A synth sound that is not `amp` or `vocoder`. Input switch off, input source the microphone. Note the input gain.
- Note the tempo you test at, and where: a quiet room, or one with a fridge, a fan or traffic.

## What to try

Give each step a letter in your report and say ok, odd, failed or not done.

**Each take**, unless the step says otherwise: set the unit's tempo, press `T1`, keep quiet through the count-in
("count-in 4" to "1"), begin on the first dot after "whistle a note to start", keep with the dots, and press `T1` to
end. Then hold a key to play it back. `T4` on "tidy".

- **A. Putting it on.** Copy `whistle.pack` into `packs` in disk mode, replacing the old one, switch off and on. Did
  the unit come up? If it did not, hold the help key while switching on and say so.
- **B. The page.** Synth, sequencer list, `whistle`. Hold `shift`: the word over `T4` shows the listening mode, "any"
  or "whistle" (`shift` + `T4` toggles them). A piece saved in the old mode "voice" shows "any".
- **C. The count-in.** At 120 bpm press `T1`. The page should show "count-in 4", "3", "2", "1", one a beat (2 seconds
  in all), then "whistle a note to start". Stay silent for two bars more: the four dots run at the unit's tempo. Then
  whistle a note: it is beat one. Did the count follow the beat? At 200 bpm it should take about 1.5 seconds. Then
  press `T1`, whistle at once through the count-in and stop, and whistle again after "whistle a note to start": the
  take should start at the second whistle. Where did it start?
- **D. The first note right after the count-in.** Mode "whistle", 80 bpm. Tap a keyboard key and press `T1` within a
  second. Keep quiet through the count-in, whistle a short note right on the first dot, then two more on the next
  dots, `T1`, play it back. The same at 120 and at 160 bpm. Expected: no "wait" after the count-in, and the first
  note there, as long as the others. At each tempo, was the first note whole, cut short or missing? At 160 bpm or
  slower, the log line `whistle: take: first note at <q> q from T1, unit at <bpm>` should say about 128.
- **E. Whistled tunes with the dots.** Mode "whistle" (`shift` + `T4`). Set the scale and root by hand (`shift` +
  ochre knob, `shift` + grey knob) and the unit's tempo to the tune's:
  1. C D E F G F E D, 60 bpm, C major.
  2. G F# E F# E D E D, 80 bpm, G major.
  3. D F E G F A G E, 80 bpm, D minor.

  Expected: it plays back on the beats at the unit's tempo, and for three seconds the page says "tidied: you
  whistled at 60" (or 80). A number a little off means the take was stretched. Right notes? On the beats? Which
  number?
- **F. Hummed and sung tunes.** Mode "any". The tunes of E hummed, then sung, each begun on the first dot. As in E.
- **G. Mode "any" with a whistle.** One whistled tune in mode "any", then the same tune in mode "whistle". Same notes?
- **H. Scale by hand against auto.** Record the same tune twice: once with the scale and root set by hand, once with
  the scale "auto" (last in the list). After the auto take the knobs' line shows e.g. "auto G": which key did it
  choose? Did more or fewer notes come out right than by hand?
- **I. Rests.** Mode "whistle", 100 bpm, C major. One take: C, E (quarters), a quarter rest, G (a quarter); then C D
  (eighths), an eighth rest, E F G (eighths), an eighth rest, C. Stop each note cleanly before a rest. Expected: the
  quarter rest stays; an eighth rest stays when the note before it was short. Which of the three rests are in the
  playback?
- **J. A sixteenth pair, tidy and raw.** Mode "whistle", 100 bpm, C major. C D (eighths), E F (two sixteenths), G E D
  C (eighths), an eighth rest. Three takes with tidy, then `T4` to "raw" and three more. Expected: tidy may make E F
  one note in some takes (a known limit); raw keeps E and F apart, unless one is half as long as the other or less
  and runs straight into it. For each take: which notes were lost or merged? Set `T4` back to "tidy".
- **K. A note still sounding at `T1`.** Mode "whistle", 100 bpm, C major. Whistle C D E, hold the E, and press `T1`
  while still whistling it. Expected: the E is in the playback at the pitch you whistled. Was it?
- **L. A key held through the count-in.** Move the keyboard so that a key sounds where you whistle (a G, say). Press
  `T1`, then at once hold that key through the count-in and let go as it ends. The page says "wait" while the key's
  sound dies, then "whistle a note to start". Whistle the key's pitch, then two other notes, `T1`. Expected: the
  first whistled note is kept. Was it?
- **M. One long note.** Whistle one note held for 3 to 4 seconds, then hum one. Expected: one note each. How many
  notes does the roll show?
- **N. Repeated notes.** The same note twice with a short, clear stop between: expected two notes. Then the same note
  twice with a soft re-attack and no real silence: it may become one note. Which did you get?
- **O. Tongued repeats.** In an echoing room (a bathroom or hall), mode "whistle", 120 bpm: whistle one note 8 times,
  tonguing each ("tu-tu-tu") without stopping the sound. Expected: 8 notes. Then one note held 3 seconds with a slow
  wobble in loudness: expected one note. How many did you get each time?
- **P. A drone.** Only if you can make a steady drone: a low synth note on another device or a hum through a speaker
  (about B2, 123 Hz). Let it sound before `T1` and keep it sounding to the end. Mode "any": after "whistle a note to
  start", whistle C D E with small gaps, `T1`. Then the same in mode "whistle". Expected: the take starts at your
  first whistle, and no notes at the drone's pitch, also in the gaps. Was the first note yours? Any drone notes? Then
  start the drone only after your first note: it is not learned and may make notes; how many?
- **Q. Tidy at a pace of your own, and raw.** Whistle a tune evenly, not with the dots, a little faster or slower
  than the unit. After the tidy take the page says "tidied: you whistled at ..." or "no steady pulse: kept as heard":
  which, and with which number? Then the same tune with `T4` on "raw". Set `T4` back to "tidy".
- **R. The mode while recording.** Press `T1`, then `shift` + `T4`: the mode must not change (the page shows "mode
  whistle" or "mode any"). Press `T1` to end.
- **S. Off and on.** Set mode "whistle", switch the unit off and on, choose `whistle`: is the piece there, still in
  mode "whistle"?

## What to report

For each take (C to Q):

- What you did: the tune, whistled, hummed or sung, the mode, the scale (by hand or auto), the tempo, tidy or raw.
- What it recorded: how many notes against how many you made, and whether it sounded like what you did.
- **Split notes:** one note you held that came out as several.
- **Notes an octave or more too high** (or too low).
- **Notes you did not make**, and notes you made that are missing.
- **Timing:** does it play back evenly? Are notes early, late, too long or too short?

Then the start-screen text, the letters A to S with ok, odd, failed or not done, and anything else that was odd.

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
