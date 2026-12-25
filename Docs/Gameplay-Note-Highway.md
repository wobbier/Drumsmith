# Gameplay: The Note Highway

> Updated 2026-12-09 against the working tree: stand-ins for unbound crash 2 / splash / china pads (DRU-110 follow-up).
>
> Verified against the working tree on 2026-11-08 (the gameplay rewrite, not yet committed). Engine submodule at 8cee2340.
>
> Updated 2026-11-17 against the working tree (the Linear ticket pass, DRU-14 to DRU-54, on game commit 4f29840; engine submodule at c5bb6135): double bass kicks, the resume run-up, the countdown's start marker, average timing and the `--practice` / `--pause-at` flags. The rest is as last verified.
>
> Updated 2026-11-27 against the working tree (DRU-99, on game commit 63e7ea2): Song practice, song time and the player's time, the `--practice-*` flags.
>
> Updated 2026-11-27 against the working tree (DRU-98, on game commit 63e7ea2): the crowd meter in play (Failing a song), the results' verdict, `--highway-autoplay-miss`.
>
> Updated 2026-12-02 against the working tree (on game commit dbd6a65): the crowd meter is a strip of lights on the right rail, no longer an RmlUi bar (Failing a song → The meter's strip).
>
> Updated 2026-11-29 against the working tree (on game commit 63e7ea2): a guitarist's second highway (`SetupGuitar`, `UpdateGuitar`), covered in `Docs/Guitar.md`.
>
> Checked against the code on 2026-12-02 (DRU-105, working tree on game commit 8e6c4ec): which runs are recorded (autoplay is), the ways into song practice (Song practice), and the crowd meter's rules. Reading only: nothing new was run.

`NoteHighwayCore` end to end: how a selected track becomes notes on the highway, the song clock, how hits are judged and scored, what the player sees and hears, and the end of a song. Appendix: the experimental vocals mode.

## Overview

`NoteHighwayCore` is a scene-loaded core (declared in `Assets/Example.lvl`) filtering on `Transform + NoteTrigger`. It receives `LaunchPlayTrackEvent`, builds a state per chart note (spawning gems only for the stretch of highway in view), lays the lanes out for that chart, starts the stems after a lead-in, and every frame advances its own song clock, judges keyboard and MIDI hits per lane, marks passed notes as misses, moves the highway, and fills the `in_game` view model the HUD in `Assets/UI/InGameMenu.rml` shows.

## Key Files

| Path | Role |
|------|------|
| `Game/Source/Cores/NoteHighwayCore.h` / `.cpp` | The core: clock, lanes, judging, score, HUD values |
| `Game/Source/Components/NoteTrigger.h` | Per-note data on each note entity |
| `Game/Source/CoreGame/PracticeSession.h` / `.cpp` | Song practice's maths and bookkeeping: speed steps, sections, the loop, the count-in, passes (no engine in it) |
| `Game/Tests/Source/PracticeSessionTests.cpp` | Its tests |
| `Game/Source/CoreGame/CrowdMeter.h` / `.cpp` | The crowd meter that fails a campaign song (Crowd meter, Failing a song) |
| `Game/Tests/Source/CrowdMeterTests.cpp`, `CrowdVerdictTests.cpp` | Its tests, and those of the decisions the highway makes with it (where it runs, the danger state, the verdict) |
| `Game/Source/Midi/MidiDevice.h` / `.cpp` | Timestamped MIDI queue (RtMidi callback) |
| `Assets/Prefabs/Notes/DrumGem.prefab`, `CymbalGem.prefab`, `CymbalRing.prefab`, `KickBar.prefab` | The note models (`Assets/Models/Notes/`), each with a diffuse and an emissive ramp texture (`Assets/Textures/Notes/`) |
| `Tools/NoteAssets/build.py` | Generates those models and textures (plain Python; see "Note models" below) |
| `Assets/Example.lvl` | Gameplay scene: lane entities, `TrackMover` (camera, its fog, the strike `Bar`), the cores |
| `Assets/Prefabs/Highway/HighwayBox.prefab` | The unit cube every highway piece and note marking is spawned from (plain white texture) |
| `Assets/UI/InGameMenu.rml` / `.rcss` | HUD, countdown, results, pause menu |

## How It Works

### Track setup

`SetupTrack( track, index )` (from `LaunchPlayTrackEvent`, or `--play-track <index>` on the command line):

1. `ShutdownTrack()` deletes the previous notes and stops audio.
2. `TrackData::LoadNoteData()` reads `NoteData.txt` (pad, stroke, velocity per note, and the beat grid); notes are sorted into one time-ordered list per lane (`m_laneNotes`). Open and closed hi-hat share a lane (the stroke tells them apart, below); the hi-hat pedal has its own.
3. `LayoutLanes()` places only the columns this chart uses (`ShowsColumn()`: the three toms appear together if any tom is charted), left to right: crash, hi-hat, splash, snare, high/mid/floor tom, ride, second crash, china. The pedal draws in the hi-hat's column. Spacing is up to 1.8 units, shrunk so the highway is at most 8 units wide with every column at full width; tom columns are then drawn at 0.7 of that (`kTomLaneScale`, `LaneWidth()`), so a kit with toms comes out narrower than the cap; the kick stays at the centre as a bar across all columns, and the strike `Bar` is scaled to the same width.
4. `BuildHighway` adds the highway pieces, and `BuildBeatLines` reads the beat grid (below).
5. Each frame `UpdateWindow` spawns the notes and beat lines on the visible highway: from the back end (`kHighwayBehind`) to the far end (`kHighwayLength`), plus half a second each side, so a gem has its colour before it comes into view. Whatever leaves that stretch is deleted. Only these have entities: the renderer visits every entity each frame, seen or not, so a dense chart (3,649 notes and 885 beat lines in Beast and the Harlot) kept around 5,000 entities alive for the whole song. Now it keeps about 150. `SpawnNote` builds each note in its lane at `Z = time × speed`, shaped by pad and stroke (the table below). Each lane keeps its live range (`LaneNotes::Live`, binary-searched by time), so a frame touches only the notes entering or leaving it.
6. The `AudioPack` starts loading the stems; the clock is set to `-kLeadInMs` (2 s).

Speed is the chart's `NoteSpeed` times the player's **Highway Speed** (`GameSettings::HighwaySpeed`, 50-200%, on the settings page and in the pause options). Changing it mid-song moves every spawned note and beat line to its new place (`ApplySpeed`); the window then spawns or deletes at the new speed.

Colours come from `PadUtils::GetNoteColor`, pushed away from grey (`Vivid`). A note shows its colour as a glow (`EmissiveColor`), since the scene has no lights; its material colour stays near white and only lights the pale base. Every colour goes through `Tint`, which applies it once the mesh's model has bound: binding (`Mesh::BindModelMesh`) rebuilds the material from the prefab's saved one, which would undo an earlier colour.

### Starting at the drums

For a song with at least 15 seconds before the first drum hit, the free play card offers **Play Full Song** and **Start at Drums**. The normal play action keeps the full recording. A campaign booking plays its opening in full. Once the first hit has arrived, the pause and results menus also offer a restart at the drums. Practice, calibration, a guitarist playing alongside the drummer and uninterrupted shows keep their own starts.

`BeatGrid::DrumStart` counts back two measure lines before the selected chart’s first hit. It leaves at least three seconds to read the highway and uses eight beats if the chart has no usable bar markers. `NoteHighwayCore` moves the stems together as soon as they are ready. This initial position preserves every playable note and the run’s score eligibility. Debug scrubbing keeps its usual scoring rules. To check a chart directly, run the gameplay scene with `--play-track N --start-at-drums --highway-log`.

### Note shapes

| Note | Shape |
|------|-------|
| Kick | A thin, square-ended orange bar from rail to rail, lying on the highway. The drums stand just clear of its top and it is deeper front to back than they are, so a kick on a note's beat passes under it whole and shows either side |
| Double bass kick | The bar on its foot's half of the highway (right foot right, left foot left), with a thin line across the other half |
| Snare, toms | A hard-edged block with cut corners and flat tones (`DrumGem.obj`). The three toms have a colour each: blue, violet, green |
| Hi-hat, crashes, ride, splash, china | A bowed disc with a bell (`CymbalGem.obj`), floating above the lane and the kick |
| Open hi-hat | The disc with its middle open (`CymbalRing.obj`) |
| Hi-hat pedal | A small kick-shaped bar in the hi-hat column, with its own small target pad |
| Rimshot (cymbal: edge) | White strip along the near edge |
| Cross-stick | White bar down the left side |
| Bell | White dot on the cymbal's bell |
| Ghost (velocity ≤ 40) | 70% size, lower, dim |
| Accent (velocity ≥ 120) | Taller, glows brighter |

Markings are separate entities in the note's lane (`NoteState::Decorations`), hidden, greyed and moved with their note.

**Note models.** `python3 Tools/NoteAssets/build.py` writes the four models and their textures; delete the cooked `.assbin` / `.dds` twins afterwards and a tools build recooks them. Each model is one unit wide with its base at y = 0, so a note's x scale is its width. Every vertex's v is a place on a ramp (base trim, seam, body, crest, top) and the two textures say what each place looks like: the emissive ramp is multiplied by the note's colour and by the prefab's `EmissiveIntensity` (6), so the trim and crest go past white and bloom while the body keeps its colour. Changing the look is a matter of editing the ramps in `textures()`; changing a shape means updating the heights in `NoteHighwayCore.cpp` (`kGemTop`, `kCymbalBellTop`...) that place the markings. The textures are square on purpose: as 32 × 512 strips they rendered striped wherever they were minified.

**Double bass** (`KickFeet::Assign` in `Game/Source/CoreGame/ChartAdvice.h`, called from `NoteHighwayCore::AssignKickFeet`). Where a chart marks kicks for the second pedal (`NoteData::m_secondPedal`, Rock Band's 2x kick note), those are the left foot's, and an unmarked kick within 260 ms either side of one is the right foot's. A chart with no marks is read by spacing: a run of three or more kicks no more than 150 ms apart alternates, right foot first; two quick kicks stay full bars (one foot plays those). Every other kick is a full bar. Judging doesn't know feet: either pedal hits either bar.

### The highway

The camera sits 10 units up and 16 behind the strike bar, tilted 24° down, with a 32° vertical field of view. The narrow view keeps a note's screen speed nearly even over its approach (it about quadruples between 2 s out and the bar, where the old close, wide camera multiplied it about tenfold). Black fog on the camera's `PostProcess` (from 45 units) fades the far end; bloom is on and AO off.

Built per chart from `HighwayBox.prefab`:

| Piece | Where | Shows |
|-------|-------|-------|
| Surface | Child of `TrackMover`, from 6 units behind the bar to 120 ahead | A near-black plane under the lanes |
| Rails and dividers | Same | Brighter edge rails, faint lines between lanes |
| Target pads | Same, at the bar | One per lane in its colour; a hit lights it, fading over 0.15 s. Kick hits flash the strike bar orange |
| Strike bar | `Example.lvl`'s "Bar", resized by `LayoutLanes` | A thin line rail to rail (`kStrikeBar*`), under the target pads and every note. It's shallower than a pad, so it shows only in the gaps between pads (`static_assert`s hold the order: surface, bar, pads and kick, drums). A kick hit flashes it orange |
| Beat lines | Song space (under the kick lane), at each beat's time | Faint beat lines, brighter and thicker measure lines |

Beat and measure lines come from the chart's beat grid: `TrackData::m_beats` from `NoteData.txt`, else read from `notes.mid` next to the song by `CustomTrackDefineTest::ReadMidiBeats` (its BEAT track when it has one, else the tempo map and time signatures; `Docs/Songs-and-DLC.md` → conversion). The metronome, practice count-in and sections, venue, band, crowd and Track Editor all read the same grid. Charts without a `notes.mid` (12 of the 20 in `Assets/DLC/` today, including every native chart) get none: `TrackData`'s BPM is a placeholder and wrong lines read worse than none.

### The song clock

`m_songTimeMs` is the song position the game works from:

| State | Clock |
|-------|-------|
| Loading | Held at −2000 ms until every stem is loaded |
| LeadIn | Advances by frame time; at 0 the stems start (`AudioPack::Play`, DSP-scheduled) |
| Playing | Advances by frame time (the running average while frames are steady, so vsync's measured-time wobble doesn't judder the highway and venue; the real time on a late frame); whenever FMOD's position moves (once per mixer block) it measures the gap, and the following frames close it with a 100 ms time constant instead of stepping; jumps if they are more than 120 ms apart |
| Failed | The crowd meter emptied (Failing a song): frame time times the sagging speed for 1.8 s, with no steering to FMOD, then Finished |
| Finished | Stops |

So the clock is smooth frame to frame, never runs backwards visibly, and stays locked to the audio (the `--highway-log` flag shows them within about 10 ms headless). Frame time is clamped to 100 ms per step so a hitch can't fling it.

Two derived times use the player's calibration (`GameSettings`, set on the settings page):

- **Judge time** = clock − `AudioLatency`: the song position the player is hearing.
- **Visual time** = judge time + `VideoLatency`: what to draw, early by the display's delay.

The `TrackMover` (camera and strike bar) sits at `Z = visual time × NoteSpeed` every frame, with no smoothing: a note crosses the bar exactly when it should be hit.

### Input and judging

Each frame, `GatherHits` collects every hit as `(pad, song time)`:

- **Keyboard:** every pad whose key was pressed this frame, at the judge time.
- **MIDI:** every note-on queued since the last frame (`MidiDevice::PumpMessages`). Messages are stamped on RtMidi's thread when they arrive, so each is judged at judge time minus its age (capped at 250 ms). MIDI works on every platform.
- **Autoplay:** `--highway-autoplay [offset ms]` adds a hit for every note at its time plus the offset.

Each input is resolved to the pads and strokes it's bound to (`PadMappingStorage::Resolve`; `Docs/MIDI-and-Pads.md`) and becomes one hit per lane (`AddHits`). A hit knows its pad when the input means only one pad of the lane, and its stroke when the input says (MIDI does, a key doesn't).

**Pads the kit lacks.** When the notes are built (`BuildNotes`), a `Crash2`, `Splash` or `China` note whose pad has nothing bound to it in `PadMappingStorage` (no keyboard key, no main or further MIDI note: `PadMappingStorage::IsBound`) is moved to the crash (`Crash1`): judged in its lane, drawn as a crash gem, counted in the note total. Where the crash already has a note at that millisecond, its own or another stand-in's, the moved note is dropped. The decision is the pure `PadStandIn::PlayedPads` (`Game/Source/Editor/PadBindings.h`). A pad that is bound keeps its notes, so a kit that binds all three (even to the ride's note, as one mapping in use does) plays as before. The bindings are read when a song is set up (`SetupTrack`): a rebind mid-song changes nothing until `SetupTrack` runs again (the next song started). The Track Editor's preview (`BeginPreview`, `RefreshPreview`) shows the chart as written, with no stand-ins. The take's recorded chart (`notes` in a performance record) keeps the chart's own pads. Other pads (the hi-hat pedal included) have no stand-in.

