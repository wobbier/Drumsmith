# Guitar: A Second Player

> Verified against the working tree on 2026-11-30 (on game commit 63e7ea2). Engine submodule at c0a89290 plus the working tree (`GamepadKind`, `RmlUiCore::SetGamepadNavEnabled`).
>
> Checked on headless stills and unit tests only: no guitar controller has been plugged in. Controller detection, the join by Start, fret and strum input, pausing from the guitar and how the judging feels are untried.

A guitarist on a Guitar Hero style controller plays a song's five-fret guitar part beside the drummer: a second highway on the same screen, with its own score. This page covers the seat, the chart, the judging rules and the highway.

## Overview

- **The seat.** `BandSession` (a singleton) knows whether a guitar controller is plugged in and whether a guitarist has joined. The song library and the hideout's gig board show a ROCK BAND button only while one is plugged in; pressing it asks for the guitar's Start, and Start takes the seat. The seat lasts until it is given up on either page, the controller is unplugged or the game closes.
- **The chart.** `GuitarCharts::Load` reads `PART GUITAR` from the song folder's `notes.mid` when the song starts. Nothing is converted or saved; a song without a `notes.mid`, or without that track, has no guitar part and plays as drums only.
- **The rules.** `GuitarJudge` is given the frets held and whether the strum bar moved, once a frame, and reports hits, misses and stray strums. No engine in it.
- **The highway.** `GuitarHighway` draws five lanes to the right of the drum highway and owns the chart and the judge. `NoteHighwayCore` builds it, drives it on the song clock and moves its camera to take both highways in.

The drummer's run is unaffected: the guitarist feeds no crowd meter, no profile record and no gig result.

## Key Files

| Path | Role |
|------|------|
| `Game/Source/CoreGame/BandSession.h` / `.cpp` | The seat, the controller's slot, its frets, strum bar and Start |
| `Game/Source/CoreGame/GuitarChart.h` / `.cpp` | `GuitarNote`, `GuitarChart`, the MIDI reader (`GuitarCharts::Build`, `Load`, `HasPart`) |
| `Game/Source/CoreGame/GuitarJudge.h` / `.cpp` | The rules and the guitarist's score |
| `Game/Source/Cores/GuitarHighway.h` / `.cpp` | The board, pads, gems, sustain tails and beat lines |
| `Game/Source/Cores/NoteHighwayCore.cpp` | `SetupGuitar`, `ShutdownGuitar`, `UpdateGuitar`, `UpdateGuitarHud` |
| `Game/Source/Components/TrackListMenuController.cpp` | The library's band button (`UpdateBandModel`, `UpdateGuitarDetail`) |
| `Game/Source/Hideout/Hideout.cpp` | The gig board's band button |
| `Game/Tests/Source/GuitarTests.cpp` | Tests of the chart builder and the judge |
| `Assets/UI/TrackList.rml`, `Assets/UI/MainMenu.rml`, `Assets/UI/InGameMenu.rml` | The button, the guitarist's readout and results rows |

## How It Works

### Joining

`MenuCore::Update` calls `BandSession::Update` every frame, in every scene. It looks through the four gamepad slots for one whose `Input::GetGamepadKind` is `GamepadKind::Guitar` (`Engine/Docs/Input.md`: SDL's joystick type where the platform gives one, else a table of USB ids, else the word "guitar" in the device's name).

The library page binds four values of the `song_library` model, set by `UpdateBandModel`:

| Value | Meaning |
|-------|---------|
| `band_guitar` | A guitar is plugged in (or someone has joined): the button is on the page |
| `band_state` | 0 nobody, 1 waiting for Start, 2 joined |
| `band_label` | "ROCK BAND", "PRESS START ON THE GUITAR TO JOIN", "GUITARIST JOINED (LEAVE)" |
| `band_difficulty` | The guitarist's difficulty, on its own button once joined |

