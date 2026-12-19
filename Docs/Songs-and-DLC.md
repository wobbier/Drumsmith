# Songs and DLC

> Verified against game commit 1714270, 2026-07-10. Engine submodule at 047f57b8.
>
> Updated 2026-11-17 against the working tree (the Linear ticket pass, DRU-14 to DRU-54, on game commit 4f29840; engine submodule at c5bb6135): the track database's tag table, removal and chart advice, the whole DLC distribution section, the start marker and F4. The rest is as last verified.
>
> Updated 2026-11-17 on game commit 69fadb1: note 102 in `PART DRUMS` is the hi-hat pedal (`ReadMidiDrumNotes`).

> Updated 2026-12-02 against the working tree: `song.ini` reads the same with Windows line endings on every platform; score-derived copies (`chartgen score`).
>
> Updated 2026-12-09 against the working tree (on game commit 6df1566): Drumsmith's stroke phrases (crash 2, splash, china, bell, cross-stick) and the flam marker, DRU-110.
>
> Updated 2026-12-03 against the working tree (on game commit 57a1da9): chart versions (one song folder, several charts), the index's `Versions`, `Tools/DLC/merge_versions.py`. Checked with unit tests, a sandbox library played headless, and the merge of the real library.

Everything about song content: the on-disk format, how charts are parsed out of Rock Band-style `notes.mid` files, the `TrackDatabase` that feeds the menus, the DLC download flow, and the in-editor track editor used to author/record charts.

## Overview

A song is a folder under `Assets/DLC/` containing audio stems, a MIDI chart, and two JSON sidecars (`TrackData.txt` metadata, `NoteData.txt` notes). At boot, `TrackDatabase` scans that directory for folders with a `TrackData.txt` and builds the in-memory track list. Songs originate either from the "Convert Custom DLC" pipeline (parsing Rock Band / Clone Hero content: `song.ini` + `notes.mid`) or from recording in the `TrackEditor` widget. A separate server-side Python script builds a `dlc_index.json` that the DLC menu fetches to offer downloads.

## Key Files