Hits are judged in time order. `JudgeHit` takes the closest unjudged note in that pad's lane within the widest window; hits in different lanes never interfere, so chords (kick + cymbal) register in full. A hit with no note in reach scores nothing. Then the **technique** check: a known pad that differs (closed hi-hat for an open note) or a known stroke that differs (head for a rimshot) is a wrong technique, judged by **Technique** (`GameSettings::TechniqueStrictness`, on the settings page):

| Setting | Wrong technique |
|---------|-----------------|
| Off | A normal hit |
| Lenient (default) | One grade lower (Perfect → Great → Good), combo kept |
| Strict | A miss |

The HUD names the wanted technique ("OPEN HI-HAT!", "RIMSHOT!", "BELL!"), and the results count wrong techniques. Velocity (ghosts, accents) is drawn but not judged. `JudgeMisses` then walks each lane from its cursor and marks every note whose window has passed as missed. Both only look at notes near the cursor, so the per-frame cost no longer grows with the chart.

| Judgement | Window (either side) | Points |
|-----------|----------------------|--------|
| Perfect | 30 ms | 100 |
| Great | 60 ms | 75 |
| Good | 90 ms | 50 |
| Miss | note passed the Good window | 0, combo resets |

Points are multiplied by the combo multiplier: ×1, rising by one every 10 notes in a row to ×4. Accuracy weighs Perfect 1, Great 0.75, Good 0.5, Miss 0.

