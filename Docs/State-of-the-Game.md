# State of the Game

> **This doc is opinion.** Every other doc in `Docs/` is factual; this one rates, prioritizes, and recommends. Never cite it as a description of behavior — cite the subsystem docs. Assessed at game commit 1714270, 2026-07-10, engine submodule 047f57b8.

Drumsmith is a working vertical slice: real charts parse, stems play in sync, notes scroll, and hits register from a real MIDI kit — on Windows. Its weaknesses cluster in exactly the place a rhythm game can't afford them: the input→judgment→feedback loop is frame-quantized, throws away input timestamps, gives no audio feedback at all, and carries a hardcoded calibration constant while a real calibration system sits half-built around it. The theme of this assessment: **the game's biggest wins are all in the last 50 milliseconds.**

## 1. Maturity Scorecard

Ratings: **Solid** (rely on it) · **Usable** (works, know the sharp edges) · **Fragile** (works until it doesn't) · **Experimental** (incomplete by design) · **Missing** (doesn't exist yet) · **Abandoned-in-place** (do not extend).

| System | Rating | Why (one line) | Doc |
|--------|--------|----------------|-----|
| Note highway (spawn/scroll) | **Usable** | Rewritten 2026-11-08: unsmoothed scroll on an audio-locked clock, per-chart lane layout, lead-in; every note still a live entity | [Gameplay-Note-Highway.md](Gameplay-Note-Highway.md) |
| Hit detection | **Usable** | Per-lane cursors, chords, timestamped MIDI on every platform, graded windows; keyboard still frame-quantized | [Gameplay-Note-Highway.md](Gameplay-Note-Highway.md) |
| Scoring, combo, miss handling | **Usable** | Score, multiplier, combo, accuracy, misses mute the drums, results screen; bests and lesson passes saved to `Profile.json` (2026-11-18), shown only on the results screen so far | [Gameplay-Note-Highway.md](Gameplay-Note-Highway.md) |
| Hit sounds (`Drumset`) | **Experimental** | Right design (`FMOD_CREATESAMPLE` one-shots), zero callers with loaded sounds — silent even in the editor | [Audio.md](Audio.md) |
| Stem playback (`AudioPack`) | **Usable** | Sample-accurate start is genuinely good; pause/seek desync stems, judge clock conflates errors with 0 | [Audio.md](Audio.md) |
| Menu radio (`TrackRadio`) | **Usable** | Ticked by `MenuCore` on every page; waits for its stems instead of re-playing each frame (2026-11-17) | [Audio.md](Audio.md) |
| MIDI input (`MidiDevice`) | **Usable** | Callback with arrival stamps; one queue shared by gameplay and editor widgets; hot-plug by polling since 2026-11-17, tried only with a virtual ALSA device | [MIDI-and-Pads.md](MIDI-and-Pads.md) |
| Pad bindings | **Usable** | Clean data model; Settings > Drum Kit rebinds keys and main notes in the game (2026-11-17), extra strokes still editor-only | [MIDI-and-Pads.md](MIDI-and-Pads.md) |
| Chart parsing / conversion | **Usable** | Pro drums (8 voices), dynamics, tempo map, tolerant MIDI reading; `DISABLE_OPTIMIZATION` remains; RB data can't express hi-hat open/pedal or rims | [Songs-and-DLC.md](Songs-and-DLC.md) |
| Track database / DLC | **Usable** | Several servers, hash-checked index, size-checked downloads, updates, previews and removal (2026-11-17), all tested against a local server only | [Songs-and-DLC.md](Songs-and-DLC.md) |
| Practice | **Experimental** | Built 2026-11-17: 16 lessons as data, played over a generated click; judged only from autoplay, never with sticks | [Practice.md](Practice.md) |
| Hideout and progression | **Experimental** | Built 2026-11-18 overnight: the main menu as a 3D room (basement to studio greyboxes), gigs, the lesson ladder, unlocks, venue gates, a muffled radio. Autoplay and screenshots only; never clicked through by a person or heard | [Hideout-and-Progression.md](Hideout-and-Progression.md) |
| Track editor | **Usable** | The most complete tool in the project — windowed note iteration gameplay should copy | [Songs-and-DLC.md](Songs-and-DLC.md) |
| Menus / UI | **Usable** | Ported to RmlUi (2026-11-08): sliders read back and apply, DLC catalogue with background downloads, the way into the delay calibration | [UI-and-Menus.md](UI-and-Menus.md) |
| Settings (`GameSettings`) | **Usable** | Latency fields now consumed; save-on-button only | [Game-Architecture.md](Game-Architecture.md) |
| Latency compensation | **Usable** | Audio and video offsets applied, and a calibration on the highway measures both (2026-11-17; not yet run by a person on real hardware); positive offsets only | [Latency-and-Responsiveness.md](Latency-and-Responsiveness.md) |
| Vocals mode | **Experimental** | FFT spike printing to stdout; not gameplay | [Gameplay-Note-Highway.md](Gameplay-Note-Highway.md) |
| Venue, band and crowd | **Experimental** | Built 2026-11-08 and only judged from headless software-rendered captures: every chart venue event is used, three rooms with a live swap, with eight characters shared out between the band and crowd (2026-11-12), no real-GPU or frame-pacing check yet | [Venue-and-Band.md](Venue-and-Band.md) |
| Venue scenes (a venue as a `.lvl`) | **Experimental** | Built 2026-11-17: `VenuePlan`, six marker components, a loader, a registry (folders, per-song venue, Settings pick), a Python generator and checker, and greybox Template and Backyard venues; verified only headless (lavapipe), nothing on a real GPU, in motion at speed, or on Win64/macOS | [Venue-Authoring.md](Venue-Authoring.md) |