| Path | Role |
|------|------|
| `Game/Source/CoreGame/TrackList.h` | `NoteData`, `TrackData`, `TrackList`, `TrackDatabase`, sort/filter enums |
| `Game/Source/CoreGame/TrackList.cpp` | Scan, load/save, legacy conversion, sort/filter implementation |
| `Game/Source/CoreGame/CustomTrackDefineTest.h` | `song.ini` / `.chart` / MIDI parsing singleton (despite the name, this is the production parser) |
| `Game/Source/Editor/TrackEditor.h`, `Game/Source/Editor/Chart/` | The chart editor (`ME_EDITOR` builds only): see Authoring |
| `Game/Source/CoreGame/BeatGrid.h` | Beat grid math: snapping, grid lines |
| `Assets/DLC/DLCParser.py` | Server-side generator for `dlc_index.json` and `dlc_index.hash` |
| `Game/Source/CoreGame/ChartAdvice.h` | What a chart asks of the kit (the library's recommendations), and which foot plays each kick |
| `ThirdParty/midifile/` | `smf::MidiFile` MIDI parsing library |

## How It Works

### On-disk song format

`Assets/DLC/<Artist - Title>/` contains:

| File | Required | Purpose |
|------|----------|---------|
| `TrackData.txt` | yes — a folder without it is skipped by the scan | JSON metadata (schema below) |
| `NoteData.txt` | for gameplay | JSON note chart (schema below) |
| `song.ogg` | yes (referenced by `TrackFileName`) | Main mix stem |
| `crowd.ogg`, `drums.ogg`, `drums_1..4.ogg`, `guitar.ogg`, `vocals.ogg`, `rhythm.ogg`, `keys.ogg` | optional | Extra stems, loaded if present (see `Docs/Audio.md`) |
| `notes.mid` | for conversion | Rock Band-style MIDI chart with a `PART DRUMS` track |
| `song.ini` | for conversion | Rock Band/Clone Hero metadata |
| `album.png` / `album.jpg` | conversion asserts if missing | Cover art |

**`TrackData.txt` schema** (written by `TrackData::OnSaveTrackData`): `Title`, `Artist`, `Album`, `Genre`, `Year` (int), `Icon`, `AlbumArtFileName`, `DLCSource`, `NoteSpeed` (float — highway scroll scale), `Duration` (seconds, float), `BPM` (int), `TrackFileName`, `PreviewPercent` (0–1 float, radio preview start), `NoteCount`, and when set `StartTime` (seconds: the start marker, see Authoring), `Links` (`{ "Spotify": "https://...", "AppleMusic": ..., "YouTubeMusic": ... }`: the song on the streaming services, `Game/Source/UI/MusicLinks.h`) and the chart-version keys `ChartKind`, `Charter`, `DefaultVersion`, `FormerKeys` and `RetiredKeys` (Chart versions, below).

`TrackData::OnLoadTrackData` also accepts legacy keys (`SongName`, `SongArtist`, `AlbumName`), trims leading spaces off every string (the ini parser leaves them in — see Caveats), falls back to `Track.mp3` when `TrackFileName` is missing, and copies `Icon` into `m_dlcSource` when no explicit `DLCSource` exists.

**`NoteData.txt` schema** (written by `TrackData::OnSaveNoteData`): `{ "Notes": [ { "EditorLane": <int PadId>, "NoteName": "snare1", "TriggerTime": <seconds float>, "TriggerTimeMS": <uint>, "Articulation": "Rim", "Velocity": 30 } ], "Beats": [ [ <seconds>, <1 measure / 0 beat> ] ], "StarPower": [ [ <start>, <end> ] ], "DrumFills": [...], "DrumSolos": [...], "Authored": true }`. The phrase lists are omitted when empty and `Authored` unless the chart was saved from the Track Editor. `Articulation` (Rim, CrossStick, Bell) is omitted when plain and `Velocity` when 100; a kick for the second bass pedal carries `"SecondPedal": true` (`NoteData::m_secondPedal`); `Beats` is omitted without a tempo map. On save, notes are sorted by time then lane and deduplicated, and `TriggerTimeMS` is recomputed as `TriggerTime * 1000`. On load (`OnLoadNoteData`), **`NoteName` is authoritative**: the lane is derived via `PadUtils::GetNewPadId(NoteName)` and the JSON `EditorLane` value is ignored.

### The track database

`TrackDatabase` (singleton) scans `Assets/DLC/` in `Reload()` — every subdirectory containing a `TrackData.txt` becomes a `TrackData` entry, and so does every song folder inside `Assets/DLC/Story/` (story mode's stand-ins, `Docs/Hideout-and-Progression.md` → Story mode). The folders are listed through the VFS (`SongFolders`), so a mod's songs count, the campaign mod's stand-ins among them (`Docs/Hideout-and-Progression.md` → The campaign mod); each is kept as its physical folder. `RemoveTrack` and the converter still only look in the game's own `Assets/DLC` (its `NoteData.txt` is loaded lazily by `NoteHighwayCore::SetupTrack`, not at scan time). Missing audio logs `YIKES` and skips. `RegisterNewTrack` appends a single folder after a DLC download. `Rescan()` (the library's Refresh songs button) walks the same folders again (`SongFolders`) without a restart: folders not yet listed are appended, so indices already held stay good, and songs whose `TrackData.txt` is gone are dropped (the radio told first, as in `RemoveTrack`); songs already listed aren't re-read. A stand-in whose song the library also has as a real chart (the recording's Spotify link, else artist and title, as `Progression::StorySetlist` matches them) is marked `m_supersededStandIn` (`MarkStandIns`, run whenever songs come, go or are re-read) and left out of the song list, its filter counts, the radio and the record collection; story mode still finds the real chart itself, and deleting that chart lists the stand-in again. A folder still needing conversion (no `TrackData.txt`) isn't a song yet: `./import` converts, a hand-copied `notes.mid` folder needs Convert Custom DLC first. The database decides nothing about which songs can be started: that is `Progression::SongPlayable` and `TrackRadioUtils::LaunchTrack` (Verification marks, below).

`SortTracks(sort, filter)` builds `m_sortedIndices`: a filter pass on each song's `m_dlcSource` tag, then an optional sort by title/artist/year. `GatherFilterCounts` produces per-filter counts for the UI flyout. Both go through **`TrackDatabase::FilterForSource`**, the one tag table the library and the DLC catalogue share: `ds`, `rb1`–`rb4`, `rb3dlc`, `rbb`, `lrb`, `gdrb`, `gh`/`gh1`–`gh4`, `ghwt`, `ghwtdlc`, `gh5`, `gh5dlc`, matched in any case with spaces ignored. A tag nobody knows, or none, is **Other**, which is a filter like the rest. `SourceBadge` gives a filter's short badge ("RB2", "GH5", "DS"). The UI consumes indices via the menu controllers (`Docs/UI-and-Menus.md`).

`RemoveTrack(index)` deletes a song: its folder directly under `Assets/DLC/` (only a folder that holds a `TrackData.txt`), its favorite, and its entry, so every index after it moves down one. The radio is told first (`TrackRadio::OnTrackRemoved`) so it lets go of the files and keeps pointing at the right song. `ReloadTrack(index)` reads a song's `TrackData.txt` again after a DLC update replaced its files.

`ChartAdvice::For(track)` is what the library's details panel shows under a song: a double bass pedal recommendation (eight or more kicks for the second pedal, by the highway's own rule, `Docs/Gameplay-Note-Highway.md`), kit pieces beyond a basic kit (second crash, splash, china, hi-hat pedal) and techniques charted (open hi-hat, rimshots, cross-stick, bell). It reads the song's `NoteData.txt` into a copy the first time and keeps the answer on the track for the session; nothing is saved.

`TrackList` inherits the engine's `ConfigFile` pointed at a `TrackDatabase.json` under `Assets/` (not present in the repo), but both `OnSave` and `OnLoadConfig` are empty — the file is vestigial; the directory scan is the only source of truth.

### Chart versions

A song folder is the song's primary chart (the **root**). More charts of the same song live inside it, each in `Versions/<id>/`: a converted chart of its own (`TrackData.txt`, `NoteData.txt`, `notes.mid`, `song.ini` and its record, `chartgen.json` or `score.json`) with audio only where it differs from the song's. A sheet-music chart plays the song's stems; a ChartGen chart brings its own (`song.ogg` without the drums, `drums.ogg`) at its own length. The library lists the song once.

```
Assets/DLC/Foo Fighters - Learn to Fly/     the Harmonix chart, as any song folder
    Versions/chartgen/                      TrackData.txt, NoteData.txt, notes.mid, song.ini, chartgen.json, song.ogg, drums.ogg
Assets/DLC/Foo Fighters - Everlong/
    Versions/sheetmusic/                    TrackData.txt, NoteData.txt, notes.mid, song.ini, score.json, score-report.md
```

**Loading.** `TrackData::Load` reads them (`LoadVersions`; `VersionFolders` lists every `Versions/<id>/` that holds a `TrackData.txt`, skipping dot-folders and `root`). Each version is a `TrackData` of its own held by its song (`m_versions`, shared pointers, so a version stays where it is while the library grows), which is why everything that plays a `TrackData` plays a version unchanged: `SetupTrack`, `AudioPack`, `LoadNoteData`, the beat lines and the guitar highway (the version's own `notes.mid`). `AdoptSong` gives a version its song's title, artist, album, art, links, venue and key, and the song's audio when its folder holds none. `TrackDatabase::FavoriteKey` of a version is its song's, so the record, the favourite and the campaign are the song's whichever chart plays; a song's own `Venue/` folder applies to its versions (`SongDirectory`). `VersionId()` is the folder's name, `root` for the song's own chart. `Rescan` reads a song again when its version folders changed.

**Keys** in `TrackData.txt`: `ChartKind` (`original`, `chartgen`, `sheetmusic`; when the file doesn't say, `TrackData::InferChartKind` reads the folder's marker files: `score.json`, then `chartgen.json` or `drums-merged.json`), `Charter` (song.ini's `charter` or `frets`, written by the converter) and, on a root, `DefaultVersion` (the version the song plays by default, `root` for its own chart; none: its sheet-music chart, else the root), `FormerKeys` and `RetiredKeys` (below). All are left out when empty.

**Which chart plays** (`TrackDatabase::EffectiveVersion`), in this order: a chart asked for by id or by kind (a dev chip in the library, a story set's pin, `--play-version`); the player's chart preference where the song has a chart of that kind (`GameSettings::ChartPreference`, the library's **Charts** button: song default, ChartGen, sheet music, original); the song's `DefaultVersion`; its sheet-music chart, where it has one (the drums as written come before a charter's game chart, which may move strokes to other pads: Harmonix's Kickstart My Heart has the verse's snare 8ths on the yellow tom); the root. `DefaultVersion` `root` keeps a song with a sheet-music chart on its own chart. `NoteHighwayCore::PlayChart` resolves it wherever a song starts: `LaunchPlayTrackEvent::Version` (from `TrackRadioUtils::LaunchTrack`'s third argument), `--play-track N --play-version sheetmusic`, and a continuous show's hand-off. Retry and the results' PRACTISE IT ask for the chart that was up (`NoteHighwayCore::TrackVersion`). `--highway-log`'s "playing" line names the chart and its folder. The radio, previews, the hideout's beat grid, lesson grooves and the library's chart advice use the root.

**Records.** A song has one `SongRecord`, over all its charts, with each chart's own bests in its `Versions` by version id (`PlayerProfile::RecordSongVersion`, `FindSongVersion`; profile format 4). The collection, the radio and the stats read the song's; the library's best line and the results' news are the chart's. The first chart entry of a song already played makes what it had its root's.

**Merging folders.** `Tools/DLC/merge_versions.py` turns the separate folders of one song (a charter's chart, a "(ChartGen)" one, a "(sheetmusic)" copy, the legacy folder the audio came from) into one. `--plan` groups folders by the campaign's own name rule (`MatchName`), picks the root (a charter's chart, else the generated one), and writes `.tmp/DLCMerge/plan.json` and `plan.md`: per song its versions, the folders retired and each field's winner beside the values that lost. `--apply plan.json` builds each song by copy, checks it, moves every old folder whole to `.tmp/DLCMergeBackup/<time>/` and moves the new one in; `--undo <that folder>` puts everything back. Nothing is deleted, and a plan is refused once its folders have changed. `Tools/DLC/merge_overrides.json` holds what a rule can't decide: `join` (two names for one song), `retire` (a chart to drop), `separate`, `name` and `metadata` (a field's right value). The song's `TrackData.txt` comes out with title marks and stray spaces gone, the links of every folder, a real cover over a generated placeholder, empty fields filled from the legacy folder and `NoteCount` counted from the notes. A version keeps its chart files and whatever differs from the root's byte for byte; a generated chart's cover is dropped.

A merged chart remembers the folder names it replaces. `FormerKeys` bring their records, favourites and recents to the song (`TrackDatabase::ApplyFormerKeys`: at start-up, after a rescan and after a DLC install; `PlayerProfile::RekeySongs`, `GameSettings::RekeyFavorites`), unless that folder is still a song here. `RetiredKeys` are folders whose chart was dropped: their favourite and recent entries move, their record stays where it was. On 2026-12-03 the library's 30 duplicated songs were merged this way (15 versions, 20 folders retired).

**ChartGen** places its charts as versions (`chartgen/write/versions.py`): `./score` installs to `<song>/Versions/sheetmusic`, and `chartgen --install` to `<song>/Versions/chartgen` when the library has the song (by folder name, else by artist and title), else as a song folder of its own. Neither marks the title any more.

**Not built yet.** The Track Editor opens a song's root only. The DLC page and the record collection don't list a song's charts (they start it with no version, so the preference and the default apply).

### Chart conversion (`CustomTrackDefineTest`)

`--convert-dlc` also converts each song's `Versions/<id>/` folders that hold a `notes.mid`, as charts of their own: a version needs no cover and no audio in its folder (the song's are used), and isn't added to the library's list.

Triggered by the settings-menu "Convert Custom DLC" button (or `--convert-dlc` at startup) → `TrackDatabase::ExportMidiTrackMetaData`, which walks `Assets/DLC/` for folders containing `notes.mid`. A folder that already has a `TrackData.txt` is **re-charted**: only `NoteData.txt` is rewritten from `notes.mid` (`TrackData::SaveNoteData`), keeping the metadata. A chart saved from the Track Editor (`"Authored"`) is left alone unless the conversion is forced (`--convert-dlc-force`). A folder whose conversion throws (a `TrackData.txt` that is not JSON, say) is logged (`Couldn't convert <folder>: ...`) and skipped; the rest still convert. A new folder runs:

**`.chart` songs.** The converter reads only `notes.mid`. `Tools/Story/chart_to_drumsmith.py "<folder>" [--spotify <url>] [--offset <s>]` converts a Clone Hero / Moonscraper folder (`notes.chart`) in place: `TrackData.txt` and `NoteData.txt` (the `[ExpertDrums]` gems as pro drums, with cymbal markers 66-68, accents and ghosts; the tempo map's beats; `section` events as the venue's sections and `end`), and Ogg copies of Opus stems. It applies the chart's `Offset` (check the first drum note against the drum stem). With no `song.ogg` the main track is the bass, rhythm, keys or guitar stem, since `AudioPack` loads only the drums, guitar, vocals, rhythm and crowd stems by name. Opus stems from a `notes.mid` folder need the same Ogg copies before the game converts it (`ffmpeg -i x.opus -c:a libvorbis x.ogg`).

**The main track.** `FindMainTrack` (`TrackList.cpp`) names `song.ogg`, or for a song made of stems alone the first of `bass.ogg`, `rhythm.ogg`, `keys.ogg`, `vocals.ogg`, `guitar.ogg`; `AudioPack` plays the other stems beside it. The converter uses it for a new folder, and `TrackData::OnLoadTrackData` uses it when a `TrackData.txt` names no track or one that is not there, so a folder converted before 2026-12-03 (when only `song.ogg` was named, and a stems-only song such as an Alpucat chart played nothing at all, its stems included) plays without converting again. Opus is never picked: FMOD here cannot play it.

**Guitar-only charts.** A chart with no drum part gets one from ChartGen (`~/Projects/Python/ChartGen`): `chartgen <the chart's audio>` writes a drums-only song folder, and `Tools/Story/merge_generated_drums.py "<original chart folder>" "<ChartGen folder>" "<output folder>"` (needs `mido`: run it in ChartGen's environment) merges the two into a folder for the converter. The merged `notes.mid` keeps every track and the tempo map of the original and gains ChartGen's `PART DRUMS`, each drum event at its own time in seconds on the nearest tick. A `notes.chart` original is turned into MIDI first (`PART GUITAR`, `EVENTS`, lyrics as `PART VOCALS`), since the converter reads only `notes.mid`; the `notes.chart` stays in the folder with `[ExpertDrums]`…`[EasyDrums]` added (no hi-hat pedal: the format has no note for it). A positive `delay` (song.ini) or `Offset` (notes.chart) is baked in as whole bars in front of the chart, because the game reads neither. The stems are ChartGen's (`song.ogg` without drums, `drums.ogg`), and `drums-merged.json` records the merge. It is deliberately not `chartgen.json`: `chartgen rechart` would write a drums-only chart over the folder. `--analyze` prints how the charter's notes line up with the drum hits at a range of shifts.

**Importing a downloaded chart.** `./import <zip>` in ChartGen (or `./import` alone for every zip in `Assets/_DLCIMPORT`, each deleted there once imported) unpacks a custom-song zip into its own top-level `Assets/DLC` folder, re-encodes Opus stems as Ogg, converts it with the game in a sandbox (so the rest of the library is not re-charted), checks that it loads to play and adds the story setlists' Spotify link; a saved Songsterr tab of the same song beside the zip, in the inbox or in `~/Downloads` also gets its sheet-music chart (`Versions/sheetmusic`). It refuses a folder that already exists and a `notes.chart`-only zip.

**Charts from written scores.** `./score "<song>" <saved tab>` in ChartGen (its README has the whole flow) makes a copy of a song's chart with the drum part of its `notes.mid` replaced by the notes of a Songsterr drum tab, and installs it as the song's `Versions/sheetmusic` (Chart versions, above); the song's own chart is untouched, so both can be played to compare. The tab supplies what was played and the folder's own tempo map supplies when: the copy keeps the audio, every other track and `PART DRUMS`' overdrive, fill, solo and roll phrases. Open hi-hats and rimshots arrive as Phase Shift SysEx phrases, the hi-hat pedal as note 102, the second crash, splash, china, bell and cross-stick as Drumsmith's stroke phrases and flams as note 109 (below); before 2026-12-09 those five were folded into the crash, ride and snare, and a sheet-music chart made then reads that way until `./score` runs again. The folder holds a `score.json` (which tab, where it starts, how far it agrees with the original chart) and a `score-report.md`; a tab that does not line up with the song produces only the report. Where the original chart's tempo map stops following the band (a big rock ending's placeholder tempo), `--retime-from <bar>` lays the rest of the tab on the drums ChartGen hears in the song's own stems, giving the copy a new tempo map, time signatures and `BEAT` lines from there; every other event keeps its time in seconds. The tab itself is kept beside the song's folder as `Assets/DLC/<folder>.songsterr.json`, never inside it, because `DLCParser.py` serves every file in a song folder; the game and `DLCParser.py` both skip loose files in `Assets/DLC`, and `.gitignore` keeps the tabs out of git.

1. `ConvertFromLegacy` — parses `song.ini` via `CustomTrackDefineTest::readSongMetaData` (handles UTF-8 BOM and Windows line endings on every platform, the `[song]` section in any case and trailing spaces; a blank or missing number keeps its default, and without a `song_length` the preview stays at the start; reads `name`, `artist`, `album`, `genre`, `year`, `icon`, `pro_drums` (`True` or `1`, in any case), `song_length` (ms), `preview_start_time`), requires `album.png`/`album.jpg` (`ME_ASSERT`), requires `song.ogg` (Opus is explicitly unsupported — commented out pending FMOD transcoding), and **hardcodes** `m_bpm = 180` and `m_noteSpeed = 10` (the sync-track derivation is commented out). Saves `TrackData.txt`.
2. `CustomTrackDefineTest::ParseMidi` — reads `notes.mid` with `smf::MidiFile` (`doTimeAnalysis` gives absolute seconds per event), finds the track whose name meta-event is exactly `PART DRUMS`, and converts every note-on with pitch 95–100 or 102 into a `NoteData` (`ReadMidiDrumNotes`):

| MIDI pitch | `PadId` (via `GetNoteIdFromLegacy`) |
|------------|-------------------------------------|
| 95, 96 | `Bass` (95 is the 2x-kick note: the note is marked `m_secondPedal`) |
| 97 | `Snare`; the hi-hat in a disco flip |
| 98 | `ClosedHiHat`, or `HighTom` under a 110 tom marker; `Snare` in a disco flip |
| 99 | `Ride`, or `MidTom` under a 111 tom marker |
| 100 | `Crash1`, or `FloorTom` under a 112 tom marker |
| 102 | `HiHatPedal`. Drumsmith's own note: Rock Band has none for the left foot on the hi-hat. 101 is a five-lane chart's orange gem and is not read; no bundled chart uses 102, and other games skip it. ChartGen writes it (`~/Projects/Python/ChartGen`) |

   Rock Band pro drums make yellow, blue and green cymbals unless a tom marker covers the note; a chart with no markers and no `pro_drums` in `song.ini` is read as all toms. A **disco flip** swaps red and yellow (ME-350): a `[mix <difficulty> drums<N>d]` text event on PART DRUMS starts one for that difficulty (0 Easy to 3 Expert; `N` is the drum stem layout, which isn't used), and it lasts until that difficulty's next `[mix ...]` event without the bare `d` suffix (`drums<N>`, `drums<N>easy`, or `drums<N>dnoflip`, which never swaps). Inside it the charted red gems are the hi-hat (open or the pedal under a Phase Shift hi-hat phrase) and the yellow gems the snare, tom marker or not. The four bundled charts with Expert flips (*Almost Easy*, *Always*, *Everlong*, *Crazy Train*) bear the convention out: the stage drummer's animation notes have a hi-hat stroke on every flipped red gem and a snare stroke on every flipped yellow one, 2,635 gems in all. Charts converted before this need converting again. With an `[ENABLE_CHART_DYNAMICS]` text event, velocity 1 is a ghost note and 127 an accent. The stored beat grid (`ReadMidiBeats`) is the chart's `BEAT` track when it has one with at least two beats (note 12 a downbeat, 13 any other beat; both on one tick are a downbeat), carried on past its last beat at its last spacing and last bar's length; otherwise it is laid from the tempo map and time signatures (4/4 until the first). The first tempo event is the BPM. BEAT is authored, so it can differ from the tempo map: of the 114 bundled charts with one (of 170 `notes.mid`), 80 match it exactly, 17 more put the same beats in other bars (odd bars the time signatures don't mark: *Carry On Wayward Son*, *Jessie's Girl*, *Space Oddity*), and the other 17 differ in the beats themselves: half-time feels (BEAT every other beat: *Are You Gonna Be My Girl*, *Give it All*, *Addicted*, *Welcome to the Black Parade*), double-time (*Free Bird*, *Black Hole Sun*, *I'm So Sick*), odd meters counted in other beats (*Tom Sawyer*'s x/8 bars get fewer beats than their eighths; *Bohemian Rhapsody*, *Baba O'Riley*) or beats a few ticks off the grid (*My Hero*, 3 to 6 ticks). Charts converted before this keep their tempo-map grid until they are converted again. Rock Band data has no hi-hat open/closed/pedal, rimshots, second crash, splash, china, bells or cross-sticks; those come from charting in the Track Editor, the pedal also from note 102, the hi-hat and rimshot from Phase Shift SysEx phrases, and the rest from Drumsmith's own stroke phrases (below). Those phrases are `F0 'P' 'S' 00 00 <difficulty> <code> <1 on / 0 off> F7` on PART DRUMS; Expert (3) and every-difficulty (FF) ones are read, covering their start tick up to (not including) their end tick. Code 5 (hi-hat open) and 8 (sizzle; Drumsmith has no half-open pad) make a yellow gem `OpenHiHat`, 6 makes it `HiHatPedal`, whether or not the chart is pro; 7 gives a snare the `Rim` articulation. Code meanings follow YARG.Core's `PhaseShiftSysEx`; of the bundled charts only *Here We Go Again* uses them (96 one-tick open phrases and 2 sizzles, each on one yellow gem). Returns `false` (folder skipped) when no `PART DRUMS` track exists.

   **Drumsmith's stroke phrases** (2026-12-09, DRU-110) say which cymbal a cymbal gem is and how a gem is struck, for what Rock Band has no gem for: `F0 7D 'D' 'S' <difficulty 0-3> <gem> <code> <1 on / 0 off> F7` on PART DRUMS, read for the difficulty being read. The gem is its offset from that difficulty's kick (1 red, 2 yellow, 3 blue, 4 green), so a phrase names one gem and a ride beside a crash 2 stays a ride. A phrase covers its start tick up to its end tick, as a Phase Shift one does.

   | Code | On | Makes |
   |------|----|-------|
   | 1 | a cymbal gem (yellow, blue or green) | `Crash2` |
   | 2 | a cymbal gem | `Splash` |
   | 3 | a cymbal gem | `China` |
   | 4 | a cymbal gem that is not a hi-hat | the `Bell` articulation (with 1-3 too: a china's bell) |
   | 5 | the red gem | the `CrossStick` articulation (over a Phase Shift rimshot on the same note) |

   "A cymbal gem" means one the chart reads as a cymbal: a pro chart and no tom marker over it; under a tom marker, or in a chart that is not pro, the phrase is ignored and the gem is a tom. On the yellow gem a cymbal code comes before the Phase Shift hi-hat codes. Why this encoding: the gem stays the plain Rock Band one, so Clone Hero, YARG and Rock Band play a crash 2, splash or china as a green (or blue) crash, a bell as a ride and a cross-stick as a snare; 7D is MIDI's manufacturer ID for non-commercial use, so no game reads it as anything else, where a new Phase Shift code could collide with one YARG defines later; a new gem note (the way 102 is the pedal) would hide the stroke from other games, since they skip notes they do not know; and a chart without the phrases reads exactly as before. The difficulty byte stops at 3: a SysEx data byte cannot be FF (Phase Shift's every-difficulty value is out of range; `mido` refuses to write it). `chartgen score` writes them on Expert only (`~/Projects/Python/ChartGen`, `chartgen.write.midi.STROKE_CODES`).

   **Flams.** Note 109 is Clone Hero's and YARG's flam marker (the notes on its tick are flams). The converter does not read it: a flammed note imports as one plain stroke, and the highway has no flam. `chartgen score` writes 109 over each flam a tab has, so the games that play flams get them and the data is in the file if Drumsmith ever does. The marker covers a tick, not a gem: in those games every note on that tick (a kick under a flammed snare) is marked too.

   **Easy, Medium and Hard.** `ReadMidiDrumChart` reads each difficulty the same way from its own five gems (Easy 60-64, Medium 72-76, Hard 84-88: kick, snare, yellow, blue, green), into `TrackData::m_reducedNotes` (indexed by `ChartDifficulty`); Expert stays `m_noteData`. Tom markers count for every difficulty, a SysEx phrase for its own difficulty byte (0 Easy to 3 Expert) and FF; the 2x kick (95) and the hi-hat pedal (102) are Expert's only. The reduced charts are not subsets of Expert: across the bundled charts some notes in every difficulty sit on a pad Expert doesn't have at that tick (*Jesus of Suburbia*: 209 of Easy's 1480). They are saved as `"EasyNotes"`, `"MediumNotes"`, `"HardNotes"`, compact rows `[time, pad name]` (plus the velocity when it is not 100 or the stroke not normal, plus the stroke's name), sorted by time and de-duplicated per pad per millisecond as Expert is; a list is omitted when empty, so a file converted before them loads as Expert only. `TrackData::NotesFor( difficulty )` answers a difficulty's notes, or Expert's when the chart has none for it; `HasDifficulty` says which it has. The phrases below stay Expert's. The Track Editor neither shows nor edits the reduced charts: an Expert edit leaves them as imported, and a song saved from the editor keeps them. Nothing plays a reduced chart yet: the highway plays `m_noteData`, and there is no difficulty choice in the menus. Size: *Jesus of Suburbia*'s `NoteData.txt` (3299 Expert notes; 1480 / 2071 / 2770 reduced; plus the assist samples below) went from 1,031,576 to 1,402,948 bytes; nlohmann parses it in 103 ms instead of 78 at -O0 and 8.0 instead of 6.1 ms at -O2.

   **Practice assist samples.** EVENTS notes 24, 25 and 26 are Rock Band's practice-mode assist samples, a kick, a snare and a hi-hat played to guide the player (`ReadMidiPracticeAssist` → `TrackData::m_practiceAssist`, each note-on's time, sorted, by `AssistSample`; saved as `"PracticeAssist": {"Kick": [...], "Snare": [...], "HiHat": [...]}`, omitted when empty). 87 of the 170 bundled `notes.mid` have them (scanned 2026-12-02): 94% of the 24s land on an Expert kick and 96% of the 25s on an Expert snare; the 26s are a steady hi-hat pulse (a third of them on the yellow gem). The Track Editor shows them as Assist Kick / Snare / Hi-Hat. Imported only: practice mode does not play them.

   Files are read through `CustomTrackDefineTest::ReadMidi`, which rewrites running status that continues after a meta event (common in Rock Band exports, rejected by `smf::MidiFile`: it dropped all but two notes of one bundled chart) before parsing.

The `.chart` text-format reader (`readSongFile`) exists but its call sites in `TrackDatabase::Reload` are commented out (`#TODO: Support CHART DLC files`), so `.chart`-only songs are invisible.

### DLC distribution

```mermaid
flowchart LR
    subgraph server [A DLC server]
        P[DLCParser.py] -->|scans TrackData.txt folders| IDX[dlc_index.json and dlc_index.hash]
    end
    IDX -->|hash first, index only when it changed| C[DLCMenuController]
    C -->|Web DownloadFile per file, sizes checked| F[Assets/DLC/folder/]
    F --> R[TrackDatabase RegisterNewTrack or ReloadTrack]
```

**Servers.** A DLC server is any web server holding song folders and the two files `Assets/DLC/DLCParser.py` writes beside them. The player lists servers under Settings > Songs (`GameSettings::DLCServers`; a host name or a URL, `https://` assumed without a scheme); the catalogue is every server's songs, and when two servers list the same folder the first server in the list wins. Settings checks a server when it is added and from its Test button (`MainMenuController::QueueServerCheck`): it fetches `<server>/dlc_index.json` on a worker thread and reports *Works: N songs*, *Answers, but has no Drumsmith catalogue* or *Couldn't reach it*.

**The index.** `python3 DLCParser.py [root]` scans the folders under `root` and writes:

- `dlc_index.json`: an array with, per song, `Title`, `Artist`, `Album`, `Year`, `Genre`, `DLCSource`, `AlbumArtFileName`, `TrackFileName`, `PreviewPercent`, `NoteCount`, `Authored` (the chart was saved from the Track Editor), `FolderPath`, `FilesInFolder`, `FileSizes` (bytes, beside `FilesInFolder`) and `Version` (a hash over every served file's name and contents). A song with chart versions also has `ChartKind` and `Versions`: per version `Id`, `Kind`, `Charter`, `NoteCount`, `Files` and `FileSizes`. Its `FilesInFolder` are still the song folder's own files (a game from before versions downloads the primary chart and nothing else), its version files count toward `Version`, and a `Versions/<id>/` folder never gets an entry of its own. Dot-files, `desktop.ini`, `Thumbs.db` and the index files themselves aren't listed.
- `dlc_index.hash`: the SHA-256 of `dlc_index.json`.

An index from the old script (no `FileSizes`, `Version` or hash file) still works: its songs download unchecked and are never offered updates, and the index is fetched on every visit.

**Fetching** (`DLCMenuController`, `Docs/UI-and-Menus.md`). Nothing is fetched until the page first opens: the hideout laptop's screen once the camera reaches it, or `DLC.lvl` as it loads. Per server the page fetches `dlc_index.hash` and compares it with the hash stored beside its cached index (`Assets/DLC/.catalogue/_servers/<server>/`); the index itself is downloaded only when they differ, or when either is missing. A server that can't be reached shows its cached catalogue.

**Downloading.** Every file of `FilesInFolder` goes to `Assets/DLC/<FolderPath>/`, and every file of each of its `Versions` to `Assets/DLC/<FolderPath>/Versions/<Id>/` (a version id or file name that is anything but one plain name is left out); each is checked against its `FileSizes` entry, and `TrackData.txt` must parse. A new song that fails is deleted again, so a half-downloaded folder never shows up as a song. A good one gets a note of what it was installed from, `Assets/DLC/<FolderPath>/.dlc.json` (`{ "Server", "Version" }`), and is registered (`TrackDatabase::RegisterNewTrack`).

**Updates.** An installed song whose `.dlc.json` version differs from the server's `Version` is offered an **Update**: the files are downloaded over the old ones and the library's entry reloaded (`TrackDatabase::ReloadTrack`). A song with no `.dlc.json` (converted locally, or downloaded before versions) is never offered one. An update replaces a chart edited locally in the Track Editor; it only happens when the player asks.

**Previews.** A song that isn't installed can be previewed: the page downloads its main mix alone (`TrackFileName`, else `song.ogg`, else the first audio file) into `Assets/DLC/.catalogue/<FolderPath>/` and the radio plays it as a guest (`TrackRadio::PlayGuest`, `Docs/Audio.md`). One preview file is kept at a time.

**Removing.** Installed songs can be removed from the DLC page or the library (`TrackDatabase::RemoveTrack`), after a confirmation; the folder is deleted from disk.

### Authoring: the Track Editor

> This section verified 2026-11-13 against the working tree (Track Editor overhaul).

`TrackEditor` (`ME_EDITOR` builds; opened from the editor's panels, or by `EditTrackEvent` from the DLC and track-list menus) edits a chart: the notes and every other charted event on one timeline, with the game's own highway and venue as a preview. `TrackEditor.cpp` is the windows and their wiring; the parts are in `Game/Source/Editor/Chart/`:

| File | Role |
|------|------|
| `ChartDocument` | A working copy of the song's `TrackData`, its tracks, the selection, the clipboard and its own `UndoStack`. No ImGui: the timeline, automation and unit tests all drive it |
| `EventTrack.h`, `EventTrackDefs.cpp` | `IEventTrack`: one kind of event as rows on the timeline. `VectorTrack<T>` binds a list of the chart; `EventTracks::Build` lists them all |
| `TimelineView` | The canvas: ruler, beat grid, rows, gestures |
| `Transport` | The playhead over an editor-owned `AudioPack` (every stem, as in a play) |
| `PreviewSession` | The highway and venue preview session (shown in the Game View) and its toolbar controls |
| `TrackEditorAutomation.cpp` | `track-*` commands for `--editor-exec` scripts |
| `CoreGame/BeatGrid` | Beat math shared with tests: snap, grid lines, a steady map from a BPM |

**Windows.** *Track Editor* (menus, transport, the timeline, a strip of pad lights), *Track Details* (song fields, the selection's properties, tempo tools, the MIDI device). With no song open the editor lists the library to pick from.

**Tracks.** Notes (a row per pad), then groups that fold: *Gameplay* (star power, drum fills, drum solos, big rock endings, drum rolls, double rolls, the practice assist kick, snare and hi-hat), *Song Structure* (sections, song events, the beats of the tempo map), *Venue* (lighting cues, light keyframes, fog, pyro, spotlights per member, camera cuts, post FX, crowd), *Band* (each member's states, singalongs, guitar solos, guitar and bass open notes) and *Lyrics* (syllables, vocal phrases). The band's animation data (drum hits, strums, frets, the keyboardist's hands, sung notes, harmonies, hand maps) and the music video's cameras and looks are not tracks; they load and save untouched. Adding a kind of track is a class over `VectorTrack<T>` (or a line using `CueTrack` / `SpanTrack`) in `EventTracks::Build`.

**Editing.**

- Double-click an empty row adds an item on the grid (a span starts a measure long); double-click an item removes it.
- Click selects; Ctrl toggles, Shift adds; dragging empty space box-selects. A click on empty timeline also puts the playhead there.
- Dragging moves the selection in time and, within a track with several rows, between rows. The grabbed item lands on the grid and the rest keep their distance; Alt moves off the grid. A span's edges resize it.
- Delete, cut, copy, paste (at the playhead) and duplicate (onto the next beat after the selection) work across tracks. Arrow keys nudge the selection by a grid step or a row, or step the playhead when nothing is selected.
- Every gesture is one undo step on the document's own history (the editor's scene history is suspended during play, and a chart isn't the scene). The editor's Undo, Redo, Copy, Cut, Paste, Duplicate, Delete, Select All and Save actions go to the chart while its windows have focus (`EditorActions::DocumentClaims`).
- Velocity (Ghost 30, Normal 100, Accent 127, or a slider) and stroke (normal, rim, cross-stick, bell) are set on the selected notes in Track Details; cue names, fog, keyframe steps and measure starts likewise.

**Grid.** The grid is the chart's beat grid (`m_beats`: its BEAT track or tempo map), or its BPM in 4/4 without one; snap is on by default at a chosen division of the beat. Beats are items on the *Beats* track (move, add, remove, mark a measure start), and *Generate Beats from BPM* replaces the map with a steady one.

**Start marker.** *Set Start Marker to Playhead* (Track Details > Grid and Tempo) marks where the song's first measure begins (`TrackData::m_startTime`, `StartTime` in `TrackData.txt`; a green flag on the ruler). *Generate Beats from BPM* puts a measure line on it (without a marker, on the first note), which lines a steady grid up with a recording that doesn't start on the beat. In the game the countdown counts in to the marker when it comes before the first note (`Docs/Gameplay-Note-Highway.md`).

**F4** in an editor build opens the Track Editor on a song from the game: the one selected in the library or the DLC page, or the one being played (`EditTrackEvent`).

**Playback and recording.** Space plays. The playhead runs on frame time steered to the stems, keeps its place when paused, and runs silently when the song has no audio. Speed slows the stems together. A *loop zone* (`Transport::SetLoop`) repeats a stretch: Ctrl-drag on the ruler marks one out, its edges drag, the ruler's right-click menu sets it from the pointer, the section or the selection, and the toolbar's Loop button (L) switches it on and off, making one from the selection, the section under the playhead or four measures when there is none. Playing into the zone's end seeks to its start; a playhead put past the end plays on. The zone is the editor's, not the chart's: it isn't saved and goes when another song opens. *Follow Playhead* (toolbar, View) is whether the timeline scrolls with the playhead while playing. With Record on and the song playing, MIDI hits (and bound keys) become notes with their velocity and stroke; MIDI hits are placed where they arrived, not at the frame that read them. A take is one undo step.

**Saving.** Save writes `TrackData.txt` and `NoteData.txt`, marks the chart `Authored` and copies it into the loaded `TrackDatabase` entry. Converting from `notes.mid` again skips authored songs (`--convert-dlc-force` overrides).

**Preview.** Play (or the toolbar's eye button) starts the preview: the song waits until the game is up, because entering or leaving play stops all audio (`AudioCore::OnStop`), and `Transport` restarts its stems at the playhead if they were stopped under it. The preview runs the gameplay scene (`Assets/Example.lvl`) in play mode, entering play and loading the scene as needed, and puts `NoteHighwayCore` in its preview state (`BeginPreview`): the highway and venue of the document's chart at the editor's playhead, with no audio, judging or input of its own. Notes behind the playhead are gone and those ahead are back, so scrubbing works both ways. Committed edits reach the session: notes and beat lines are rebuilt at once, the venue 0.4 s after the last venue edit. *Both*, *Highway* and *Scene* choose what is on screen (`VenueShow::SetPresentation`). The picture is the editor's Game View, driven by the Track Editor's transport and playhead; play the preview starts is hosted (`HostedPlay::Active`), so the Game View opens beside the editor without maximizing or taking the focus, and the editor keeps the keyboard. *Stop Preview* leaves play, which restores the open scene. View > *Charting* and *Venue* set the timeline's groups and the preview mode together.

**Drum phrases.** `TrackData::m_starPower`, `m_drumFills`, `m_drumSolos`, `m_bigRockEndings`, `m_drumRolls` and `m_drumDoubleRolls` are spans saved as `"StarPower"`, `"DrumFills"`, `"DrumSolos"`, `"BigRockEndings"`, `"DrumRolls"` and `"DrumDoubleRolls"` (`[[start, end], ...]`, omitted when empty, so older files load with none) beside `"Beats"`. `ReadMidiDrumPhrases` imports them from PART DRUMS, each note held for its span:

| Note | List | Meaning |
|------|------|---------|
| 116 | `m_starPower` | Star power (overdrive) phrase |
| 103 | `m_drumSolos` | Drum solo |
| 120-124 | `m_drumFills` | A fill that activates star power; one span from the first of the five held to the last released |
| 120-124 at the end | `m_bigRockEndings` | The big rock ending (freestyle outro), kept out of `m_drumFills`: the fill still held at EVENTS' earliest `[coda]` event (read as the venue reader reads song events: text, lyric, marker or cue point, spaces, tabs and brackets ignored; `[prc_coda]` is a section), or, in a chart without one, the fill overlapping a 120 span on PART GUITAR, BASS, KEYS or RHYTHM, which use 120-124 for nothing else |
| 126 | `m_drumRolls` | Single-lane roll: the gems under it are one pad, charted as dense single hits |
| 127 | `m_drumDoubleRolls` | Two-lane roll (on guitar this note is a trill): the gems under it alternate between two pads |

The phrases are Expert's, whatever difficulty is played, so a lane's velocity (Clone Hero reads 41-50 as "Hard too") is ignored. Releases are read before presses at the same tick, so spans charted back to back stay apart whatever order the file has them in. Across the 170 bundled `notes.mid` charts (scanned 2026-12-02): 116 in most Harmonix-format charts; 120-124 always as all five together; `[coda]` in 11 charts, each on the first tick of the last drum fill and of the 120-124 span on guitar and bass; 126 in 10 charts and 127 in 4 (*Highway Star* has 25 star power phrases, 51 fills, a big rock ending at 349.8-363.4 s, 4 rolls and 1 double roll, inside the ending). The Track Editor shows all six, and the practice assist samples. All six are charted data only: gameplay has no star power meter, activation, solo bonus, freestyle ending or roll scoring yet.

**Tests.** `Game/Tests/Source/` builds into `MitchEngine_Tests`: chart save/load round trips, the MIDI note and phrase import (`ChartImportTests.cpp`: the reduced charts, assist samples and Beatles member tracks), `BeatGrid`, and `ChartDocument` (move, undo, clipboard, duplicate, cancel). `Assets/Scenes/Tests/TrackEditorFlows.edscript` drives the editor on a copy of `Assets/Scenes/Tests/TrackEditorFixture/`, including a preview session in each mode:

```bash
Engine/Tools/RunEditorFlows.py --editor .build/Editor_Debug/Havana --wrapper Engine/Tools/Headless.sh --only TrackEditor
```

MIDI input in the editor is pumped from the shared `MidiDevice` singleton, only while the editor's windows have focus. A preview session never reads it.

### Verification marks

> Added 2026-11-27 against the working tree; the campaign's locks checked against the code on 2026-12-02 (DRU-105).

The song library marks each song with what is wrong with it as content. `TrackVerify::Check` (`CoreGame/TrackList.h`) reads the song's metadata and the file names in its folder and returns a list of `TrackIssue`s, each with a level, a code and a line of text. `TrackListMenuController::VerifyTracks` runs it over the library when the page opens (and again after a removal).

| Level | Codes |
|-------|-------|
| Error | `no-notes`, `no-note-file`, `no-title`, `metronome-stem` (a click file that plays: the song's own file or one of AudioPack's stems), `audio-missing` / `no-audio-name` when no stem plays either |
| Warning | `few-notes` (under one note in four seconds), `audio-missing` / `no-audio-name` when stems still play, `metronome-file` (a click file in the folder that isn't played), `stem-format` (a stem AudioPack would play as `.ogg`), `no-duration`, `no-artist`, `no-year`, `no-art`, `art-missing`, `no-bpm` |
| Note | `no-drum-stems`, `no-album`, `no-genre`, `no-source` |

A metronome is found by file name only (`click`, `metronome`, `count-in` in an audio file's name, unless the file is named for the song's title); a click mixed into `song.ogg` isn't detected.

On the page a row's left edge and tint are its worst level (red, amber), with badges counting each level; the details panel lists every issue. Campaign songs (those a story set's `StorySetlist` finds, stand-ins and real charts alike) carry a LOCKED badge until the campaign beats them, and can't be started from the library, the radio, the DLC page or a lesson's song list until then: they play on the radio only (`Progression::SongPlayable`; `Docs/Hideout-and-Progression.md` → Story mode → Radio-only campaign songs). Only an unbeaten campaign song is locked: every other song is open, and a beaten campaign song plays like any other. The verification marks themselves are visual only. Dev builds (everything but Retail and Profile) also show OK, NOTE and UNLOCKED badges and a `Verify:` button in the search bar that cycles the list through all / errors and warnings / errors / warnings / locked.

## Caveats & Fragility

- **`DISABLE_OPTIMIZATION` at file scope** in both `Game/Source/CoreGame/TrackList.cpp` and `Game/Source/CoreGame/CustomTrackDefineTest.cpp` — the entire database scan, JSON load/save, sorting, and MIDI parsing compile without optimization **in every build config**, including release.
- **A pad the kit lacks is played on the crash.** A `Crash2`, `Splash` or `China` note whose pad has nothing bound to it (no key, no MIDI note) is judged and drawn in the crash lane, or dropped where the crash already has a note that millisecond (`PadStandIn::PlayedPads`; `Docs/Gameplay-Note-Highway.md`, Input and judging). The standard kit notes bind crash 2 (57, 52) but not splash or china, so on that mapping splash and china play on the crash. A bell or cross-stick the kit cannot send is a wrong technique (judged by the Technique setting), not a miss.
- **Hardcoded musical metadata on new conversions**: `ConvertFromLegacy` sets `m_noteSpeed = 10` for every song (BPM now comes from the MIDI tempo map).
- **`song.ini` values keep their leading space** (`artist = Foo Fighters` parses as `" Foo Fighters"`). Keys are whitespace-stripped and lines lose their trailing whitespace, but values keep the space after `=`; loads compensate with `StringUtils::TrimLeadingSpaces` (`pro_drums` is read trimmed, in any case). Shipping `TrackData.txt` files contain the padded strings.
- **`DLCSource` tags are whatever `song.ini`'s `icon` said.** `TrackDatabase::FilterForSource` matches them in any case; a tag it doesn't know lands in Other. Conversions before 2026-12-03 saved an empty `DLCSource` and no `Album`; an empty `DLCSource` now falls back to `Icon` on load, and the library's files were backfilled from their `song.ini`s (`DS` for ChartGen charts, `custom` for community charts with no icon).
- **Recording stamps UI-frame time**: recorded notes get `TrackPreview->GetPositionMs()` at ImGui render time — MIDI arrival→frame latency is baked into authored charts (see `Docs/Latency-and-Responsiveness.md`).
- **DLC downloads are unauthenticated HTTP(S) file pulls.** Sizes are checked against the index and a failed new song is deleted, but the index itself is trusted: a server can serve anything under a song's folder. File and folder names from an index are refused when they could leave the song's folder (`SafeFolder` / `SafeFile` in `DLCMenuController.cpp`). An update that fails part-way leaves a mix of old and new files; the update stays on offer.
- **Removing a song deletes its folder**, including anything else kept in it (the original `notes.mid`, a chart edited by hand).
- **The `TrackDatabase.json` config is dead** (empty `ConfigFile` overrides) but the `TrackList` constructor still attempts to read it from `Assets/` at startup.

## Related Docs

- `Docs/Gameplay-Note-Highway.md` — how `NoteData` becomes gameplay entities
- `Docs/Audio.md` — stem loading (`AudioPack`), editor audition (`Drumset`)
- `Docs/MIDI-and-Pads.md` — `PadId`, `PadUtils` name↔id mapping that `NoteData` relies on
- `Docs/UI-and-Menus.md` — the DLC/track-list menus consuming `TrackDatabase`