### Feedback

- **Drum stems:** a miss mutes the drum stems (`drums.ogg`, `drums_1..4.ogg`, via `AudioPack::SetDrumVolume`), and the next hit brings them back, so the player hears their part drop out. A song without separate drum stems can't do this.
- **Notes:** a hit note is scaled to zero the same frame (its entity is deleted the next); a note that goes past the Perfect window unhit dims to 40% of its colour (`DimLate`, from `JudgeMisses`) and can still be hit for Great or Good; a missed note turns grey and scrolls past, and is deleted once it is off the back of the highway.
- **HUD (`in_game` model):** a floating strip of ten lights runs parallel to the left rail. It fills from the strike line toward the far end as the next multiplier approaches, fills completely at ×4 and flashes red when an earned multiplier breaks. After 2.5 seconds at the same fill and tier, the whole strip fades over 0.4 seconds. A change immediately brings it back. The rolling score and milestone appear beside the rail at each multiplier step and every fifty consecutive hits, then fade after about 1.3 seconds. Pause shows score, accuracy and current streak. Perfect hits light their pads. Misses, timing errors and technique hints briefly appear below the strike line. The opening lead-in shows the track, artist and pause hint. The numbered count-in can recur during practice. Enabled lyrics yield to the countdown and story captions.
- **End:** once every note is judged and the audio has stopped, the results screen shows score, accuracy, each judgement's count, the average timing of the hits (`avg_timing`: so many ms early or late) and the best combo, with Retry (reloads the scene with the same track) and Continue (the library; after a practice lesson, Lessons). Escape on the results screen also returns there. A campaign song's results carry its verdict and other buttons (Failing a song → The results).
- **Countdown:** it counts in to the first note, or to the chart's start marker (`TrackData::m_startTime`, set in the Track Editor) when that comes first (`m_countInMs`).

### Crowd meter

> Built and unit-tested on 2026-11-27 (DRU-97) and wired into play the same day (DRU-98; Failing a song, below). The tuning below was picked by replaying player models over charts, not by playing: nobody has played a song against it.

`CrowdMeter` (`Game/Source/CoreGame/CrowdMeter.h`) is what fails a campaign song mid-song. It is a value from 0 to 1 that starts at the tuning's `Start`. Hits raise it and misses lower it; at 0 the song is failed (`Failed()`, `FailedAtMs()`), and it stays failed. It uses nothing but the standard library. The caller gives it every chart note's time once (`Begin( tuning, note times in ms, relaxed )`) and then each note's judgement as it is made (`Judge( note time, Perfect / Great / Good / Miss )`). Nothing in it reads a clock or a frame time, so it gives the same answer at any frame rate.

**It counts seconds of music, not notes.** The chart is cut into moments: notes within 20 ms of a moment's first note are one moment (a chord, a flam; `kChordMs`). A moment stands for the music since the moment before it, at most one second (`kMaxSpanMs`), and its notes share that equally. The tuning's four amounts are per second of music: a second played all Perfect raises the meter by `Perfect`, and a second with every note missed lowers it by `Miss`. So:

- A fast fill and a slow groove drain at the same rate for the same share of notes missed, when the misses are spread evenly.
- The note that ends a gap carries the gap. Missing the first note after each pause costs more than its share of the notes, and dropping notes out of a quick run costs less: in a bar of notes at 0, 800, 850, 900 and 950 ms, hitting only the one at 800 holds the meter near full even on set 13, and missing only that one fails set 1.
- A missed chord costs what one note on that beat would, and a chord half hit is half of each. A missed double-kick run costs the time it lasted.
- A rest costs nothing. The first note after a rest of a second or more counts as one second.