## 2. Platform Matrix

| Capability | Win64 | Linux | macOS | UWP |
|------------|-------|-------|-------|-----|
| Build + link (incl. rtmidi/midifile) | ✅ | ✅ | ✅ | ✅ |
| Gameplay keyboard input | ✅ | ✅ | ✅ | ✅ |
| Gameplay MIDI input | ✅ | ✅ | ✅ | ✅ (untested) |
| Editor MIDI (TrackEditor, PadBindingWidget) | ✅ | ✅ (ALSA) | ✅ (CoreMIDI) | n/a |
| DLC download | ✅ (winhttp) | ✅ (curl) | ✅ (curl) | untested |

Gameplay MIDI is no longer platform-gated (2026-11-08); it has been exercised only through autoplay, not with a kit, on Linux.

## 3. Gotchas Catalog

The big list. **Consequence** is what bites you; **Verdict** is what I'd do. Items marked 🎯 directly degrade input feel.

### Input & judgment

| # | Gotcha | Where | Consequence | Verdict |
|---|--------|-------|-------------|---------|
| 1 | 🎯 MIDI queue drained *inside the per-note loop* | `NoteHighwayCore::Update` | Simultaneous kick+snare can never both register; messages checked against one note are discarded for the rest | **Fixed** in the 2026-11-08 gameplay rewrite |
| 2 | 🎯 Queue never drained when no note is in window | same | Stale hits from seconds ago "hit" the next note entering its window; input feel is bimodal | **Fixed** in the 2026-11-08 gameplay rewrite |
| 3 | 🎯 `handled` + `break` = one hit per frame, total | same | Fast fills drop notes even on keyboard | **Fixed** in the 2026-11-08 gameplay rewrite |
| 4 | 🎯 RtMidi timestamps discarded; `MidiMessageNew` has no time field | `MidiDevice::PumpMessages` | Sub-frame accuracy is unrecoverable downstream; all compensation capped at frame granularity | **Fixed** in the 2026-11-08 gameplay rewrite |
| 5 | 🎯 Drain loop exits on any <3-byte message while timing/active-sensing are *enabled* | `MidiDevice` ctor + `PumpMessages` | Drum modules emitting MIDI clock/active-sensing strand note-ons in the queue | **Fixed** in the 2026-11-08 gameplay rewrite |
| 6 | 🎯 Gameplay MIDI is Win64-only by `#if`, not by capability | `NoteHighwayCore::Update` | Linux/macOS players get keyboard only, for no technical reason | **Fixed** in the 2026-11-08 gameplay rewrite |
| 7 | 🎯 Hit window `max(50/noteSpeed, 50)` — scaling then re-clamped | same | `noteSpeed` can only widen the window (<1); the intended difficulty scaling never happens | **Fixed** in the 2026-11-08 gameplay rewrite |
| 8 | 🎯 `globalOffsetMs = -30` hardcoded; `AudioLatency`/`VideoLatency` persisted but never read | same + `GameSettings` | Calibration tuned to one dev machine; user settings are placebo | **Fixed** in the 2026-11-08 gameplay rewrite |
| 9 | 🎯 Judge clock read once per frame from `Channel::getPosition(MS)`; errors return 0 | `AudioPack::GetPositionMs` | Judgment quantized to frame + mixer granularity; a channel hiccup reads as "song at 0:00" | **Partly fixed** 2026-11-08: the clock interpolates between FMOD updates; a channel error still reads as 0 |
| 10 | O(all notes) iteration with two component lookups each, every frame | `NoteHighwayCore::Update` | 4,872 entities scanned per frame for the bundled Everlong chart; author comment says it best | **Fixed** in the 2026-11-08 gameplay rewrite |
| 11 | Velocity parsed from MIDI and dropped — at conversion *and* at input | `ParseMidi`, `PumpMessages` consumers | Dynamics unavailable for hit sounds, scoring, or charts | **Fixed** 2026-11-08: velocity is stored per note (charts and Track Editor recordings); not judged |
| 12 | MIDI device opened by name with assert-then-port-0 fallback; empty device list = UB index | `MidiDevice::OpenMidiDevice` | Wrong device silently opens in release; crash potential with no devices | **Fixed** in the 2026-11-08 gameplay rewrite |
| 13 | Device never closed; `IsOpen` never cleared; no hot-plug rescan | `MidiDevice`, `NoteHighwayCore` | Reconnect/replug requires restart | **Fixed 2026-11-17 (DRU-54)**: `MidiDevice::Poll` rescans, reopens the wanted device, and a song pauses when its device goes |
| 14 | No in-game pad rebinding (widget is `ME_EDITOR`) | `PadBindingWidget` | Shipped builds depend on a checked-in `PadMappings.json` matching the player's kit | **Fixed 2026-11-17 (DRU-18)**: Settings > Drum Kit; extra strokes (rim, bell) still need the editor or the file |

### Feedback & scoring