Clicking the button (`band_guitar` event, `BandSession::ClickSeat`) starts or cancels the wait, or gives the seat up. While waiting, the page calls `BandSession::KeepListening` every frame; a frame without it ends the wait, so leaving the library takes the offer back. Start pressed while waiting takes the seat. The difficulty button (`band_difficulty`) cycles Easy, Medium, Hard, Expert and saves it as `GameSettings::GuitarDifficulty` (Expert by default). With a guitarist in the band the details panel says whether the selected song has a guitar part (`detail_guitar`, from `GuitarCharts::HasPart`, a byte scan of `notes.mid`).

**The campaign.** The gig board (`GigBoard.rml`) places the join and difficulty buttons above the posters. The kit reaches them after the final poster. They use the hideout's model with `guitar_seat`, `guitar_seat_state`, `guitar_seat_label`, `guitar_seat_difficulty`, with the events `guitar_seat` and `guitar_seat_difficulty`. The wait for Start lasts while the board is up. The seat is the same one either way, so a guitarist who joined in the library is still in the band for a gig. Gigs and story sets play their songs like any other: the guitar highway is up for every song whose chart has a guitar part (a stand-in chart under `Assets/DLC/Story/` has none), and the gig is passed or failed on the drums alone.

**The controller.** Frets arrive as pad buttons: green South, red East, yellow North, blue West, orange LeftShoulder. The strum bar is DPadUp and DPadDown; either direction is a strum. Those are the buttons the engine navigates menus with, so a guitar walks the menus like a pad (strum to move, green to accept, red to go back). While a song is judging the guitar, `MenuCore` turns that off with `RmlUiCore::SetGamepadNavEnabled( false )` (`BandSession::IsPlaying`, set by `NoteHighwayCore::UpdateGuitar` on each frame it judges), so red does not pause the song. The guitar's Start pauses and resumes (`InGameMenuController`'s menu key); paused, the frets navigate again.

### The chart

`GuitarCharts::Load` finds the track named `PART GUITAR` (or `T1 GEMS`, in Guitar Hero 1 and 2 conversions), pairs note-ons with note-offs and hands them to `GuitarCharts::Build`:

| Keys | Meaning |
|------|---------|
| 60–64, 72–76, 84–88, 96–100 | Easy, Medium, Hard, Expert: green to orange |
| base + 5 | Force hammer-on |
| base + 6 | Force strum |
| 116 | Star power (kept in `GuitarChart::StarPower`; not scored) |