**Order.** A moment is settled once all its notes are judged, and moments settle in chart order, whatever order the judgements arrive in (a hit on a later note often arrives before an earlier note's miss is known). A moment's result comes from how many of its notes got each judgement, so the order within a chord doesn't matter either. The value trails the song by at most the miss window and a chord's width (90 ms + 20 ms), as long as every chart note is judged exactly once: a judgement finds the nearest note within 1 ms that has none yet (`kMatchMs`), and is refused when there is none. The meter waits at a note nobody judges (`WaitingAtMs()` is that moment's first note). `SkipTo( time )` gives up on the unjudged notes before a time, for a seek: the time to pass is that of the earliest note the highway still holds open (the judge time less the miss window), since a note skipped before its miss arrives is never counted, and a note left unskipped that nobody will judge holds the meter still.

**Grace.** A missed note in the first `GraceSeconds` after the song's first note costs nothing (`GraceEndMs()`); hits there still raise the meter.

**Extra hits** (a pad struck with no note in reach) are not reported to it, as they score nothing on the highway.

**Relaxed.** `GameSettings::CrowdMeterMode` (`CrowdMeterMode` in `Settings.json`): 0 standard, 1 relaxed. Relaxed halves what a miss costs in every set (`CrowdMeter::kRelaxedDrain`). It is the **Crowd Meter** row of the settings panel's Game tab (Standard / Relaxed; `Docs/UI-and-Menus.md`), read when a song is set up, so a change applies from the next song.

**Tuning** is per story set: the `Meter` block of a set in `Design/Story-Mode-Setlists.json`, copied to `Assets/Progression/Story.json` by `Tools/Story/make_story.py` (which refuses a block that isn't an object, a key it doesn't know and a value that isn't a number) and read into `ProgressionStorySet::Meter` (`CrowdMeterTuning`). A key left out keeps its default, a value out of range is clamped (`CrowdMeterTuning::Clamp`), and a set with no block (the proposed sets) gets the defaults.

| Key | Default | Range | Meaning |
|-----|---------|-------|---------|
| `Start` | 0.5 | 0.05 to 1 | The value a song starts at |
| `Danger` | 0.25 | 0 to 1 | At or under this, `InDanger()` |
| `Perfect` | 0.09 | 0 to 1 | Gained per second of music played Perfect |
| `Great` | 0.072 | 0 to 1 | The same, played Great |
| `Good` | 0.054 | 0 to 1 | The same, played Good |
| `Miss` | 0.07 | 0 to 1 | Lost per second of music with every note missed |
| `GraceSeconds` | 9 | 0 to 600 | The grace after the first note |

Two numbers follow from a tuning. `DrainSeconds()` is how long a full meter lasts with every note missed (1 / `Miss`; a song starts with half of that). `BreakEven()` is the share of notes to hit, as Greats, for the meter to hold level (`Miss` / (`Great` + `Miss`)). The thirteen sets, all with `Start` 0.5 and `Danger` 0.25:

| Set | Pass mark | `Perfect` | `Great` | `Good` | `Miss` | Grace | Full meter empties in | Holds level at |
|-----|-----------|-----------|---------|--------|--------|-------|-----------------------|----------------|
| 1 | 60% | 0.100 | 0.080 | 0.060 | 0.050 | 15 s | 20 s | 38% hit |
| 2 | 60% | 0.100 | 0.080 | 0.060 | 0.053 | 15 s | 19 s | 40% |
| 3 | 65% | 0.100 | 0.080 | 0.060 | 0.056 | 12 s | 18 s | 41% |
| 4 | 65% | 0.095 | 0.076 | 0.057 | 0.059 | 12 s | 17 s | 44% |
| 5 | 65% | 0.095 | 0.076 | 0.057 | 0.062 | 10 s | 16 s | 45% |
| 6 | 70% | 0.090 | 0.072 | 0.054 | 0.067 | 10 s | 15 s | 48% |
| 7 | 70% | 0.090 | 0.072 | 0.054 | 0.071 | 9 s | 14 s | 50% |
| 8 | 72% | 0.085 | 0.068 | 0.051 | 0.077 | 8 s | 13 s | 53% |
| 9 | 72% | 0.080 | 0.064 | 0.048 | 0.083 | 8 s | 12 s | 56% |
| 10 | 75% | 0.080 | 0.064 | 0.048 | 0.091 | 7 s | 11 s | 59% |
| 11 | 78% | 0.075 | 0.060 | 0.045 | 0.095 | 7 s | 10.5 s | 61% |
| 12 | 80% | 0.070 | 0.056 | 0.042 | 0.100 | 6 s | 10 s | 64% |
| 13 | 85% | 0.065 | 0.052 | 0.039 | 0.111 | 5 s | 9 s | 68% |

Relaxed doubles the "empties in" column and lowers "holds level" to 24% on set 1 and 52% on set 13. The two percentages in a row are different measures: the pass mark is accuracy (a Great counts 0.75 and a Good 0.5), "holds level" a share of notes hit. A player holding the meter level on set 1 with Greats has an accuracy of 29%. A test holds the ramp: no set is more forgiving than the one before it, and each set's "holds level" number is at least 15 under its pass mark's (`ProgressionTests.cpp`).

The numbers were checked by replaying seeded players over the 44 story songs that had real charts in the library on 2026-11-27 (the stand-ins left out), each set's songs on its own tuning, the players' hits a quarter Perfect, half Great and a quarter Good. The replay script was a throwaway and is not in the repo, and the charts are not in git, so these figures can't be reproduced from a clone:

- A player missing notes evenly and hitting as many notes in a hundred as the pass mark's number (60 on set 1, 85 on set 13; with that mix of hits their accuracy is three quarters of it, under the pass mark) never failed and never dropped under 0.31.
- The same share of notes hit, but lost in spells (8% hit while lost, 92% otherwise, the spells 4 s long on average and some several times that): 9% of runs failed on set 1, 18% on set 2, 49% on set 9, 63% on set 10 and 56% on set 13. Ten points more notes hit (five on set 13): 2%, 11%, 25%, 24% and 14%. What fails those runs is a spell long enough to empty the meter by itself.
- Hitting 20% failed every time on every set. Hitting 40% failed 4% of runs on set 1 and every run from set 7 on.
- A player at 90% with a rough patch (1 note in 10 hit) every 45 s survived patches of 16 s on sets 1 and 2, 12 s up to set 9 (5% failed there), and 4 s on set 13 (7% failed at 8 s).
- Stopping dead from a full meter failed after 20 to 26 s on set 1 and 9 s on set 13; longer where the chart rests.
- A beginner who plays everything but the kick, and that well, failed one of the six charts of sets 1 and 2 (bad guy, which has long passages of kick alone).

### Failing a song

> Wired in on 2026-11-27 (DRU-98). Checked headless on the Debug build (lavapipe, FMOD's silent output, recorded autoplay, a scratch profile): see Checked headless at the end of this section. Nobody has played it: the wind-down has not been heard, and how the meter feels under real hands, and whether the tuning is fair, is unknown.

A campaign song is beaten by a run that survives the crowd meter and reaches its set's pass accuracy (`GigSession::SongBeaten`, `Docs/Hideout-and-Progression.md` → Beating a song). The highway runs the meter, shows it, ends the song when it empties and says how the run went.

**Where the meter runs.** `NoteHighwayCore::HasCrowdMeter()` is the one question, answered by `CrowdMeter::RunsIn( CrowdMeterRun )`: a gig session is playing a story set's song (`GigSession::StorySet()`, and the track is the session's current one), and the run is one `RecordResult` would keep (`RunIsRecorded()`). So there is no meter, and no meter widget, in free play, a side gig, a practice lesson, song practice (`HasNoStakes`), the calibration, a run with no-fail, or one that has skipped ahead. Autoplay runs are recorded (since 2026-11-29; `--record-autoplay` is gone and does nothing), so they have a meter: that is how it is checked headless.

No-fail counts from the first note it could have touched and for the rest of the run (`m_usedNoFail`): switching it off before the end no longer makes the run a recorded one, and the meter doesn't come back. A skip ahead already worked that way, and in a campaign song so does any use of the debug scrubber or `--seek` (`ScrubTo`), backward too: going back would play judged notes again and count them twice (`m_skippedAhead`).

**Feeding it.** `SetupTrack` calls `BeginCrowdMeter`: `CrowdMeter::Begin` with the set's tuning (`ProgressionStorySet::Meter`), the time of every note `BuildNotes` kept, and the Relaxed setting. Every song starts its own meter at the tuning's `Start`, a continuous show's next song too: each song is beaten on its own, so none inherits the last one's crowd. `FeedCrowdMeter` then passes each chart note's judgement once, with the note's own time, from the three places a note is judged: a hit and a strict wrong technique in `JudgeHit`, a passed note in `JudgeMisses`. Extra hits, a resume's grey notes and the calibration never reach it. After a seek back the notes played again are refused by the meter (it has them already), so replaying a passage can't refill it; `SeekTo` also calls `SkipTo` with the earliest note still open, which matters only if a skipped-ahead run ever keeps its meter.

`CheckCrowdMeter` runs once a frame after `JudgeMisses`. The meter can't be waiting on a moment further behind the judge than the miss window and a chord's width, since `JudgeMisses` has just judged everything older; if it is (`WaitingAtMs`), a note was never reported: a debug build asserts, and the meter is told to skip it rather than stand still for the rest of the song. Then, if the meter has emptied, `FailSong`.

**The fail** (`FailSong`, `UpdateFailed`, `SongState::Failed`):

1. The run is recorded at once, as failed (below), so leaving during the wind-down changes nothing.
2. Nothing is judged any more: `Update` goes straight to `UpdateFailed`, which throws hits away. A seek is refused, and the pause menu still works (Restart starts the song again).
3. The venue takes it as the worst of misses: `VenueShow::SetPerformance( 0 )` and `OnMiss()` (the crowd and the lights drop). There is no fail-specific reaction in the venue.
4. The music winds down over `kFailWindDownSeconds` (1.8 s): `AudioPack::SetPlaybackSpeed( speed, false )` every frame, from 1 to `kFailEndSpeed` (0.25), fastest at first, with the pitch left to follow so it sags like a tape stopping, and `AudioPack::FadeOut` from `kFailFadeAfterSeconds` (0.5 s) in. The song clock advances by frame time times that speed, so the highway and the venue slow with it. The HUD says FAILED over the highway (`song_failed`).
5. The stems stop (the speed is put back to 1 on the pack; the next song has a new pack anyway) and the state becomes `Finished`: the results.

**What a failed run records.** It is a play: `PlayerProfile::RecordSong` counts it, and it may raise the song's best accuracy, but not its best score or combo (it is recorded with a score and combo of 0), it is never announced as a new best and can't be a full combo (its unplayed notes are counted as missed). Its accuracy is over the **whole chart**, every note it never reached counting as missed (`GigSession::ChartAccuracy`), so a run that died a third of the way in can't post the accuracy of that third into the song's record or the set's `Banked`. `GigSession::RecordSong` gets `GigSongRun{ accuracy, MeterFailed = true }`: the song is not beaten, whatever the accuracy.

**The results.** For a recorded run of a campaign song the results carry a verdict (`GigSession::Verdict`, the `verdict` model values below):

| Verdict | When | Says |
|---------|------|------|
| BEATEN | Survived, at or over the pass accuracy | The accuracy against the mark; *Next up: <song>* when the run opened the next song; the set's line when it was the last; what it unlocked (`result_unlocks`) |
| NOT ENOUGH | Finished the song under the mark | The accuracy against the mark |
| FAILED | The meter emptied | How far through the song the crowd walked out, and what beating it takes |

NEXT SONG shows only when the player may go on (`GigSession::CanGoOn`). An unbeaten run offers RETRY, PRACTISE IT and BACK TO THE HIDEOUT, and opens with PRACTISE IT focused, so one accept takes it. PRACTISE IT (`InGameMenuController::PractiseSong`) ends the gig and plays the same song as song practice, opening on the practice panel with the section the run went wrong in already picked as the loop (Song practice → The practice panel); leaving it goes back to the hideout. A run that isn't recorded has no verdict.

**One sitting.** In a `OneSitting` set a fail (or a finish under the mark) ends the sitting (`GigSession::SittingOver`); the results say so. There the pause menu's RESTART and the results' RETRY both read START THE RUN AGAIN and do that (`GigSession::RetryStartsOver`, `StartOver`): the set begins again at its first song with nothing of the run in hand counted, so a song can't be restarted until it goes well. A debug session with the locks off (`--story-song`, the debug menu's song buttons) keeps the plain retry of one song.

**The meter's strip** (`BuildCrowdMeter`, `UpdateCrowdMeter`): the streak strip's twin on the right rail. A dark housing and ten lights float beside the deck from the strike line 4.8 units up the highway (`HighwayBox` parts on the highway layer, children of `TrackMover`, built with the highway and deleted with it). The lights fill from the strike line with the meter's value, eased over 0.18 s so a change reads as movement; the top light is lit in eighths, so the edge moves smoothly. A bright bar across the strip marks the danger line. Four looks: green in play; pale while the grace lasts (`CrowdMeter::InGrace` at the judge time: the meter is there and can't drain); red and beating at 2.2 Hz in danger; every light dim red once the song has failed. Danger has hysteresis (`CrowdMeter::ShowsDanger`): on at or under the tuning's `Danger`, off again only 0.06 above it. Each light remembers its look and is tinted again only when that changes. Being highway parts, the strip fades with the highway through its rests over a venue and goes with `--hide-highway`. In a run without a meter its parts are inactive. Unlike the streak strip it never fades from idleness, and it has no label.

**Model values** (`in_game`; set every frame, present from load): `song_failed` (1 during the wind-down); for the results `verdict` (0 none, 1 beaten, 2 not enough, 3 failed), `verdict_text`, `verdict_detail`, `verdict_note`, `can_practise`, `retry_label`, `restart_label`, and `gig_next` (now `CanGoOn`). The `practise` event is the results' PRACTISE IT.

**Checked headless** (2026-11-27; Royals, the first song of `s01-basement`, on a scratch profile; `--gig s01-basement --record-autoplay --highway-log --no-venue`; `--record-autoplay` was needed then and is gone now that autoplay runs are always recorded):

- `--highway-autoplay 400` (every note missed): the meter held at 0.5 through the 15 s grace, drained 0.05 a second, showed danger from 0.25 and emptied at 27.75 s. FAILED, the song recorded as one play at 0.0%, `Banked` 0, not beaten; the next launch of the set played the same song.
- `--highway-autoplay` (every note Perfect): BEATEN, *Next up: bad guy*, and the next launch played the second song.
- `--highway-autoplay --highway-autoplay-miss 50` (half the notes never hit): the meter never emptied and the run finished under the mark: NOT ENOUGH.
- A library song (`--play-track 0 --record-autoplay --highway-autoplay 400`, a recorded run with every note missed; today `--play-track 0 --highway-autoplay 400`): no meter, no fail, 313 notes missed by 169 s and still playing.

### A continuous show

A story set with `Continuous` (`Docs/Hideout-and-Progression.md` → Story mode) plays as one show. When the current song's last note is past the Good window, `StartShowTail` records it (`RecordResult`: the profile, the gig's tally and the story bank) and opens the next song's `AudioPack` (`m_nextPack`) while this song's tail plays on. When the tail ends (the audio stops) and the song's outro is over (`ProgressionStorySong::OutroSeconds` after the last note; the song clock runs on frame time alone once the recording has ended, since FMOD's position is back at the start by then), or after `kShowMaxTailMs` past the last note (the tail then fades over `kShowTailFadeSeconds`, `m_fadingPack`), `HandOff` calls `GigSession::Advance` and `SetupTrack( ..., inContinue = true )`: the same scene, the next chart, the venue rebuilt at the next song's venue and story stage, the opened pack, and only as much silence as the first note needs to be read (`kShowReadMs` before it), with no countdown or title card (`m_continued`). The score, streak and hit counts run on across the show (the HUD and the final results show the show's totals); each song's own result (`SongAccuracy`, its score and best streak) comes from the counts as it started (`m_songStart`, `m_songMaxCombo`). The last song finishes as usual, with the set's verdict.