| # | Gotcha | Where | Consequence | Verdict |
|---|--------|-------|-------------|---------|
| 15 | 🎯 **No hit sound exists anywhere** — `Drumset` instantiated only in editor, its `loadSound` calls commented out | `TrackEditor::Init`, `Drumset` | The single most important feedback channel in a drum game is absent; even the editor auditions silently | Still open: the drum stems now drop out on a miss, but there is no hit sound |
| 16 | 🎯 Visual hit feedback = entity deletion, deferred one frame by `World::Simulate` | `NoteHighwayCore` + engine | Hit note visibly lingers a frame; no flash/pop/animation to anchor timing perception | **Fixed** in the 2026-11-08 gameplay rewrite |
| 17 | 🎯 No miss detection — expired notes just scroll on | `NoteHighwayCore::Update` | No miss sound/visual, no accuracy data, no fail state | **Fixed** in the 2026-11-08 gameplay rewrite |
| 18 | `m_drumVolume` bumped on hit but `SetDrumVolume` call is commented out | same | The drum-stem ducking mechanic (mute drums until you hit) is half-present and inert | **Fixed** in the 2026-11-08 gameplay rewrite |
| 19 | Judgment `difference` logged via `BRUH_FMT` and thrown away | same | Free per-hit accuracy data (the seed of scoring *and* auto-calibration) evaporates | **Fixed** in the 2026-11-08 gameplay rewrite |

### Audio