- Notes on one tick are a chord (`GuitarNote::Frets` is a bit per fret).
- A note held for more than 170 ticks at 480 a quarter (scaled to the file's resolution) is a sustain.
- A single note at most that far behind a note that didn't hold its fret is a hammer-on (`GuitarNote::Hopo`), unless a force marker says otherwise.

`GuitarHighway::Setup` asks for the guitarist's difficulty and falls back to the nearest one the chart has; many custom charts are Expert only. Times are the MIDI file's seconds, as the drum conversion's are.

### Judging

`GuitarJudge::Update` runs once a frame from `NoteHighwayCore::UpdateGuitar`, on `JudgeTimeMs()` (the song time the player is hearing), with a window of `kWindowMs` (100 ms either side, in the player's time).

- **A strum** plays the first unplayed note in its window that the held frets match. Notes skipped over to reach it are missed. Frets below the note's lowest may be down as well (`GuitarJudge::Plays`); nothing above or between.
- **A strum that plays nothing** breaks the streak. It does not silence the guitar.
- **A hammer-on** needs no strum when the note before it was hit: changing the frets to it inside its window plays it. Strumming it anyway within `kStrumGraceMs` is let go once.
- **A miss** (the window closed) breaks the streak and mutes the guitar stem (`AudioPack::SetGuitarVolume`, `guitar.ogg` when the song has one) until the next hit.
- **A sustain** scores while its frets stay down, up to its end. Letting go early ends it and costs nothing.

Score: `kNotePoints` (50) per fret of the note times the multiplier (one more per ten notes of streak, up to four), and `kSustainPointsPerSecond` (50) times the multiplier while a sustain is held.

`--guitar-autoplay` plays the part perfectly (`GuitarJudge::Autoplay`), as does the debug panel's "Guitar auto" toggle (`debug_guitar_autoplay`, shown while the guitar highway is up). It is separate from the drums' autoplay, so either part can be played by hand while the other plays itself. A seek, a practice loop's jump and a resume's run-up go through `GuitarHighway::Rearm` from `NoteHighwayCore::RearmNotes`.

### The highway

`NoteHighwayCore::SetupGuitar` runs in `SetupTrack` for a library song when a guitarist has joined (never for a lesson or the calibration):

1. `GuitarHighway::Setup` loads the chart and builds the board to the right of the drums: `kBandGap` (1.6 units) from the drum board's edge, five lanes of `kLaneWidth` (1.2).
2. The camera slides to the middle of the pair and its field of view goes from 32 to at least `kBandFov` (36.5), wider for a drum board with more lanes (up to `kBandFovMax`, 44), so both boards and `kBandHudRoomVh` of readout either side fit a 16:9 screen. `ShutdownGuitar` puts both back. The two boards share the camera and its vanishing point.
3. The HUD follows: `hud_shift` moves the drummer's readouts with their highway, `rail_offset` is rescaled for the wider view, and `guitar_offset` places the guitarist's readout outside the guitar board's right rail.
4. The song's last note becomes the later of the two parts' (`m_lastNoteMs`), and `UpdateHighwayRests` counts the guitar's notes, so the highway stays up through a drum rest the guitar plays through.

What is drawn, all on the highway's layer (`VenueLayout::kHighwayLayer`):

| Piece | Shows |
|-------|-------|
| Board, rails, dividers, strike line | Ride with the camera, like the drums' |
| A pad per fret | Its colour, brighter while the fret is down, flashing on a hit |
| Gems (`CymbalGem.prefab`) | One per fret of a note; a hammer-on is smaller and brighter |
| Tails | A sustain's length; the one being held burns down to the strike line |
| Beat lines | The drum highway's beats, across the guitar board |

Only notes on the visible stretch have entities (`GuitarHighway::UpdateWindow`). A missed note turns grey; a hit one goes.

The `in_game` model carries the guitarist's values (`UpdateGuitarHud`): `guitar` (the highway is up), `guitar_missing` (a guitarist joined but the song has no part: the title card says so), `guitar_score`, `guitar_streak`, `guitar_multiplier`, `guitar_hits`, `guitar_missed`, `guitar_total`, `guitar_best_streak`, `guitar_accuracy` and `guitar_difficulty`. The results screen shows a guitar block under the drummer's.

### Headless runs

Unattended runs see no controllers (`Engine/Docs/Input.md`). `--fake-guitar` makes the library behave as if a guitar were plugged in; `--band-guitar` starts with a guitarist joined; `--guitar-autoplay` plays the part. Example: `--scene Assets/Example.lvl --play-track 10 --band-guitar --guitar-autoplay --highway-autoplay --highway-log`.

## Caveats & Fragility

- **Input is read once a frame.** The strum is judged at the frame's time, not the moment it happened, unlike the MIDI kit's timestamped hits.
- **Fixed button layout.** Frets and strum are read from the buttons above; there is no binding page. A controller that reports them differently won't play.
- **One guitarist.** `BandSession` takes the first guitar it finds.
- **No guitar part in `.chart`-only and ChartGen songs:** the reader only knows `notes.mid`.
- **Not played:** star power, whammy, tilt, open notes, tap notes, bass (`PART BASS`).
- **Two boards on a narrow window** (the HUD's narrow layout) are not laid out for; the view is sized for 16:9.
- **A continuous show's hand-off** starts the next song's tail after the drums' last note, even with guitar notes still to come.
- `GuitarHighway` keeps its own copy of the highway's tint and box helpers (`Tint`, `SpawnBox`, `MarkHighway`) instead of sharing `NoteHighwayCore`'s.

## Related Docs

- `Docs/Gameplay-Note-Highway.md`: the drum highway, the song clock and the HUD
- `Docs/Songs-and-DLC.md`: song folders and `notes.mid`
- `Docs/UI-and-Menus.md`: the library page and the in-game page
- `Engine/Docs/Input.md`: gamepads and `GamepadKind`