The results screen measures the full-show streak against the total notes in the run. Each individual chart record can only count consecutive hits from that chart, even if the live multiplier carried over.

**An authored tail.** A song with `NotesUntil` keeps playing to the end of the recording without the usual tail cap. This preserves Contact's fall before the [campaign finale](Campaign-Finale.md).

**A song that isn't beaten stops the show.** A song the crowd meter fails goes to its results from the wind-down (Failing a song), with nothing opened for a hand-off. A song that is played to its last note and recorded under the pass mark stops there too: `StartShowTail` records it, finds nothing to hand to (`GigSession::NextTrack` is -1 once a recorded run has left the song unbeaten), fades the recording over `kShowTailFadeSeconds` and opens the results, instead of playing the tail out. A run that isn't recorded (no-fail, a skip ahead) hands off as before; an autoplay run is recorded, so it hands off only when it beats the song (PERFECT does).

**The highway falls in** (`PlanWreck`, `UpdateWreck`, `CoreGame/HighwayWreck.h`). A story song can take the HUD apart as it stops mattering, with the story flags `hud_decays` and `meter_taken` (`Docs/Venue-Authoring.md` → The highway comes apart). With `hud_decays` in the song, `BuildHighway` builds the surface per column and the rails and dividers in lengths: 4 units long up to 40 ahead of the strike bar, one piece for the fogged far end and one behind the bar. `PlanWreck` runs once the venue is built and the crowd meter armed, and again if the highway speed changes. It works out when each piece lets go:
- A column's length goes `kAfterPass` (0.12 s) after the column's last note has passed its near end, so a lane crumbles behind its last note.
- Its pad and the length behind the bar go `kAfterLast` (0.22 s) after that note, past the Good window.
- A column with nothing left when the flag lands goes from 0.6 s after it, 0.55 s apart, cymbals first, crumbling from its far end over 0.5 s.
- A rail goes with its column, and a divider once both its columns have gone.
- The strike bar (`Example.lvl`'s, put back by `ShutdownTrack`) goes after the last kick and every pad.
- The streak strip and the score's readout go 0.3 s after `hud_decays`, and the crowd meter's strip 0.3 s after `meter_taken`.
- Beat lines after `hud_decays` are never spawned.

`UpdateWreck` poses every piece from the visual clock, so a pause holds it and a seek puts it back. A piece strains and shakes for 0.45 s, lets go with a kick off the deck, swirls in and speeds up over 1.7 to 2.6 s, spinning, drawn out toward its target by `StandardMaterial::SetStretch` and heating toward the disk's orange. Its target is where the venue's camera has the hole (`VenueShow::PullOnScreen`: the `VenueLens` marker, or `LensHole::Toward` once traced), carried over to the highway camera's own view 110 units out, so its fog takes the piece on the way. The score's readout does the same in RmlUi (`hud_taking`, `score_transform`), and no callout shows after it. While pieces are on their way the highway stays up through its rest fade. After `meter_taken` the crowd meter can't fail the song (`MeterTaken`, `CheckCrowdMeter`). The strip's pieces only show in a run that still has a meter. `--highway-log` prints the plan.

**Highway rests.** Over a venue the highway is only up while there are drums to play, in every song (`UpdateHighwayRests`; a practice lesson, song practice and the calibration keep it up). It starts hidden and fades in to be whole `kRestReturnMs` before the first note, fades out `kRestLeaveMs` after the last one, and fades out through a rest of at least `kRestMinMs` (last note to next) and back in by `kRestReturnMs` before the next note. A show's next song finds it as the last one left it. `VenueShow::SetHighwayShown` draws the overlay's fade distances in toward the strike bar and fades the last of it as a whole (`Camera::OverlayOpacity`), so nothing of it is left on screen at 0. The highway also always fades out toward the top of the screen (`kHighwayTopFade`, `Camera::OverlayTopFade`), so its far end never runs into the top edge.

`--show-skip <seconds>` jumps each song of a continuous show to that long before its last note, a few seconds after it starts, to check every hand-off in one headless run (the songs aren't recorded: a skip ahead).

### Pause

The pause menu fires `InGamePauseCurrentTrack` / `InGameResumeCurrentTrack`; the core stops its clock and pauses the stems. While paused (and when idle or finished) the MIDI queue is still drained, so nothing stale is judged on resume.

**Resume gives a run-up** (`NoteHighwayCore::ResumeWithRunUp`). The song is pulled back `kResumeRewindMs` (2 s) and the stems fade in over `kResumeFadeSeconds` (1.5 s; `AudioPack::Seek` takes the fade length). Notes judged before the pause stay judged: they come back as grey gems (`NoteState::Passed`, `GreyOut`) where the run-up passes them again, score nothing and can't be hit twice. Notes that hadn't been judged yet are live as usual. The drum stems are audible for the run-up even if a miss had muted them. During the lead-in (nothing has played) resume just carries on.

`InGameMenuController` also pauses the song when the MIDI device is unplugged mid-song (`MidiDevice::IsUnplugged`, `Docs/MIDI-and-Pads.md`); the pause menu says so, and says when it is back.

### Song practice

A song from the library played slowed down, looping the sections the player picks, with no stakes and no record. It is the song itself on the ordinary highway; the lesson system (`Docs/Practice.md`) is a different thing and shares no code with it. This is the one place for which songs can be practised from where:

| Way in | Songs | Through | Leaving goes to |
|--------|-------|---------|-----------------|
| PRACTISE in the library's details (`Docs/UI-and-Menus.md` → Song library) | `TrackRadioUtils::CanPractise`: any song the library can start (`CanLaunch`), and the campaign's next song before it is beaten (`Progression::CampaignNextUp`) | `TrackRadioUtils::LaunchPractice` | The library |
| PRACTISE on the gig board's song lines (`Docs/Hideout-and-Progression.md` → The gig board) | The same rule, for a line with a chart | `LaunchPractice`, `ReturnToHideout` | The hideout |
| PRACTISE IT on the hideout's records station (`Docs/Hideout-and-Progression.md` → The records station) | An owned record, which is always a song the library can start | `LaunchPractice`, `ReturnToHideout` | The hideout |
| PRACTISE IT on the results (Failing a song) | The song just played, after any recorded run of a story song that didn't beat it (NOT ENOUGH or FAILED), whichever song of the set it was | `InGameMenuController::PractiseSong`: ends the gig, makes the request and loads the song itself, without `CanPractise` | The hideout |
| `--play-track` with `--practice-speed` / `--practice-sections` (Diagnostics) | Any track | The request alone | The library |

`LaunchPractice` refuses a song `CanPractise` doesn't allow, and any song while a gig is in progress. Every menu way in sets `Setup`, so the practice panel (below) opens before the first pass; the command line does so only with `--practice-setup`. So a campaign song that isn't beaten can be practised from the library only while it is next up, but from the results after any run of it (a one-sitting set's later songs too). Practice never records, so it opens and beats nothing.

**Starting one.** `PracticeSession::Request( PracticeRequest )` before the track is launched the usual way (`LaunchPlayTrackEvent`); `SetupTrack` finds the request for its track index and calls `BeginPractice`. From the command line, `--play-track <index>` with `--practice-speed` and/or `--practice-sections` makes the request (Diagnostics, below).

| `PracticeRequest` | Meaning |
|-------------------|---------|
| `TrackIndex` | The library index it is for |
| `SpeedPercent` | 50 to 100 in steps of 5 (`PracticeSession::SnapSpeed`) |
| `FirstSection`, `LastSection` | The loop: indices into the song's sections, both included. -1: no loop, the whole song plays once |
| `KeepPitch` | True (default): slowed audio is pitch-corrected (`Docs/Audio.md` → Playback speed). False: slow means lower |
| `Passes` | End the run after this many passes of the loop; 0 loops until the player leaves |

The request stays until `PracticeSession::ClearRequest()`, so Restart and Retry (which launch the same index again) practise again. Four things keep a stale one from turning a real play into practice: every way out of the song clears it (`InGameMenuController`: the pause menu's Exit, the results' Continue, Escape on the results, leaving a gig); any other track starting clears it; a gig's song never takes it (`SetupTrack` ignores and clears the request while `GigSession::IsActive()`); and it is tied to the track's path the first time it is taken, so a library reload that moves the index drops it (`PracticeSession::RequestFor`). A new way out of the gameplay scene has to clear it too.

**Sections** (`PracticeSession::BuildSections`). The chart's own sections (`VenueData::m_sections`, each to the next one's start; notes before the first get a "Start" section) when at least two of them have notes. Otherwise even chunks of 8 bars from the beat lines, from the first note's bar ("Bars 3-10"; a grid that stops early carries on at its last bar's length, and a last chunk of a bar or two joins the one before); with no beat lines either, chunks of 20 s ("0:20 - 0:40"). The last one ends a second after the last note. `SongPractice().Sections()` lists them with their note counts; `--highway-log` prints them.

**A pass.** With a loop set, the song jumps straight to the loop's count-in once the stems have loaded, and back there every time the judge reaches the loop's end (`PracticeSession::ShouldWrap`: the end of the last section, and the loop's last note out of reach):

1. `EndPracticePass` closes the pass into the session's history (`PracticePass`: its counts, speed and loop).
2. `StartPracticePass` zeroes the score, streak, counts and average timing (`ResetPassScore`) and seeks to `RestartMs()`: the loop's start minus the count-in. The count-in is a run-up of the song itself, starting on a bar line (failing that a beat) 2.25 to 4.5 s of the player's time before the loop, or 3 s where there is no beat grid (`PracticeSession::CountInMs`). For a loop at the top of the song that is before 0: the stems are stopped and started again at once, held by the group's pause, and the lead-in lets them go at 0 (`m_stemsHeld`), so every stream has the run-up to get back to its start.
3. `RearmNotes` arms the loop's notes again (hit ones come back, late and missed ones are fresh) and leaves every note outside the loop as a grey gem that can't be hit and counts for nothing.

The HUD's 3-2-1 counts in to the loop's first note on every pass; the title card shows only while the song loads. A seek holds the song clock until every stem is in place (`AudioPack::Seek`), so the highway stands at the count-in for a moment before it runs.

A loop that runs to the end of the song wraps when the recording stops, if that comes before the loop's own end (the last section ends a second after the last note, and some recordings stop sooner): the stems are started afresh for the seek back. A loop that starts past the end of the recording comes off.

The debug scrubber and `--seek` (`ScrubTo`) drop the pass in hand; a jump out of the loop starts the loop over instead.

With no loop the song plays through once and its end is the one pass.

**Speed.** `AudioPack::SetPlaybackSpeed( speed, keepPitch )` slows the stems, and the song clock advances by frame time times the speed, so the highway scrolls slower with the notes spaced as ever. Hit windows stay as wide as at full speed for the player (next section).

**No stakes.** `NoteHighwayCore::HasNoStakes()` is true for a song practice run and for nothing else (a lesson records, and so does autoplay; the calibration, no-fail and a skipped-ahead run go unrecorded for their own reasons, `NoteHighwayCore::RunIsRecorded`). It is the one question asked by everything that would make a run count:

- `RecordResult` returns before touching `PlayerProfile`, `GigSession` or `Progression`; the results say *Practice: nothing is recorded* and give the best pass.
- A continuous show's tail and hand-off are skipped, and the HUD's gig block is off.
- A miss costs the streak and nothing else: the drum stems play on (they are what is being learned) and the venue's crowd doesn't react.

**While it runs** (public on `NoteHighwayCore`; no effect outside a practice run; each also updates the pending request so a Retry keeps it):

| Call | Effect |
|------|--------|
| `SetPracticeSpeed( percent )` | The stems and the clock change at once. With a loop, the pass in hand is dropped and a new one starts from the count-in. With no loop the song carries on; going to or from 100% switches the pitch shifter and its 43 ms in or out, so the highway steps by that much |
| `SetPracticeLoop( first, last )` | A new loop: the pass in hand is dropped and a new one starts. -1 takes the loop off: the song plays on from where it is |
| `SetPracticeKeepPitch( bool )` | Switches the pitch correction (and its 43 ms: the highway steps by that much) |
| `SongPractice()` | The `PracticeSession`: `Sections()`, the loop, `SpeedPercent()`, `CurrentPass()`, `History()`, `BestAccuracy()`, `LastAccuracy()`, `LastChange()` |

**The practice panel** (`InGameMenuController`, `#practice-panel` in `InGameMenu.rml`; `Docs/UI-and-Menus.md` → Song practice panel) sets the speed, the loop and the pitch: before the first pass when the request has `Setup` (the song waits, paused), and from the pause menu's SPEED AND LOOP. What it picks reaches the run in one call as the song resumes, `ApplyPracticeSettings( speed, first, last, keepPitch, restartPass )`, which starts at most one new pass (setting the three one by one would start one each); it runs after the resume's own run-up is set, so the new pass's jump to its count-in is the one that counts. `PracticeRequest` carries three fields for the UI: `Setup` (open the panel first; the panel clears it on START, so Retry and Restart go straight in), `ReturnToHideout` (the way out loads the hideout, not the library) and `Reason` (the line the panel shows over a preselected loop).

**The section to practise after a fail** (`PracticeSession::FocusSection`, `NoteHighwayCore::PracticeFocusOfRun`). A run with a crowd meter keeps every chart note's time and grade as the meter is fed (`m_runGrades`, from `FeedCrowdMeter`). When the results first offer PRACTISE IT, `FindPracticeFocus` builds the song's practice sections as `BeginPractice` would (`SongSections`, so the index means the same section in the practice run) and picks: the section holding the time the meter emptied (`CrowdMeter::FailedAtMs`), else, for a run finished under the mark, the section with the worst accuracy among those with at least `kFocusMinNotes` (8) judged notes (any judged note if none has that many; ties go to the earlier). The results say which under PRACTISE IT (`practise_focus`: "Chorus 1 is where the crowd walked out.", "Verse 2 was your weakest part (41.2%)."), and the panel shows the same line and marks the section.

**HUD values** (`in_game` model; set every frame, present from load): `song_practice` (0/1), `song_practice_speed` (percent), `song_practice_loop` ("Verse 1 to Chorus 1"; empty with no loop), `song_practice_pass` (1 for the first), `song_practice_count_in` (1 during the run-up), `song_practice_last` and `song_practice_best` ("87.5%"; empty before the first pass ends), `song_practice_change` (the last pass against the one before, "+12.5"), `song_practice_history` (the last eight passes, oldest first; "--" for a pass with no notes), `song_practice_pitch` ("Slowed audio plays lower" when the speed is under 100% and the pitch isn't corrected, else empty). The score, combo, accuracy and hit counts on the HUD are the pass in hand's, and `total_notes` is the loop's note count. `#hud-practice` (top left) shows the speed, the loop, the pass, the last and best pass and the change, the count-in and the pitch note; the results of a practice run show `song_practice_history` and a SPEED AND LOOP button (`practice_setup_again`: the same song again, opening on the panel).

**Checked headless** (2026-11-27; Debug build, lavapipe, FMOD's silent output, autoplay; nobody has played or heard it): Dammit at 70% over two sections played three passes of 311 Perfects, the same score as at 100%, and with `--record-autoplay` (then needed to record autoplay; gone since 2026-11-29, when autoplay runs became recorded) left the profile file byte for byte as it was, where the same song played without practice recorded. Autoplay 35 ms late at 70% scored every note Great, and 50 ms early at 50% with the pitch left to follow. A loop at the top of a song, loops to the end of two songs whose recordings stop within a second of the last note, a pause and resume inside a pass, and a loop with the venue up all repeated cleanly. The jump back took 18 to 20 ms on that build and the frame after it was no longer than the pass's average.

### Song time and the player's time

At a practice speed the song runs slower than the player's clock, so every quantity is one or the other (`SpeedPercent()`, `SongMs()`, `PlayerMs()` in `NoteHighwayCore`; the conversions are `PracticeSession::RealToSongMs` / `SongToRealMs`, which leave a value untouched at 100%):

| Song time (ms into the recording) | The player's time (real ms) |
|-----------------------------------|-----------------------------|
| `m_songTimeMs`, judge time, visual time | Frame time (the clock advances by frame time x speed) |
| Note and beat-line times, `Hit::TimeMs` | The hit windows: 30 / 60 / 90 ms either side at any speed |
| FMOD's position (`AudioPack::GetPositionMs`) | `AudioLatency`, `VideoLatency`, and the pitch shifter's delay (`AudioPack::OutputDelayMs`) |
| The practice loop, its count-in's place, sections | A MIDI hit's age when it is read (up to 250 ms) |
| Where notes sit on the highway (`time x NoteSpeed`) | The count-in's length, the countdown, the lead-in, a resume's run-up |
| The clock's steering toward FMOD (the gap, the 120 ms snap) | Autoplay's offset and SLOPPY's jitter; the offsets the HUD and the results show |

So: judge time = clock - (`AudioLatency` + shifter delay) x speed, and visual time = judge time + `VideoLatency` x speed. A hit's offset from its note is `( hit - note ) / speed` (`PracticeSession::RealOffsetMs`) and the windows are held against that; a note counts as missed once the judge is `90 x speed` ms of song past it. At 70%, a hit 28 ms of song late is 40 ms late for the player: a Great.

### Diagnostics

- `--play-track <index>`: start a track when `Example.lvl` is opened directly. The index is the library's scan order.
- `--practice <lesson index> [--practice-bpm <bpm>]`: start a practice lesson the same way (`Docs/Practice.md`).
- `--practice-speed <percent>` and `--practice-sections <first>[-<last>]` (with `--play-track`): play the track as song practice, at that speed (50 to 100; 100 if left out), looping those sections (indices from 0 into the list `--highway-log` prints; no loop if left out). `--practice-passes <n>` ends the run after n passes of the loop (the results screen, as at a song's end). `--practice-raw-pitch` leaves the pitch to follow the speed. `--practice-setup` opens the practice panel before the first pass, as the menus do. With `--highway-log`: the sections, each pass's start (and how long the jump back took), the frame times of the six frames after it, and each pass's result with its frame count, mean and longest frame.
- `--pause-at <seconds>`: pause there for a second and resume, to check the run-up without a hand on the keyboard.
- `--highway-log`: the lane layout, the track, a line a second comparing the clock with FMOD's position and the judged/missed counts, drum mute changes, and the final result.
- `--highway-autoplay [offset ms]`: hits every note at that offset, with its pad and stroke (the debug panel's Autoplay, started on PERFECT). Add `--highway-autoplay-sloppy` to start it on SLOPPY, and `--highway-autoplay-plain` to hit as a kit with plain strokes and one hi-hat note would (exercises technique judging). `--highway-autoplay-miss <percent>` leaves that share of the notes unhit, the same ones every run (40 on the first set survives the crowd meter and lands under the pass mark). With `--frames N --screenshot` under `Engine/Tools/Headless.sh` this checks judging, the HUD and the results without a kit.
- The crowd meter with `--highway-log`: its tuning as the song is set up, its value once a second (with DANGER, the grace, and the note it is waiting on), the fail, and the verdict with the accuracy recorded. A campaign song played with no input and no autoplay (an unattended capture of `--gig <set>`) now fails once its grace is over, about 25 s in on the first set. `--no-fail` or a `--seek` keeps it playing, unrecorded; `--highway-autoplay` keeps it playing and is recorded (it beats the song), so give it a scratch `--profile`.

### Appendix: the vocals experiment

`VocalsTestCore` (+ `VocalsTestComponent`, `Assets/Vocals.lvl`) attaches an FMOD FFT DSP to a test vocal stem, finds the dominant frequency bin each update, converts it to a MIDI note number (`12 * log2(f/440) + 69`), and writes the result to the `vocals` view model, which `Assets/UI/Vocals.rml` shows as a meter. It is a spike, not a feature.

### Debug panel

**F8** during a song shows a panel over the bottom of the highway (`Assets/UI/InGameMenu.rml`, `#debug-panel`; `InGameMenuController` owns the `debug`, `debug_nofail`, `debug_autoplay` (+ `debug_autoplay_label`) `debug_plain` and `debug_highway_hidden` model keys, `NoteHighwayCore` fills `song_progress` and `song_clock`):

- **Metronome.** With the Metronome setting on (or `--metronome`), a click stem written from the beat lines plays with the song (`UpdateMetronome`; `Docs/Audio.md` → Metronome).
- **Calibration.** `--calibrate` (or Settings > Sound & Timing) plays the delay calibration's chart: hits are measured against the beat instead of judged, with the latency settings left out (`CalibrationHits`; `Docs/Latency-and-Responsiveness.md` → Calibration).
- **Highway.** Hides the highway (board, notes, pads) at once to watch the venue, and brings it back; the song still plays and scores, and the HUD stays (`UpdateHighwayRests`). `--hide-highway` starts it hidden.
- **No fail.** Misses still count in the results, but don't break the combo, mute the drum stems or deflate the crowd and lights (`ApplyJudgement`). A run it has touched has no crowd meter and isn't recorded, even if it is switched off again before the end (Failing a song). `--no-fail` starts it on.
- **Autoplay** (OFF / PERFECT / SLOPPY, `NoteHighwayCore::GatherHits`). PERFECT hits every note on time with its chart pad and stroke. SLOPPY plays like a person: each note early or late by up to 75 ms (a triangle around on time: about 64% perfect, 32% great, 4% good) and about one note in twenty-five never hit. The jitter comes from a hash of the note's time and lane, so a run, a retry or a seek plays the same way. Hits go through the normal judging, so scoring, combo, drum muting, the crowd and the lights all react. The HUD shows `AUTOPLAY <mode>` and the results say *Autoplayed*, so a demo score isn't mistaken for a real one. Its runs are recorded like any other (autoplay is a development tool: bests, the record collection, beating a story song and its crowd meter all apply), so a capture that uses it should name a scratch `--profile`.
- **Empty the meter.** In a run with a crowd meter (a story song, recorded), the meter empties at once and the song fails as if the crowd had walked out there (`CrowdMeter::Empty`, then `FailSong`): the FAILED results, PRACTISE IT and the section to practise all follow. In any other run it does nothing; both log a `Highway: debug:` line. `InGameMenuController` sets `debug_empty_meter`, which `NoteHighwayCore` takes on its next frame.
- **Strokes** (CHART / PLAIN). With autoplay on, PLAIN hits as a kit that only sends plain strokes and one hi-hat note would: open hi-hats come in closed, rims and flams as plain hits. That exercises technique judging (`TechniqueStrictness`).
- **Scrubber.** Dragging it fires `InGameSeekTrack`; `NoteHighwayCore::SeekTo` seeks every stem (`AudioPack::Seek`), resets the song clock, clears the notes already past the judge without counting them, and re-arms every note still ahead; the window then spawns the ones in view (each `NoteState` keeps a copy of its chart note in `Source`). During the lead-in it starts the song first. `--seek <seconds>` does the same once the song starts; `--debug-panel` opens the panel at load.
- **Editor preview.** `BeginPreview( TrackData& )` puts the core in `SongState::Preview` for the Track Editor (`Docs/Songs-and-DLC.md`, Authoring): it builds the notes, highway, beat lines and venue from a chart the editor owns, and from then on shows whatever time `SetPreviewTime` gives, with no `AudioPack`, lead-in, latency offsets, judging or MIDI pumping. `UpdatePreview` hides notes behind that time (lighting their pads when the time is playing forward, walking only the notes that crossed since last frame); a scrub or a rebuild re-arms every note from the playhead (flags only), and the window spawns what is in view. `RefreshPreview( PreviewNotes | PreviewBeats | PreviewVenue )` rebuilds parts after an edit, and `EndPreview` shuts the track down. `SetupTrack` and the preview share `BuildNotes`, `BuildVenue`, `ClearNotes` and `ClearBeatLines`.

The song clock holds while the stems seek, and every stem restarts on the same DSP tick once all have got there (`AudioPack::Seek` / `Update`, `Docs/Audio.md`).

## Caveats & Fragility

- **Keyboard hits are frame-quantized.** Only MIDI carries an arrival time; a key press is judged at the frame that saw it.
- **The windows are fixed.** `NoteSpeed` changes scroll speed only. Every converted chart has `NoteSpeed` 10.
- **Drum muting needs drum stems.** Songs with only a full mix keep playing the drums through misses.
- **No hit sounds.** The drum stem is the audio feedback; a player on a silent kit or keyboard hears nothing extra on a hit (`Drumset` is still dormant, `Docs/Audio.md`).
- **Pause/resume can drift the stems** (`AudioPack` only DSP-schedules the first start, `Docs/Audio.md`). The clock follows stem 0.
- **Results need the audio to end.** A chart that stops long before its song waits for the song.
- **Lane entities are found by name** in `OnStart` (`open_hh`, `closed_hh`, `Snare1`, `Crash1`, `crash2`, `Bass1`, `ride1`, `tom1`-`tom3`, `TrackMover`). A missing one is logged and its notes stay unparented at the origin.
- **Mesh sizes are constants** in `NoteHighwayCore.cpp` (`kBarMeshWidth` for the strike bar, `kGemTop` and its neighbours for the note models); changing the note or bar meshes means updating them.
- **Beat lines need `notes.mid`.** A converted song whose `notes.mid` was deleted, and every native chart, has no beat lines. Storing the tempo map in `NoteData.txt` at conversion would fix both.
- **The camera is tuned for an 8-unit highway.** It's set in `Example.lvl`, not computed from the lane count.
- **Highway pieces are separate entities**, instanced by colour. Gems and beat lines exist only while in view (`UpdateWindow`); the surface, dividers and pads are a handful for the whole song. Spawning one costs a few microseconds (a whole dense chart took about 25 ms at load), so they are created and deleted rather than pooled.
- **No scores are saved.** The track stats page has nothing to show yet.
- **The crowd meter is unplayed.** Its wiring was checked with autoplay on a silent build. The wind-down (1.8 s, down to a quarter speed) has not been heard, the venue has no reaction of its own to a fail, and the meter's strip was judged on headless stills without a venue behind it (2026-12-02: grace, play, danger and failed on Royals; not seen beside a guitarist's highway).
- **A failed run's first play still unlocks what any play does** (the first-song milestone and its poster), and those lines show under FAILED.
- **The results screen is tall.** With a verdict, unlock lines and four buttons it passes 720 pixels; it scrolls then (`overflow-y: auto`), which nobody has tried with a pad.

## Related Docs

- `Docs/Guitar.md`: the guitarist's highway beside this one, its chart and its judging
- `Docs/Latency-and-Responsiveness.md`: the timing chain through this code
- `Docs/MIDI-and-Pads.md`: bindings and the MIDI queue
- `Docs/Audio.md`: `AudioPack` loading, stems and scheduling
- `Docs/UI-and-Menus.md`: the pause menu and HUD document
- `Engine/Docs/ECS.md`: cores, filters, `World::Simulate` deletion timing


## Local performance history

Each drum take writes one versioned JSON Lines file under `PerformanceHistory/` in the engine's user-data directory. An explicit `--profile <file>` places the folder beside that file. Copy the folder to back up the history. Capture is local, including for practice, and independent of progression eligibility.

The first line holds the track key and metadata, the chart notes actually loaded, measure starts, section names, timing settings, mode and outcome. Note indices on later lines refer to that snapshot. Rows follow judgment order even across rewinds. A matched strike includes its source and signed timing error in real milliseconds (late is positive). The chart clock uses song milliseconds. MIDI velocity is present for MIDI strikes, and ambiguous pad or articulation fields are omitted. An unmatched strike is one mapped lane input, so a physical input bound across lanes can produce multiple events. Strict-technique misses carry an input and timing offset. Expired chart notes carry neither.

Events accumulate in memory during play. Completion, failure, track replacement or normal scene teardown closes the file using a temporary file and rename. Partial takes with events are retained. A process crash can lose the current take. The editor preview and latency calibration do not create performance history.
