# Game Architecture

> Verified against game commit 1714270, 2026-07-10. Engine submodule at 047f57b8.
>
> Updated 2026-11-17 against the working tree (the Linear ticket pass, DRU-14 to DRU-54, on game commit 4f29840; engine submodule at c5bb6135): the `DLCServers` and `PracticeTempos` settings rows. The rest is as last verified.

How Drumsmith hangs off MitchEngine: the entry point, what gets registered, how scenes and events wire the game flow together, the global singletons, and the settings file. For the engine side of everything here (frame loop, ECS, events), see `Engine/Docs/Architecture.md`, `Engine/Docs/ECS.md`, and `Engine/Docs/Jobs-and-Events.md`.

## Overview

Drumsmith is almost entirely data plus cores/components driven by the engine loop. The `GameApp` subclass is deliberately empty except for loading the first scene; all real behavior lives in:

- **Scene-loaded cores** (`NoteHighwayCore`, `VocalsTestCore`, `MenuCore`) declared in `.lvl` files, ticked only while the world runs.
- **UI controller components** (plain components ticked by `MenuCore`) that drive the RmlUi menu pages through view models (`Docs/UI-and-Menus.md`).
- **Global singletons** for settings, track data, MIDI, and menu music.

Navigation between menus and gameplay is done by loading whole scenes; the handoff of "which track to play" rides on a queued `LoadSceneEvent` callback.

## Key Files

| Path | Role |
|------|------|
| `Game_EntryPoint/Source/main.cpp` | `ME_APPLICATION_MAIN(GameApp)` — defines `main()`, includes `ComponentRegistry.h` |
| `Game/Source/GameApp.cpp` | `Game` subclass; `OnInitialize` loads `Assets/MainMenu.lvl`, everything else is empty |
| `Game/Source/ComponentRegistry.h` | Umbrella header whose includes pull in every `ME_REGISTER_*` macro |
| `Game/Source/Events/GameEvents.h` | The four game events (see below) |
| `Game/Source/Config/GameSettings.h` | Settings singleton persisted to `Settings.json` at the working directory |
| `Game/Source/Config/PlayerProfile.h` | The player's record (song bests, lesson results, hideout progress) persisted to `Profile.json` |
| `Game.sharpmake.cs` | Game project + solution definition; rtmidi/midifile linkage, FMOD/dotnet paths |
| `Assets/Config/Engine.cfg` | Engine window/scene config (see `Engine/Docs/Platform-Window-Input-Config.md`) |

## How It Works

### Entry point and registration

`Game_EntryPoint/Source/main.cpp` is eight lines: it includes `ComponentRegistry.h` (which transitively includes every game component/core header so their registration macros run) and expands `ME_APPLICATION_MAIN(GameApp)`. `GameApp::OnInitialize` calls `Engine::LoadScene("Assets/MainMenu.lvl")`; `OnStart`/`OnUpdate`/`OnEnd`/`PreRender`/`PostRender` are all empty.

Registered game types:

| Type | Macro | Registered as |
|------|-------|---------------|
| `MainMenuController`, `DLCMenuController`, `TrackListMenuController`, `TrackStatsMenuController`, `InGameMenuController`, `VocalsTestComponent` | `ME_REGISTER_COMPONENT` | UI controller components (each paired with the engine's `UIDocument`; the main menu's scene also holds the song library's pair) |
| `NoteTrigger` | `ME_REGISTER_COMPONENT_FOLDER(NoteTrigger, "Game")` | Per-note timing data component |
| `NoteHighwayCore`, `VocalsTestCore`, `MenuCore` | `ME_REGISTER_CORE` | Scene-loaded cores (`MenuCore` ticks the menu controllers; every menu scene declares it) |
| `TrackEditor`, `PadBindingWidget` | `ME_REGISTER_EDITOR_WIDGET` | Havana editor widgets (`ME_EDITOR` builds only) |

### Scenes and game flow

Scenes in `Assets/`: `MainMenu.lvl`, `DLC.lvl`, `TrackList.lvl` (the main menu's scene started at the song library; opening the library from the menu loads nothing), `Example.lvl` (the gameplay scene — note highway lanes + `NoteHighwayCore`), `TrackStats.lvl`, `Vocals.lvl`. UI pages navigate with the engine's inline actions (`onclick="load-scene:Assets/TrackList.lvl"`, `quit`), which queue a `LoadSceneEvent`, or the controllers queue one themselves.

Starting a song is a two-step handoff in `TrackListMenuController::PlayTrack` (and `DLCMenuController::PlayInstalled` for an installed catalogue song):

1. Configure a `LoadSceneEvent` for `Assets/Example.lvl`, including its `Callback`, then call `Queue()`. Queuing copies the fully configured event for next-frame delivery.
2. When the scene has loaded, the callback fires `LaunchPlayTrackEvent` (synchronously, main thread), which the freshly created `NoteHighwayCore` — registered as a receiver in `OnAddedToWorld` — handles by calling `SetupTrack`.

```mermaid
flowchart LR
    MM[MainMenu.lvl] -->|load-scene action| DLC[DLC.lvl / TrackList.lvl]
    DLC -->|Queue LoadSceneEvent + Callback| GP[Example.lvl]
    GP -->|Callback fires LaunchPlayTrackEvent| NHC[NoteHighwayCore SetupTrack]
    DLC -->|stats event| TS[TrackStats.lvl]
    GP -->|InGameMenu Pause and Resume events| NHC
    DLC -->|EditTrackEvent| TE[TrackEditor widget]
```

### Game events

All four game events (`Game/Source/Events/GameEvents.h`) dispatch synchronously on the main thread through typed handlers — see `Engine/Docs/Jobs-and-Events.md` for the rulebook. `TrackEditor` uses `Listen<T>` with automatic deregistration on destruction. `NoteHighwayCore` owns scoped `EventSubscription` objects while it belongs to a world and resets them in `OnRemovedFromWorld`.

| Event | Payload | Fired by | Received by |
|-------|---------|----------|-------------|
| `LaunchPlayTrackEvent` | `TrackID`, `TrackIndex`, `Callback` | `TrackListMenuController::PlayTrack`, `DLCMenuController::PlayInstalled` (via `LoadSceneEvent` callback) | `NoteHighwayCore` launch subscription → `SetupTrack` |
| `InGamePauseCurrentTrack` | — | `InGameMenuController::SetPaused` (Escape or the Resume button) | `NoteHighwayCore` → `AudioPack::Pause`, stops ticking |
| `InGameResumeCurrentTrack` | — | `InGameMenuController::SetPaused` | `NoteHighwayCore` → `AudioPack::Resume` |
| `EditTrackEvent` | `FileName` (the track title) | `DLCMenuController` (`edit` event, editor builds) | `TrackEditor` typed listener (`ME_EDITOR` only) |

Only the `TrackIndex` field of `LaunchPlayTrackEvent` is consumed (the launch subscription indexes `TrackDatabase::m_trackList.m_tracks` with it); `TrackID` and `Callback` are set by senders but unused by the receiver.

### Global singletons

All are `ME_SINGLETON_DEFINITION`, lazily constructed on first `GetInstance()`, main-thread only:

| Singleton | Location | Owns |
|-----------|----------|------|
| `GameSettings` | `Game/Source/Config/GameSettings.h` | User settings, `Settings.json` persistence |
| `PlayerProfile` | `Game/Source/Config/PlayerProfile.h` | What the player has done, `Profile.json` persistence |
| `TrackDatabase` | `Game/Source/CoreGame/TrackList.h` | The scanned track list, sort/filter state — see `Docs/Songs-and-DLC.md` |
| `CustomTrackDefineTest` | `Game/Source/CoreGame/CustomTrackDefineTest.h` | `song.ini` / `.chart` / `notes.mid` parsing — see `Docs/Songs-and-DLC.md` |
| `PadMappingStorage` | `Game/Source/Editor/PadBindings.h` | Keyboard/MIDI pad bindings — see `Docs/MIDI-and-Pads.md` |
| `MidiDevice` | `Game/Source/Midi/MidiDevice.h` | The RtMidi input port — see `Docs/MIDI-and-Pads.md` |
| `TrackRadio` | `Game/Source/Global/TrackRadio.h` | Menu background music — see `Docs/Audio.md` |

### Settings

`GameSettings` loads `Settings.json` from the working directory in its constructor (creating it via `Save()` if missing). Fields, and who actually reads/writes them:

| Field | JSON key | Written by | Read by |
|-------|----------|------------|---------|
| `RadioVolume` | `RadioVolume` | `MainMenuController::ApplySettings` (slider, applied live) | `TrackRadio` (applied to the radio `AudioPack` when a track starts playing) |
| `DLCServers` (`DLCURL` is the first, kept for old files) | `DLCServers`, `DLCURL` | `MainMenuController` (Settings > Songs: add, remove; each can be tested) | `DLCMenuController` (indexes, art, previews and song downloads) |
| `Metronome` | `Metronome` | `MainMenuController` (`metronome` event), `InGameMenuController` (pause options) | `NoteHighwayCore::UpdateMetronome` (`Docs/Audio.md` → Metronome) |
| `PracticeTempos` | `PracticeTempos` | `PracticeMenuController::StartLesson` | `PracticeMenuController::SelectLesson` (the tempo a lesson opens at) |
| `PreferredMidiDevice` | `Device` | `MainMenuController::ApplySettings` (device choice buttons) | `NoteHighwayCore::OnAddedToWorld` → `MidiDevice::OpenMidiDevice` |
| `AudioLatency` | `AudioLatency` | `MainMenuController::ApplySettings`, `InGameMenuController` (pause options, or the calibration's result) | `NoteHighwayCore::JudgeTimeMs` |
| `VideoLatency` | `VideoLatency` | `MainMenuController::ApplySettings` (slider), `InGameMenuController` (slider, or the calibration's result) | `NoteHighwayCore::VisualTimeMs` |

Persistence is explicit: nothing auto-saves; Save Settings, Back and Escape on the settings panel (and Back in the pause options) call `GameSettings::Save()`. Hit-detection timing uses a hardcoded offset instead of these fields — see `Docs/Latency-and-Responsiveness.md`.

### Player profile

`PlayerProfile` keeps the player's record, apart from the settings: each song's bests by song folder (`TrackDatabase::FavoriteKey`), each practice lesson's results by lesson id, and the hideout's progress (`HideoutTier`, `SeenTier`, `BandName`, `CompletedGigs`, `UnlockedItems`, `Notices`, `NewItems`; `Docs/Hideout-and-Progression.md`), and the songs finished most recently (`RecentSongs`, the last twelve). It reads `Profile.json` from the working directory in its constructor (`--profile <file>` names another, for tests and captures) and writes it on every `RecordSong` / `RecordLesson`, through a `.tmp` file renamed over the old one, so a crash mid-write keeps the old file. A file that isn't valid JSON is copied to `Profile.json.bad` and the profile starts empty. `Profile.json` is gitignored.

**The file's format and its versions.** `Profile.json` carries a `Version`; `ToJson` writes `PlayerProfile::kVersion` (6). Its keys: `Songs` (by song key: `Plays`, `BestScore`, `BestAccuracy`, `BestCombo`, `FullCombo`, `LastPlayed`), `Lessons` (by lesson id: `Plays`, `BestAccuracy`, `BestBpm`, `Passed`), `Story` (by set id: `Banked`, `Beaten`, `Passed`), `HideoutTier`, `SeenTier`, `BandName`, `CompletedGigs`, `BandMembers`, `MemberLooks` (by candidate id: `Name`, `Body`, `Skin`, `Attachments`, each only when changed; `Docs/Hideout-and-Progression.md` → The band's looks), `PlayerLook` (the player's drummer, the same fields), `UnlockedItems`, `Notices`, `NewItems`, `RecentSongs`, and the band fund (`Funds`, `FundsEarned`, `FundsLog`, `Slots`). A key the build doesn't know is ignored on load and not written back; a missing one takes its default.

- **Version 2** added `Beaten` to each story record (a flag per song, beside `Banked`, the best accuracy per song with -1 for none) and `LastPlayed` to each song record (seconds since the Unix epoch, UTC; 0 for not known). `RecordSong( key, result )` stamps `PlayerProfile::NowUtc()`; `RecordSong( key, result, playedAt )` stamps the time given (tests) even when it is earlier than the stamp, and 0 or less leaves the stamp alone. A `LastPlayed` that isn't a JSON integer of 0 or more reads as 0. `Banked` and `Beaten` are written at the same length, and a file where they differ loads with the shorter one padded (not banked, not beaten).
- **Version 3** added `MemberLooks` and `PlayerLook`, the looks and names the player gave the band and themselves (a profile without `PlayerLook` reads as unchanged). Its step (2 → 3) writes an empty object where there is none: no older profile changed anyone, so every member is the candidate as they came.
- **Version 4** added `Versions` to each song record (each chart's bests for a song with several; `Docs/Songs-and-DLC.md` → Chart versions). Its step writes nothing.
- **Version 5** added the band fund: `Funds`, `FundsEarned`, `FundsLog` and `Slots`, the slot machine's record (`Docs/Hideout-and-Progression.md` → The band fund, The slot machine). Its step (4 → 5) pays a profile with no `Funds` for the songs it has played and queues a notice saying so. A `Funds` that isn't a number of 0 or more reads as the starting $50.
- **Version 6** updates the five-song records for `s13-event-horizon`. A completed run keeps its pass and its first three bests. The migration assumes Contact occupied the fifth slot in a version 5 file and the fourth slot in earlier files. The old files store positions without titles, so saves carried across the earlier reorder can be ambiguous. Removing the retired slot leaves four entries. The new fifth slot gains a best when the player completes the new set. Song records in `Songs` are keyed by folder and stay intact.
- **Migration.** `FromJson` reads the file's `Version` (none, or not a number of 1 or more: version 1) and runs the steps in `kMigrations` (`PlayerProfile.cpp`) in order on a copy of the JSON, one a version, before anything is read. A new format means raising `kVersion`, writing one step and adding it to the end of that list. The 1 → 2 step marks every banked story song beaten whatever its accuracy (`V1BankedCountsAsBeaten`, the one place that rule lives) and leaves `Banked` and `Passed` alone; a song with no `LastPlayed` reads as 0. Loading doesn't write: the file becomes the current version at the next save. `LoadedVersion()` is the version the last load found.
- **A file from a newer build** (`Version` above `kVersion`) is read for the keys this build knows, with no migration. Saving it would drop whatever the newer build added, so on load the file is first copied beside itself as `Profile.json.v<version>`, and from then on it is saved in this build's format. A copy is never written over: when that name already holds a different file the copy is `.v<version>.1`, then `.2` and so on, and a file identical to an existing copy isn't copied again. If the copy can't be made (or the name is taken by something that isn't a file), nothing is saved for the run and the file is left as it was. Both cases log a line. Going back to the newer build afterwards, it finds this build's version and runs its own migration step again: the keys that step added are gone and are derived again, so a step that changes a key older builds keep must be safe to apply twice. The same happens to a version 2 file opened by a build from before version 2, which never read `Version` and makes no copy: it saves version 1 without `Beaten`, and back on this build every banked song is beaten again.

`NoteHighwayCore::RecordResult` records a run when the song finishes (`SongState::Finished`). A song keeps its plays, best score, best accuracy, best combo and whether it was ever full-comboed (no misses, combo over every note); each best is kept on its own. A lesson keeps its plays, best accuracy, the fastest tempo it was played at the pass accuracy, and whether it passed (`Docs/Practice.md` → Passing). These runs aren't recorded: the calibration, autoplay (unless `--record-autoplay`), no-fail, and a run that seeked forward more than a second (`m_skippedAhead`). What was recorded shows on the results screen as two lines, `result_news` (a full combo, a new best, a lesson passed, or what passing takes) and `result_bests`.

### Build wiring (game side)

`SharpGameProject` in `Game.sharpmake.cs` extends the engine's `BaseGameProject` and adds the game-only third-party deps:

- Include paths: `ThirdParty/rtmidi`, `ThirdParty/midifile/include`, `ThirdParty/USB-MIDI/include`.
- **All four platforms link `rtmidi` and `midifile`** (Win64/UWP add `winmm.lib`; Win64 adds `winhttp.lib`; macOS adds `curl`; Linux adds `libasound.so` + `libcurl.so`). The Win64-only MIDI *gameplay* gate is a source-level `#if`, not a build limitation — see `Docs/MIDI-and-Pads.md`.
- `SharpGameSolution` sets machine-specific `Globals.FMOD_*_Dir` / `Globals.DOTNET_Win64_Dir` paths and enables `IsPhysicsEnabled3D`.

The menu pages are plain `.rml`/`.rcss` files under `Assets/UI/` with no build step — see `Docs/UI-and-Menus.md`. The full project graph lives in `Docs/SharpmakeDependencies.md`; engine-side flags and generators in `Engine/Docs/Build-System.md`.

## Caveats & Fragility

- **The `LaunchPlayTrackEvent` handoff depends on receiver timing.** `NoteHighwayCore` only receives the event because scene-core creation (`OnAddedToWorld` registration) happens during `LoadSceneEvent` processing, before the load callback runs. If the callback ever fires before the new scene's cores register, the event is silently lost — `EventManager` has no delivery guarantee for unregistered receivers.
- **Queued scene loads snapshot their callback.** Finish configuring the scene path and callback before calling `Queue()`; later changes to the local event are not delivered.
- **`GameSettings` writes are not transactional.** Settings mutate immediately on each JS setter, but persist only when the UI calls `SaveSettings`. A crash loses changes; there is no cancel/revert path.
- **`AudioLatency`/`VideoLatency` are write-only.** The UI, the singleton, and the JSON file all carry them; no gameplay code reads them.
- **`GameApp` has no shutdown logic**, and the engine itself does no core teardown on exit (see `Engine/Docs/Architecture.md`) — singletons and open MIDI ports are reclaimed by process exit, not by code.
- **`Assets/Config/Engine.cfg` carries two titles**: a root-level `"Title": "Drumsmith"` and `Window.Title: "MitchEngine"`. `EngineConfig::OnLoadConfig` (`Engine/Source/Config/EngineConfig.cpp`) reads only the `Window.Title` sub-key, so the window is titled "MitchEngine" and the root key is dead data.

## Related Docs

- `Docs/Gameplay-Note-Highway.md` — what `NoteHighwayCore` does with `LaunchPlayTrackEvent`
- `Docs/Songs-and-DLC.md` — `TrackDatabase` and content formats
- `Docs/MIDI-and-Pads.md`, `Docs/Audio.md`, `Docs/UI-and-Menus.md` — the subsystems referenced above
- `Docs/Latency-and-Responsiveness.md` — why the unused latency settings matter
- `Engine/Docs/Architecture.md` — the frame loop that drives all of this
