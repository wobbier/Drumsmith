# MIDI and Pads

> Verified against game commit 1714270, 2026-07-10. Engine submodule at 047f57b8.
>
> Updated 2026-11-29 against the working tree (on game commit 63e7ea2): menus from the kit (`DrumMenuNav`). Tried with a virtual ALSA kit in headless runs (hideout, settings, library, pause menu); the results screen and a real kit not yet.
>
> Updated 2026-11-17 against the working tree (the Linear ticket pass, DRU-14 to DRU-54, on game commit 4f29840; engine submodule at c5bb6135): hot-plug, device matching, rebinding in the game and the caveats. The rest is as last verified.

How drum hits get from hardware into the game: the `MidiDevice` RtMidi wrapper, the `PadId`/`PadMappingStorage` binding layer, and where each is consumed.

## Overview

Drumsmith reads MIDI input through an **RtMidi callback**: RtMidi's thread stamps each message with its arrival time (`steady_clock`) and pushes it onto a locked queue in `MidiDevice`; `MidiDevice::PumpMessages()` hands the main thread everything that arrived in the last second. A hit becomes gameplay input via two mappings: the MIDI note number → `PadId` binding in `PadMappingStorage`, and the `PadId` → lane-name mapping in `PadUtils` that ties into note data and scene lane entities. Keyboard input is a parallel path through the engine's `Input` (see `Engine/Docs/Platform-Window-Input-Config.md`), bound per pad alongside the MIDI note.

## Key Files

| Path | Role |
|------|------|
| `Game/Source/Midi/MidiDevice.h` | RtMidi singleton wrapper: enumerate/open/close/pump |
| `Game/Source/Editor/PadBindings.h` | `PadId` enum, `PadUtils` mappings, `PadDefinition`, `PadMappingStorage` — **runtime code despite living under `Editor/`** |
| `Game/Source/Editor/PadBindings.cpp` | `PadBindingWidget` (editor rebinding UI) + `PadMappingStorage` load |
| `Game/Source/Components/MainMenuController.cpp` | The game's own rebinding page (Settings > Drum Kit) |
| `Game/Source/Midi/DrumMenuNav.h` | The menus driven from the kit: the pad-to-action map, the filters, `BackPressed` |
| `Assets/Config/PadMappings.json` | Persisted bindings (`PadMap` array of `{ID, NAME, KB, MIDI}`) |
| `ThirdParty/rtmidi/` | RtMidi library (ALSA/CoreMIDI/WinMM backends) |

## How It Works

### MidiDevice

The constructor creates an `RtMidiIn`, calls `RefreshDevices()` (port enumeration), sets `ignoreTypes(true, true, true)` (sysex, timing clock and active sensing are dropped) and registers the callback. `OpenMidiDevice(index)` closes any open port and opens the requested one; `OpenMidiDevice(name)` finds the device by name (exactly, else by `SameDevice`, below) and falls back to the first device. Both return false when there is nothing to open, and every entry point tolerates a missing `RtMidiIn`.

**Hot-plug.** Whatever was last asked for is the *wanted* device. `MidiDevice::Poll()`, called every frame by `MenuCore::Update` (every scene has a page), lists the ports again about once a second. When the list changed it bumps `GetGeneration()` (pages re-list their devices on a change), closes the port of an open device that has gone (`IsUnplugged()` is then true until the wanted device is open again), and opens the wanted device if it is there: when it is plugged in for the first time after the game started, plugged back in, or was standing in for by a fallback. With the wanted device absent and nothing open it opens the first device as a stand-in. `SameDevice(a, b)` compares names without the numbers the system appends (ALSA's client and port, "TD-17 MIDI 1 28:0"; WinMM's index), which change when a device is plugged in again. `InGameMenuController` pauses a song when `IsUnplugged()` turns true.

The callback (`MidiDevice::OnMessage`) keeps 3-byte messages as `MidiMessageNew{ m_status, m_data1, m_data2, m_arrival }` (the queue is capped at 4096). `PumpMessages()` swaps the queue out under the lock and drops anything older than a second, so a reader that stopped pumping (an unfocused editor window) never gets a burst of old hits. `IsOnType()` excludes velocity-0 note-ons, which are note-offs by convention.

`MidiMessageNew::IsOnType()` tests the status nibble for note-on (0x9); `m_data1` is the note number, `m_data2` the velocity (currently unused by all consumers).

### Pad bindings

`PadId` is the ten-lane drum enum: `Bass, Snare, OpenHiHat, ClosedHiHat, Crash1, HighTom, MidTom, FloorTom, Ride, Crash2`. `PadUtils` maintains **two distinct string mappings**:

- `GetPadName(PadId)` — display names (`"Bass"`, `"Snare"`, `"Crash"` for Crash1…), used in UI and `NoteTrigger::EditorLaneName`.
- `GetPadId(PadId)` ↔ `GetNewPadId(string)` — lane names (`"bass1"`, `"snare1"`, `"tom1"`, `"open_hh"`, `"crash1"`…), used in `NoteData::m_noteName`, scene lane entity lookup, and `NoteData.txt`. `GetNewPadId` asserts on unknown names and returns `PadId::COUNT`.