| # | Gotcha | Where | Consequence | Verdict |
|---|--------|-------|-------------|---------|
| 20 | Pause/Resume/Seek never re-sync stems (only initial `Play` is DSP-scheduled; `Seek`'s re-sync is commented out) | `AudioPack` | Stems audibly drift after pause or scrub; judge clock moves relative to the mix | **Fixed** 2026-11-08: group pause, and seeks restart every stem on one DSP tick once all have seeked (`Docs/Audio.md`) |
| 21 | `AudioPack` holds a raw `TrackData*` into the database vector | `AudioPack::m_trackData` | `TrackDatabase::Reload` (e.g. after a DLC download) dangles any live pack | **Fixed 2026-11-15 (DRU-55)**: `AudioPack` keeps no pointer, `TrackRadio` looks its track up by index |
| 22 | Radio `Update` spams `Play()` every frame while loading | `TrackRadio::Update` | Converges, but masks the readiness model; "this feels weird, but okay??" | **Fixed 2026-11-17 (DRU-19)** |
| 23 | FMOD runs on default mixer settings, never queried | `AudioCore` (engine) | Nobody knows the actual output latency on any machine | Measure in item 3's calibration work |

### Content pipeline

| # | Gotcha | Where | Consequence | Verdict |
|---|--------|-------|-------------|---------|
| 24 | **`DISABLE_OPTIMIZATION` at file scope, shipped** | `TrackList.cpp`, `CustomTrackDefineTest.cpp` | Database scan, JSON, sorting, and MIDI parsing run unoptimized in release | Delete both lines |
| 25 | `ParseMidi` writes `TriggerTimeMS = seconds × 100` | `CustomTrackDefineTest::ParseMidi` | 10×-wrong ms values live until `Save()` recomputes them; any new pre-save consumer inherits the bug | **Fixed** 2026-11-08 |
| 26 | Hardcoded `bpm = 180/158`, `noteSpeed = 10` at conversion | `ConvertFromLegacy`, `ParseMidi` | BPM is decorative; the moment something trusts it, every chart is wrong | **Partly fixed** 2026-11-08: BPM from the tempo map; `noteSpeed` still hardcoded |
| 27 | Per-note stdout logging in conversion | `ParseMidi` | Converting a library takes minutes and floods the console | **Fixed** 2026-11-08 |
| 28 | Pro-drums remap commented out; 100→`Crash2` catch-all | `GetNoteIdFromLegacy` | Pro charts flatten; cymbal/tom distinction lost | **Fixed** 2026-11-08: tom markers map yellow/blue/green to hi-hat/ride/crash or high/mid/floor tom |
| 29 | `.chart` reader exists but is unreachable; OPUS unsupported | `TrackDatabase::Reload` | Clone Hero-only content silently invisible | Finish or delete |
| 30 | `song.ini` values keep leading spaces; `pro_drums == " True"` | `readSongMetaData` | Shipped `TrackData.txt` files contain padded strings; exact-match filters are one odd tag from missing | Parser pass |
| 31 | Sort comparators capture the track vector **by value** | `TrackDatabase::SortTracks` | Every sort copies all `TrackData` (strings + any note data) into the lambda | **Fixed 2026-11-17** |
| 32 | Filter enum, count logic, and match logic cover different tag sets; unknown tags `YIKES` per track per call | `TrackList.cpp` | GH1–4 filters can't match; log spam scales with library size | **Fixed 2026-11-17 (DRU-41)**: one table, `TrackDatabase::FilterForSource` |
| 33 | DLC download: no hash/size check, no partial-failure cleanup | `DLCMenuController::DownloadDLC` | Half-downloaded songs register as playable if `TrackData.txt` landed | **Fixed 2026-11-17 (DRU-41)**: sizes checked, a failed new song deleted. Contents aren't hashed on the client |
| 34 | Recording in the editor stamps UI-frame time | `TrackEditor::Render` | The charter's full input latency is baked into `NoteData.txt` for everyone | **Partly fixed** 2026-11-13: recorded MIDI hits are placed at their arrival time, not the frame that read them. Audio output latency is still in the take |
| 35 | The `TrackDatabase.json` config loads at startup and does nothing | `TrackList` ctor | Dead I/O + confusion | Delete |

### UI & shell

| # | Gotcha | Where | Consequence | Verdict |
|---|--------|-------|-------------|---------|
| 36 | ~~Radio volume slider bound to a misnamed JS global~~ | `MainMenuController` | Fixed by the RmlUi port: the slider is a two-way model value applied live | Done |
| 37 | ~~Latency sliders have no read-back~~ | `MainMenuController` | Fixed by the RmlUi port: sliders show the stored values | Done (consumers still missing, item 3) |
| 38 | The visual latency test measures keyboard-vs-marker offsets in ms and can write the average into `VideoLatency`, but nothing reads that field and MIDI pads don't register | `MainMenuController::UpdateLatencyTest` | Calibrates a value nobody consumes | **Fixed** 2026-11-17: replaced by the highway calibration, which hears the kit and sets both delays |
| 39 | The library and the DLC page each build their own `tracks` list and sort/filter code; the DLC page keeps its own copy of the `DLCSource` tag table | `DLCMenuController`, `TrackListMenuController`, `TrackList.cpp` | Three places to update when a tag or sort changes | **Partly fixed 2026-11-17**: the tag table is shared; the two pages still sort their own lists |
| 40 | The retired Vue project and HTML/CSS/JS pages still ship under `Game/ui/` and `Assets/UI/` | `Game/ui/`, `Assets/UI/*.html` | Dead weight in the assets; misleads readers | Delete |
| 41 | Leaving the DLC page mid-download joins the worker thread, so the scene change waits for the file in flight | `DLCMenuController::~DLCMenuController` | A multi-megabyte stem can stall the transition for seconds | Add a cancel hook to `Web::DownloadFile` |
| 42 | `LaunchPlayTrackEvent` handoff relies on scene-load callback ordering; `TrackID`/`Callback` fields dead | controllers → `NoteHighwayCore` | Works today; silently drops the event if core registration ever lands later | Cleanup batch |
| 43 | `GameSettings` saves only via UI button; `Engine.cfg` has two `Title`s (window shows "MitchEngine") | `GameSettings`, `Assets/Config/Engine.cfg` | Crash loses settings; wrong window title | Trivial fixes |
| 44 | `PlayStem` declared, never defined; `MidiDevice::IsPaused`, `NoteTrigger` float-ms, `FilterTracks` stub | various | Dead surface area that misleads readers | Delete in cleanup batch |

## 4. Half-Finished Inventory

| Item | State | Verdict |
|------|-------|---------|
| Hit sounds (`Drumset` + `Assets/Drums/Basic/`) | Built, never loaded | **Finish** — roadmap item 1 |
| Latency settings + `VisualLatencyTest` | UI + storage only | **Finish** — item 3 |
| Drum-stem ducking (`m_drumVolume`) | Half-commented | Decide in item 6 |
| Pro-drums lane mapping | Commented out | Finish after item 2 |
| `.chart` support | Reader written, unreachable | Finish or delete |
| OPUS support | Blocked on FMOD transcode | Delete the TODO or build the transcode step |
| Vocals mode (`VocalsTestCore`) | FFT spike | Park it — explicitly out of the responsiveness path |
| `LaunchPlayTrackEvent::TrackID`/`Callback` | Dead fields | Delete |
| `AudioPack::LoadURL` streaming | Lightly used | Decide with DLC hardening |
| Legacy HTML pages (`SongList.html`, `TrackStats.html`, `Old/`) and the Vue project | Unused since the RmlUi port | Delete |
| `TrackDatabase.json` config wiring | Vestigial | Delete |
| Venue follow-ups (meant for the MitchEngine Linear board; logged here) | See below | Pick off in order |

**Venue follow-ups**, most valuable first:

1. **Play it on real hardware.** Everything was judged from lavapipe captures. Check frame pacing with the venue on (three camera chains, volumetric haze, ~3,000 entities posed per frame) and whether the haze and beam intensities read the same on a real GPU.
2. **Real models.** The band is a skinned character since 2026-11-12 (`Performer`), each member a different one of eight characters on the one body type. The crowd is the other characters in rigid instanced pieces (`Game/Tools/MakeCrowdPieces.py`), in random atlas variants; real variety and bending limbs would want instanced skinning or vertex-animation textures, and its triangle count (about 1.2M a camera) wants checking on a real GPU. Feet slide when a member walks (the singer between lines, a soloist stepping out): they need steps.
3. **Overlay layers.** Done for the highway's camera on 2026-11-25 (`Camera::CullingMask`, `VenueLayout::kHighwayLayer`). Still open: the venue cameras draw every layer (masking costs them the GPU-driven path; giving that path layers would fix it), and lights aren't per layer.
4. **Check the RB2 camera note meanings** (61-64, 70-73) and the spotlight slot order against a known-good chart; the guesses are in `ReadMidiVenue`.
5. **Not yet imported:** PART KEYS_ANIM_LH/RH (keyboard hand notes), vocal phrase markers and lyrics (the singer could mouth them), RB3 `[coop_*]` camera notes in charts that use note-based RB3 cuts, `[mix x drums...]` (drum fills / mixes), and the `[map ...]` hand-map events.
6. **Confetti and smoke.** The engine has particles (`Engine/Docs/Rendering-Pipeline.md`); pyro is a capsule and a point light today.
7. **The `sepia` look renders plain grey.** The tonemapper's white balance runs before saturation, so `Director::GradeFor`'s saturation-0 + temperature looks lose their tint. The fix is a toning LUT like the concert look's (`Assets/Textures/LUTs/ConcertScreen.cube`).
8. **Concert look follow-ups.** The foliage double exposure the real screens had is ME-356. The concert look auto-fills whole quiet sections, so a long bridge (The Kill's is 51 s) stays at 12 fps throughout; cap it if that drags.
9. **Venue scene gaps** (`Docs/Venue-Authoring.md` → Known gaps). Scene crowds are instanced mob figures only (no posed front rows or surfer, and `--crowd-size` doesn't scale them); the lyrics screen ignores yaw; shot offsets for non-drummer members don't turn with their yaw; directed shots of non-drummer members are under-lit in the Backyard; exposure is fixed; effects can only be the built-in set (no emitter markers); venue packs can't come from the DLC server yet; the real Backyard art is still to be built (`Docs/Venues/Backyard-GPT-Go.md`).

## 5. Responsiveness Roadmap

Ranked by perceived-latency impact per unit effort. Engine constraints cited from [Latency-and-Responsiveness.md](Latency-and-Responsiveness.md); mechanics from the factual docs.

```mermaid
quadrantChart
    title Responsiveness work: impact vs effort
    x-axis Low Effort --> High Effort
    y-axis Low Impact --> High Impact
    quadrant-1 Plan carefully
    quadrant-2 Do first
    quadrant-3 Batch up
    quadrant-4 Defer
    Hit sounds on input: [0.2, 0.95]
    MIDI callback and timestamps: [0.45, 0.9]
    Wire latency settings: [0.3, 0.7]
    DSP-clock song position: [0.4, 0.6]
    Un-gate MIDI platforms: [0.1, 0.5]
    Note states and scoring: [0.7, 0.8]
    Correctness batch: [0.25, 0.4]
    Engine fixed timestep: [0.9, 0.55]
```

1. **Hit sounds triggered on input** — the largest perceived-latency win available, because audio confirmation can beat visual confirmation by multiple frames and drummers calibrate by ear. Instantiate a `Drumset` in `NoteHighwayCore` (or a game-global kit), load `Assets/Drums/Basic/*.wav` (plus the missing pads) with `FMOD_CREATESAMPLE` at track setup, call `hitPad` the moment input matches a pad — *before* judgment, unconditionally (real kits make noise on every hit; the game should too, or duck the sample when the pad is module-monitored). Constraints: `Drumset` uses raw FMOD (no `ResourceCache`), and FMOD's API is thread-safe as initialized — this is also the piece that later moves into the MIDI callback for sub-frame feedback. Wire velocity (`m_data2`) into `velocityToVolume` while there.
2. **RtMidi callback + timestamped queue, drained once per frame** — the structural fix that retires gotchas #1–5 and #34 at once. Register `RtMidiIn::setCallback`; the callback (RtMidi's thread) converts to a message struct **with an arrival timestamp** (steady_clock now, or accumulated RtMidi delta) and pushes into a mutex-guarded (or SPSC ring) queue; optionally fires item 1's hit sound right there (FMOD-safe). `NoteHighwayCore::Update` drains the whole queue **before** the note loop into a per-frame hit list, then matches hits→notes (many-to-many, no `break`). Judgment can then compensate: `effectiveSongTime = positionAtPoll - (pollTime - arrivalTime)`. Hard constraint: the callback must never touch `World`, `EventManager`, or `ResourceCache` (`Engine/CLAUDE.md` hard rule 3) — enqueue only.
3. **Wire `AudioLatency`/`VideoLatency` into judgment and build the calibration loop** — replace `globalOffsetMs = -30` with the settings values (sign conventions documented!), add `Get*Latency_Internal` read-backs so the UI stops zeroing saved values (#37), and turn the calibration idea into ms: audio calibration = tap along to a metronome through the *game's* output using item 1's hit sounds; the existing `BRUH_FMT` difference stream is the measurement. `VisualLatencyTest`'s pixel readout gets rebuilt or retired.
4. **DSP-clock-derived song position** — derive song time from `getDSPClock` deltas (samples ÷ sample rate) anchored at the scheduled start, optionally interpolated with `GameClock` between reads, replacing per-frame `getPosition(MS)` as the judge clock. Kills the quantization and the errors-read-as-zero failure (#9), and pairs naturally with re-syncing stems on pause/seek (#20) since both touch the same scheduling code.
5. **Un-gate MIDI on Linux/macOS** — delete the `#if USING(ME_PLATFORM_WIN64)` around the gameplay MIDI block (trivial after item 2 restructures it). rtmidi already links everywhere; the editor already proves ALSA/CoreMIDI work. Test the empty-device and device-name fallback paths (#12) while there.
6. **Note state machine + scoring** — replace scan-and-delete with per-note state (upcoming → hittable → hit/missed), a sorted cursor into the note list (the `TrackEditor::m_closestNoteIndex` pattern) to kill the O(all-notes) frame cost (#10), immediate visual state change on hit (material/scale swap same-frame instead of deferred deletion, #16), miss handling (#17), and accuracy capture from the `difference` values (#19). This unblocks combo/score UI (RmlUi renders every frame; a `data-model` value is cheap to set per frame), though timing-critical feedback still belongs in-world.
7. **Correctness batch** (small, independent): hit-window scaling intent (#7), `ignoreTypes` or per-message-size handling (#5) wherever polling survives, stems re-sync on pause/seek (#20), close/reopen MIDI device on scene transitions (#13), delete `DISABLE_OPTIMIZATION` (#24), fix the ×100 ms constant (#25), `&`-capture the sort lambdas (#31), fix the radio-volume binding name (#36).
8. **Engine-side, deferred to the engine roadmap** (`Engine/Docs/State-of-the-Engine.md`): fixed timestep (engine priority #4, explicitly motivated by this game), vsync/frame-pacing options (would lower the polling floor below display refresh). Don't block game-side items on these — items 1–6 are all achievable within current engine constraints.

## 6. Top Priorities

1. **Hit sounds (item 1).** *Why now:* biggest feel improvement per line of code in the repo; everything else calibrates against it. *First step:* uncomment and finish the `loadSound` calls in `TrackEditor::Init`, hear it work in the editor, then move the kit into gameplay.
2. **MIDI callback + timestamps (item 2).** *Why now:* it's the structural fix behind five separate catalog entries, and every week of chart-authoring and calibration done before it bakes polled-latency assumptions into data. *First step:* add the timestamped message struct + queue to `MidiDevice` behind the existing `PumpMessages` signature, switch `NoteHighwayCore` to a pre-loop drain, then flip to `setCallback`.
3. **Real calibration (item 3).** *Why now:* the `-30` constant is silently wrong for every machine that isn't the dev box, and the settings UI actively destroys saved values. *First step:* read the two settings in `NoteHighwayCore::Update` and add the two JS getters.
4. **Kill the stale-queue/multi-hit bugs before recording more charts (falls out of item 2).**
5. **The correctness batch (item 7)** — an afternoon of one-line fixes with outsized cleanliness payoff (`DISABLE_OPTIMIZATION` alone is a free performance win).

## 7. Reassessment Triggers

Re-rate this doc when any of: item 1 or 2 lands (the scorecard's two worst rows flip); the engine ships fixed timestep or vsync options (re-derive the latency budget); scoring exists (new "game loop" sections become factual docs); or a real latency measurement (loopback test) contradicts the derived budget in [Latency-and-Responsiveness.md](Latency-and-Responsiveness.md).

## 8. Frame Time (assessed 2026-11-30, game 44e0755, engine c6e71768; hitches against engine fae5746c plus the text warm-up; the forest on the GPU 2026-12-01, game 4c83443 plus the bush change)

Measured on the development machine (Profile build, RTX 4090, 5120x1440). The engine side of this is in `Engine/Docs/State-of-the-Engine.md` (theme F); the numbers are in `Engine/Docs/Rendering-Pipeline.md` and [Latency-and-Responsiveness.md](Latency-and-Responsiveness.md).

- **The game is GPU-bound at this resolution**, in every gameplay scene. After the engine pass: the highway forest 9.0 ms a frame (10.3 before), the arena 6.2 (6.6), the afterlife 6.3 (6.9), the hideout at the display's 240 Hz. What is left on the GPU is the opaque pass, volumetric fog, the forest's depth prepass and the shadow cascades, roughly in that order.
- **What changed the feel is latency, not frame rate**: the picture now trails the frame that made it by about 16 ms in the forest instead of 31, and 9 instead of 20 in the arena. `VideoLatency` values calibrated before this are too large.

**The forest on the GPU (2026-12-01, engine 8676cdcc plus the leaf card change).** The highway forest is about 45% of that venue's GPU frame at 5120x1440: off-screen, the same 27 s of Kickstart My Heart ran 19.4 ms a frame with it and 10.7 without (that rig reads about twice the desktop's milliseconds, so read the ratio). RenderDoc's counters on two frames say what it is made of, and it was not what I expected:

- **Triangles.** The main view drew 6.6 to 6.8 million a pass, twice (depth prepass, then colour): 2.2 to 2.5 million leaf cards, 1.9 to 2.6 million bark and 1.7 to 2.6 million of everything else in the venue. The bark shows on about a quarter of a million pixels. The 57 trees and bushes drawn at full detail (within about 20 m of the camera) carry well over a third of the forest's.
- **Leaf-card overdraw.** The depth prepass rasterized 119 to 141 million leaf fragments to keep 12 to 14 million. Two thirds of them were the undergrowth's bushes, which `tree()`'s fuller crown had made 80 cards deep. 96% came from the two nearest levels of detail, which is why coarser levels on the far rows gain nothing: with every tree beyond 60 m removed the frame did not move, and beyond 40 m it fell 9%.
- **What was changed.** The engine cuts leaf cards to their pictures (`Engine/Docs/MitchTree.md` → Leaf cards), and the bush has 8 cards a stem instead of 18 (`_brush` in `Tools/Venues/story_afterlife_art.py`). Leaf fragments in the prepass went to 66 and 64 million (53% and 46% fewer), triangles down 7 to 8%. Over five paired off-screen runs the prepass's GPU time fell 27% (3.67 to 2.69 ms on that rig, in every pair) and the frame's about 3% (25.8 to 25.0), which those runs cannot tell from their own noise (the desktop was in use).
- **What that says.** Overdraw was the visible waste and the cheap one: on this GPU a fragment of the depth-only pass costs a twentieth to a fortieth of a triangle. The forest's frame time is in its triangles and in lighting the pixels it covers, and both are decided close to the camera.

What would move it, largest first:

1. **Resolution.** Taking every tree out is 45% of the frame; everything measured about their geometry (the overdraw above, and item 2) comes to under 10%. The rest is pixels: lighting foliage where there was dark sky, and the full-screen passes. I have not split that further. A desktop run at render scale 0.5 was 6.1 ms a frame where full scale was 9 to 10 (taken part way through the 2026-11-30 engine pass, so before its last GPU fixes). The engine's dynamic resolution would hold whatever scale meets a target, but its target is fixed at 16.6 ms (`Camera::DynamicTargetMs`), so on this GPU it never engages: aiming it at the display's refresh is the engine change to make.
2. **Levels of detail one step sooner.** `--lod-bias 0.5` (the same as `Transition` 2.4 in `_forest_lods`) halves the main view's triangles, 6.3 to 3.1 million a pass: the prepass and the colour pass each took about 20% less GPU time and the frame about 5% (three paired runs). A still of the closest shot in that stretch (bushes at the frame's edges) is hard to tell from the one before. Not looked at in motion, where the switch between levels 1 and 2 would come at twice the size on screen.
3. **Bark.** About half the forest's triangles, on a quarter of a million pixels; the full-detail bark of the 57 nearest trees and bushes alone is 13 to 24% of all the triangles the main view draws. Item 2 removes most of that; the engine-side fixes are in `Engine/Docs/State-of-the-Engine.md` (theme F).

What the game itself does that costs the most, in the order I would take it:

1. **The highway forest moves the world past the stage.** The `Trees`, `Poles`, `Dashes` and `Bridges` sequences scroll about 7,700 of the scene's 7,965 transforms every frame, so nothing in it is ever at rest for the renderer: every tree's draw data, shadow caster and GPU cull record is updated every frame, and the shadow cascades can never be reused. The engine now makes each of those updates cheap, but the cheapest tree is one that didn't move. Moving the truck, band and cameras down a road that stands still (and recycling scenery behind them) would take render preparation in that venue to near nothing. It is a content change to `story_afterlife_art.py` and every shot in the venue, so it wants eyes on it.
2. **The crowd.** Every posed figure writes five transforms a frame and every mob figure one, about 3,200 transforms resolved and 7,800 mesh commands touched a frame in the arena, and every piece casts shadows. Cheapest first: no shadows from the mob (it is over an eighth of all casters, so the caster list is rebuilt every frame); a frame-rate independent stride for the far rows; then posing the mob in the vertex shader from per-instance data so its transforms never move.
3. **Materials that change every frame.** About 122 material revisions a frame from the stage's lenses and LED pieces mean the renderer can never skip its material checks during a song. Quantising the levels (most frames would then change nothing) is a small change; a per-instance emissive beside `Mesh::InstanceData` in the engine is the proper one.
4. **The HUD is set wholesale every frame**: about 85 model writes and 25 formatted strings a frame whether or not anything changed. A dirty flag from `ApplyJudgement` covers most of it.
5. **Note gems are created and destroyed per note** through the prefab path. A pool per gem type removes the spikes on dense charts.
6. **Menu**: `TrackRadioUtils::UpdateModel` builds a `Path` (a filesystem stat) every frame, `Hideout::NextGoal` walks the track list every frame, and the room speaker makes about 33 FMOD calls a frame with no change test.

Hitches, as against frame time (the same forest capture, traced frame by frame):

- **The first judgement of a song cost a frame**: the HUD's outlined text built its glyph textures the first time it showed. Fixed in the engine (text warm-up; [UI-and-Menus.md](UI-and-Menus.md) → HUD text and the first frame it shows). Story captions with characters outside ASCII can still do it once each.
- **Every camera cut in the forest cost about 25 frames of extra main-thread work**: some 3,100 tree parts cross-faded their level of detail at once, each drawn on its own. The engine now snaps levels on a cut (`Engine/Docs/Rendering-Pipeline.md` → LOD crossfade); trees wrapping round their loop did the same and snap too.
- **After any hitch, frames could start in pairs for most of a second** (3 ms, 17 ms, 3 ms... at an unchanged frame rate): the engine's frame pacer planned from a stale time. Fixed (`Engine/Docs/Rendering-Pipeline.md` → Frame pacing, The turn).
- With those three gone the longest frame of the 14 s capture is 5.5 ms of main-thread work against a median 3.1-3.3.

Traps found on the way:

- `Transform::SetScale` ignores a zero scale. `StageLights::UpdateLasers` relied on it to hide the laser bars (fixed: they are deactivated). `NoteHighwayCore::HideNote`, its beat lines and `GuitarHighway` still call `SetScale( 0 )` for "gone this frame"; it does nothing, and they are only right because the world deletes the entity before the frame is drawn.
- On Direct3D the engine's volumetric fog falls back to its slow path (`Engine/Docs/State-of-the-Engine.md`, theme F). Every venue forces 64 fog steps, so a Windows build should be measured before anything else is tuned there.

## 9. Campaign unlocks and records: what nobody has verified by eye, ear or kit (DRU-93, 2026-12-02)

Epic DRU-93 (2026-11-27 to 2026-12-02: per-song campaign unlocks, the crowd meter, song practice, the record collection, the rooms' record displays and the COLLECTION station) was checked with unit tests, autoplay and headless lavapipe stills and xdotool runs. None of the following has been seen, heard or played by a person:

- **The crowd meter under real hands.** No campaign song has been played on a kit against it. The per-set tuning came from simulated players, so whether set 1 is forgiving and set 13 fair is a guess, and so is whether Relaxed is the right size of help.
- **The fail.** The 1.8 s tape-stop wind-down has not been heard, and the venue has no reaction of its own to a fail. The meter's strip has been seen only in stills, without a venue behind it and never beside a guitarist's highway.
- **In-song menus on the kit (DRU-129).** The pause menu, practice panel and results are `nav-scope` lists walked by Up, Down, Accept and Back in editor flows; never driven by a real kit.
- **The results after a campaign song.** BEATEN / NOT ENOUGH / FAILED, PRACTISE IT focused first and the screen's scroll when it is taller than the window have not been driven with a pad or the kit.
- **Slowed practice audio.** Neither pitch-corrected nor lowered playback has been heard, at any speed; the practice panel was driven headless with keys and clicks only.
- **The locks in the menus.** LOCKED rows, LISTEN, RADIO ONLY, the next-up PRACTISE and the radio widget's lock line have not been clicked through by a person; the gig board's song lines and their PRACTISE buttons have not been reached with a pad or the kit.
- **The collection's announcements.** "New tape", "pressed to vinyl" and "Gold pressing" lines on the results screen and in the hideout's notice have not been looked at.
- **The records in motion.** The library's record sliding out and being held up, and the studio's turntable spinning, have only been seen as stills.
- **Covers on a real GPU.** Every room's displays (up to 240 covers a display, 512-texel covers on the walls) and the station's cover grid were seen on lavapipe only; their memory and frame cost on hardware is unmeasured.
- **The COLLECTION station's navigation.** Walking the covers with a gamepad's dpad or the kit's toms, and its buttons with the snare, was tried only through xdotool on the test room.
- **ON THE RADIO and the whole-library radio** (every song but stand-ins, since 2026-12-09) have not been heard over a session.
- **An old profile.** The version 1 → 2 → 3 migration has met unit-test JSON and one hand-written version 1 file (DRU-105, headless), not a real player's file from before 2026-11-27.
- **What DRU-105's pass did see (2026-12-02, Debug build, lavapipe, autoplay and xdotool):** set 1 beaten song by song from a fresh profile with the locks opening in order and set 2 booked; a forced fail offering PRACTISE IT with the walk-out section preselected, practice leaving the profile byte-identical and returning to the hideout; a hand-written version 1 profile migrating with nothing re-locked; a locked library song refused and LISTEN putting it on the radio; the new F2 campaign and records rows and the F8 *Empty the meter* button. All of it silent and in stills.
- **A failed run's results read oddly.** After a fail the big score and the Accuracy row are the run so far (32700 and 100.0% in a debug-emptied run), while the line under them and the profile say score 0 and the chart accuracy (8.6%). Nobody has decided which a player should see.

## 10. The four-pad front end: what nobody has verified by eye, ear or kit (DRU-114, 2026-12-12)

**Changed 2026-12-13:** Mitch found the category list took the fun out of the front end. The labels over the props are the menu again (walked by the kit in one fixed order), and the settings panel, the in-song Options, the slot machine and the gig board have their earlier look back with the kit's navigation kept (`Docs/UI-and-Menus.md` → The front-end menu, Settings panel). That pass was checked with Basement stills on lavapipe and the editor flows; the list below still holds, with the two entries marked.

Epic DRU-114 (the fixed category list over the hideout, since undone, every page as lists the kit's four pads work, the four rooms re-dressed into one zone per category) was checked with unit tests (1267 cases), ten editor flows driven with Up, Down, Accept and Back alone (`Assets/Scenes/Tests/*.edscript`: the menu, the band panels, settings, the Drum Kit section, the slot cabinet, a gig's results, lessons, the pause menu, the practice panel, the in-song options), real-key runs through xdotool, one virtual ALSA kit run (top menu to SETTINGS > DRUM KIT, a pad bound, a bind timed out, out by the crash), and GPU stills of every zone in every room by day and night at 16:9 and 32:9. None of the following has been seen, heard or played by a person:

- **A real kit anywhere in the menus.** Crosstalk and double triggers while stepping quickly through a list; the 70 ms same-strike window and the 1.5 s take-over quiet on the results screen; whether two snare hits to play a library song feels right; grabbing a value (a slider, the bet, a look) and letting it go with the crash.
- **Binding from the kit under real hands.** The 0.2 s settle and the 5 s time-out; crosstalk while a bind is armed; rebinding one of the navigation pads (snare, a tom, a crash) and then navigating with it.
- **The camera while walking the labels** (2026-12-13). The view turns 30% of the way toward the focused label's prop; only stills of it exist. Whether the turn feels good, too much or too little as the toms step round the room, and whether labels held at the screen's edge read, is unwatched. Thirteen labels in one room have been seen in the Basement only: the Garage, the Rehearsal space, the Studio and 32:9 have no still of the new menu.
- **The rooms with a hired band.** Members sitting in the lounge are large figures in the lower right of the COLLECTION and BAND views (Basement, Garage, Rehearsal space). The Studio's zone eyes sit up to 81 cm from the overview's.
- **Pages never pressed through.** Nothing that starts a song from a panel (PLAY THIS SONG, PLAY IT, PRACTISE IT, a gig song's PLAY); taking an audition candidate; the side gigs' rows; a store download and its progress row; the store's and the library's REMOVE confirms; server TEST and REMOVE; the calibration results; a gig's NEXT SONG and PRACTISE IT rows.
- **The mouse.** Row clicks, double-clicks, the labels over the props, the settings panel's sliders and chips, and the gig board's per-song buttons were built and not clicked through.
- **A gamepad and the guitar controller.** They share the kit's path (`InjectUiNav`) and were exercised only through the editor's injected presses.
- **Long lists.** The practice panel with many sections (START and BACK below the fold), the gig board late in a campaign, a store catalogue of hundreds.
- **Text entry.** Names, the library's search and a server's address still take a keyboard; ROLL A NAME and JUMP TO stand in for the kit.
- **Windows and macOS.** Nothing here was compiled outside Linux.