`GetNoteColorABGR` supplies note mesh colors; `Ride` and `Crash2` have no case and fall through to white.

`PadMappingStorage` (singleton) holds `mappedPads` — one `PadDefinition{ padId, padName, keyboardBinding, midiBinding }` per `PadId` — loaded from `Assets/Config/PadMappings.json` at first use. Unbound pads read binding 0.

### Rebinding

Pads: kick, snare, open and closed hi-hat, hi-hat pedal, two crashes, splash, china, ride, high/mid/floor tom (`PadId`; the pedal, splash and china were appended, so saved IDs are stable). Strokes (`Articulation`): normal, rim (a cymbal's edge), cross-stick, bell.

Each pad has a main MIDI note (a plain stroke) and any number of extra notes, each tagged with a stroke (`PadDefinition::extraMidi`, saved as `MIDIExtra` in `Assets/Config/PadMappings.json`). `PadMappingStorage::Resolve(note)` returns every pad and stroke a note is bound to. **Standard e-kit MIDI** (`ApplyStandardKitMidi`, a button in the widget) sets Roland-style notes most modules share:

| Pad | Main | Extra |
|-----|------|-------|
| Kick | 36 | 35 |
| Snare | 38 | 40 rim, 37 cross-stick |
| Closed / open hi-hat, pedal | 42 / 46 / 44 | 22 / 26 (edge) |
| Crash 1 / Crash 2 | 49 / 57 | 55 / 52 (edge) |
| Ride | 51 | 53 bell, 59 edge |
| High / mid / floor tom | 48 / 45 / 43 | 50 / 47 / 58 rim |

Splash and china have no standard notes (theirs clash with crash edges) and need binding by hand. Loading a mapping file without `MIDIExtra` keeps its main notes and adds the standard extras; pads missing from it get standard main notes.

**In the game:** the settings panel's Drum Kit tab (`MainMenuController`, `Docs/UI-and-Menus.md` → Settings panel) is worked from the kit like every other: Accept on the tab makes its rows the list: the MIDI devices (Accept picks one and opens it), Refresh devices, a row per pad showing its key and main note, and Use the standard e-kit MIDI notes behind a confirm (YES, REPLACE THEM / KEEP MINE). Accept on a pad's row opens its rows: BIND FROM THE KIT, BIND A KEY (takes a keyboard, and says so), CLEAR; the extra notes (rims, bells, edges) are listed under them but only editable in the editor widget or the file. A status line (`settings_status`) says what happened: "China is MIDI note 52.", "No hit in 5 seconds: China is unchanged.", "Not bound: cancelled.". The mapping is saved to `Assets/Config/PadMappings.json` when the section closes (Back or Escape).

**Binding from the kit** (DRU-124). BIND FROM THE KIT arms a bind (`Game/Source/Midi/KitBindGate.h`, tested in `KitBindGateTests.cpp`): the row turns orange and counts down ("HIT THE PAD NOW (4 s)", `kit_wait`), `DrumMenuNav::SetBindArmed( true )` takes the kit off the menus, and `MainMenuController::UpdateKitBinding` reads the queue, which it does only while armed. Hits from the first 0.2 s (`KitBindGate::kSettle`: the snare that pressed Accept, still ringing) are dropped; the next hit becomes the pad's main note and the bind ends. The crash is a pad like any other, so nothing on the kit cancels an armed bind: it times out after 5 s (`kTimeout`) and says so. Escape or a gamepad's East cancels it. When a bind ends, `DrumMenuNav::Quiet( 800 )` and the menus' own 1.5 s take-over quiet keep the binding hit's tail and any crosstalk from navigating; after that the menus follow the new binding at once (they resolve through `PadMappingStorage`), so a navigation pad bound to a new note answers to it.

**In the editor:** `PadBindingWidget` (Havana widget, `ME_EDITOR` builds) lists all pads with a keyboard-capture button (binds `Input::GetLastKeyPressed` from the editor input context) and a MIDI-capture button (pumps messages while focused and binds the first note-on's note number; it pre-pumps once when capture starts to discard stale queued hits). "Save Pad Mappings" serializes to `Assets/Config/PadMappings.json`.

### Consumption points

| Consumer | When it pumps | Platform gate |
|----------|---------------|---------------|
| `NoteHighwayCore::Update` (gameplay) | Every frame, before judging; while paused or idle too, to discard | none: every platform |
| `TrackEditor::Render` (charting/audition) | Once per UI frame, only while the editor window is focused | editor builds |
| `PadBindingWidget::Render` (capture) | While the capture button is armed | editor builds |
| `MainMenuController::UpdateKitBinding` (Settings) | Every frame while the settings panel is open: the kit page's capture and its Last hit line | none |
| `DrumMenuNav::Update` (menus from the kit) | Every frame from `MenuCore`, before the pages tick, while the menus own the kit (below) | none |

The device is opened by the first menu frame of a run (`DrumMenuNav::Update`), for gameplay in `NoteHighwayCore::OnAddedToWorld` using `GameSettings::PreferredMidiDevice`, and by the settings panel when it opens or a device is chosen. `rtmidi` links on **all** platforms (`Game.sharpmake.cs` adds it for Win64, UWP, macOS, and Linux, with ALSA via `libasound.so` on Linux). Gameplay judges each note-on at its arrival time (`Docs/Gameplay-Note-Highway.md`).

### Menus from the kit (`DrumMenuNav`)

`Game/Source/Midi/DrumMenuNav.h/.cpp`. A pad hit is one step of menu navigation, sent through the engine's `RmlUiCore::InjectUiNav` (the path a gamepad uses; `Engine/Docs/UI-RmlUi-and-ImGui.md`).

| Pad | Does |
|-----|------|
| Snare | Accept (clicks the focused button) |
| High tom / mid tom | Up / down |
| Hi-hat (open or closed) / floor tom | Left / right (tabs, sliders, choices in a row) |
| Crash 1 or 2 | Back (what Escape does on that page) |
| Kick, hi-hat pedal, ride, splash, china | Nothing |

The map is `DrumMenuNav::ActionFor`, fixed in code. Rim, cross-stick and bell notes count as their pad. A note bound to several pads counts as the first of them that does something.

- **Who owns the queue.** `MidiDevice::PumpMessages` empties the one queue, so `MenuCore` decides each frame whether the menus may read it. In a menu scene they may, except while a pad is being bound from the kit (`DrumMenuNav::SetBindArmed`, above: the next hit is the bind's); the DRUM KIT section itself is walked from the kit like any other. In the song scene they may only while the `in_game` model says `paused` or `finished`: `MenuCore` updates before `NoteHighwayCore`, so reading during play would take the song's notes. The kit cannot open the pause menu. Once paused (or on the results) it walks the pause menu, the practice panel (SPEED grabbed with the snare, high and mid tom change it, snare or crash lets go) and the results as `nav-scope` lists.
- **Filters**, all in `DrumMenuNav::Update`: of the hits read in one frame only the loudest that does something counts (crosstalk); nothing counts for 70 ms after an action (double triggers); nothing counts for 1.5 s after the menus take the kit over (the last hits of a song must not press a button on its results); a hit older than 250 ms is dropped (it waited out a scene load). There is no velocity floor.
- **Back** reaches the pages as `DrumMenuNav::BackPressed()`: the Escape key or `RmlUiCore::WasUiBackPressed()`, so a gamepad's East goes back too.
- Each action logs a `[DrumMenuNav]` line.

## How to Extend

**Add a pad**: extend `PadId` (before `COUNT`), add cases to `PadUtils::GetPadName`, `GetPadId`, `GetNewPadId`, and `GetNoteColorABGR`, add a lane entity with the matching lane name to the gameplay scene (`NoteHighwayCore::OnStart` hardcodes the lookup list — update it), and rebind/save mappings. Note lane names are the serialization schema for `NoteData.txt` — renaming one breaks existing charts.

**Bind by note number without the widget**: edit `Assets/Config/PadMappings.json` directly (`"MIDI"` is the raw note number, `"KB"` the SDL scancode-based `KeyCode`).

## Caveats & Fragility

- **One queue, several readers.** Gameplay, `TrackEditor` and `PadBindingWidget` all pump the same queue; whoever pumps first gets the messages. In the editor, a focused Track Editor and a playing game would split the hits.
- **Devices are matched by name.** Two devices with the same name can't be told apart, and `SameDevice` treats names that differ only in a trailing number as one device (two kits of one model on WinMM).
- **The device stays open across scenes.** Nothing closes it on leaving a song; `MidiDevice::Poll` is what closes a port, when its device goes.
- **Hot-plug is polled, once a second**, and has been exercised on Linux (ALSA) with a virtual device only. On macOS RtMidi's port list only refreshes while the main thread's run loop runs.
- **A stand-in device is opened when the wanted one is absent** (the first port, often "Midi Through" on Linux). It is replaced when the wanted device appears.
- **`PadBindings.h` lives under `Editor/` but is required at runtime** by `NoteHighwayCore`, `TrackList`, and `Drumset` — only the `PadBindingWidget` half is actually editor-only.
- **`MidiDevice::IsPaused` is dead state** (all uses commented out).

## Related Docs

- `Docs/Gameplay-Note-Highway.md` — the gameplay consumer and its hit-window pump pattern
- `Docs/Latency-and-Responsiveness.md` — what polling + timestamp loss cost end to end
- `Docs/Game-Architecture.md` — build wiring (rtmidi on all platforms)
- `Engine/Docs/Platform-Window-Input-Config.md` — the keyboard input path
