# UI and Menus

> Verified against the working tree on 2026-11-08 (the RmlUi port, not yet committed). Engine submodule at 8cee2340.
>
> Updated 2026-11-17 against the working tree (the Linear ticket pass, DRU-14 to DRU-54, on game commit 4f29840; engine submodule at c5bb6135): the tabbed settings panel (Drum Kit, Songs), the library's details, the DLC catalogue, the pause menu and the practice page. The rest is as last verified.
>
> Updated 2026-11-30 (on game commit 7480573, engine fae5746c plus the text warm-up): HUD text and the first frame it shows.
>
> Updated 2026-12-12 against the working tree (on game commit 27eb33f): the hideout's station labels carry the name only, and bold text is really bold (Main menu). Checked on headless stills of the Studio and the Basement; the Garage and Rehearsal styles were not seen.
>
> Updated 2026-12-03 against the working tree (on game commit 57a1da9): the song library's chart versions (the Charts button, the charts lines, the dev chips), checked with headless stills and scripted clicks.
>
> Updated 2026-11-27 against the working tree (DRU-98, on game commit 63e7ea2): the in-game crowd meter and results verdict, the pause menu's restart in a one-sitting set, the Crowd Meter setting.
>
> Updated 2026-11-29 against the working tree (on game commit 63e7ea2): Back from any device and navigation from the kit (The controller pattern).
>
> Updated 2026-12-02 against the working tree (on game commit 57a1da9, engine 56867181 plus the `UISurface` change): the DLC catalogue on the hideout laptop's screen (DLC catalogue → On the laptop). Checked with headless captures of all four rooms and an xdotool run (a row clicked, arrow keys, Escape, the library's Download songs); not tried with the kit or by a person.
>
> Updated 2026-11-28 against the working tree (DRU-109, on game commit 63e7ea2): the song library's room behind the page (Song library → The room behind it). Checked on headless stills only.
>
> Updated 2026-12-02 against the working tree (DRU-100, on game commit 8e6c4ec): the song practice panel, PRACTISE in the library, locked songs on the DLC and lesson pages. Driven headless on lavapipe with keys and clicks; never played on a kit or heard.
>
> Checked against the code on 2026-12-02 (DRU-105, same commit): the locks, the practice ways in and the records station's panel. Reading only: nothing new was run.
>
> The slot machine's page (Slot machine) and the band fund's lines on the results and in the hideout header were added on 2026-12-12 against the working tree on game commit 27eb33f; checked with headless captures only.

The game's menus are RmlUi documents (`.rml` + `.rcss` under `Assets/UI/`) shown by the engine's `UIDocument` component, and plain game components that drive them through the engine's script view models. There is no JavaScript and no browser: every value a page shows is a model value a controller sets, and every button either carries an engine inline action (`load-scene:`, `quit`) or raises a model event the controller polls. The engine side is documented in `Engine/Docs/UI-RmlUi-and-ImGui.md`.

## Overview

Each menu scene has one entity carrying two components: a `UIDocument` naming the `.rml` file, and a controller component (`MainMenuController`, `DLCMenuController`, ...). Controllers are ordinary components with a `Update( float )` method; `MenuCore` (`Game/Source/Cores/MenuCore.cpp`), declared in each menu scene's `Cores`, ticks whichever controllers its `UIDocument` entities carry. Cores run while the world runs, so the menus also work in the editor's Play mode. The first update creates the page's model (`RmlUiCore::ModelEnsure`), registers its events and sets every value the document binds; later updates poll events and keep the values current.

| Scene | Document | Model | Controller |
|-------|----------|-------|------------|
| `Assets/MainMenu.lvl` | `Assets/UI/MainMenu.rml` | `main_menu` | `MainMenuController` |
| `Assets/MainMenu.lvl`, `Assets/TrackList.lvl` (the same scene, started at the library) | `Assets/UI/TrackList.rml` | `song_library` | `TrackListMenuController`, driven by `MainMenuController` |
| The hideout's rooms (`Assets/Hideout/*.lvl`), on the laptop's screen entity | `Assets/UI/DLC.rml`, shown on the screen (`UISurface`) | `dlc_store` | `DLCMenuController` (`StandAlone` false), driven by `MainMenuController` |
| `Assets/DLC.lvl` (the flat menu's way in, and a room without a laptop page) | `Assets/UI/DLC.rml` | `dlc_store` | `DLCMenuController` |
| `Assets/Practice.lvl` | `Assets/UI/Practice.rml` | `practice_menu` | `PracticeMenuController` (`Docs/Practice.md`) |
| `Assets/Example.lvl` (gameplay) | `Assets/UI/InGameMenu.rml` | `in_game` | `InGameMenuController` |
| `Assets/TrackStats.lvl` | `Assets/UI/TrackStats.rml` | none | `TrackStatsMenuController` (Escape only) |
| `Assets/Vocals.lvl` | `Assets/UI/Vocals.rml` | `vocals` | `VocalsTestCore` fills it; `VocalsTestComponent` only tags the entity |

## Key Files

| Path | Role |
|------|------|
| `Assets/UI/Drumsmith.rcss` | Shared controls: buttons with the coloured underline, sliders, scrollbars, the plain "menu page" layout |
| `Assets/UI/Radio.rcss` | The radio widget both the main menu and the DLC page carry |
| `Assets/UI/Library.rcss` | The list/details/footer/flyout layout the song library and the DLC catalogue share |
| `Assets/UI/MainMenu.rcss`, `InGameMenu.rcss`, `Vocals.rcss`, `Practice.rcss` | Per-page layout |
| `Game/Source/UI/MusicLinks.h/.cpp` | The song panels' links out to Spotify, Apple Music and YouTube Music |
| `Game/Source/Components/*MenuController.h/.cpp` | The controllers |
| `Game/Source/Cores/MenuCore.h/.cpp` | Ticks the controllers of the loaded scene |
| `Game/Source/UI/TrackRadioUtils.h/.cpp` | The radio: random playback between menus, and the `radio_*` values and events of a page's model |
| `Game/Source/UI/UIModelUtils.h` | `UIModel::LastEventArgs` / `ArgNumber` / `ArgString`: event arguments as JSON |
| `Game/ui/`, `Assets/UI/*.html`, `Assets/UI/css`, `Assets/UI/js`, `Assets/UI/Old` | The retired Ultralight/Vue pages. Nothing loads them; kept until deleted |

## How It Works

### The controller pattern

```cpp
RmlUiCore* ui = GetEngine().RmlUi;
ui->ModelEnsure( "main_menu" );
ui->ModelRegisterEvent( "main_menu", "open_settings" );      // <button data-event-click="open_settings">
ui->ModelSetNumber( "main_menu", "settings_open", 0 );       // data-if="settings_open"
for( std::string e; !( e = ui->ModelPollEvent( "main_menu" ) ).empty(); )
{
    const json args = UIModel::LastEventArgs( *ui, "main_menu" );   // data-event-click="select(track.index)"
    ...
}
```

- **Values** are numbers or strings; lists (`ModelSetListCount` / `ModelSetItemString`) back `data-for` rows. A changed value dirties only its bindings, so controllers may set their whole model every frame (the radio does).
- **Events** carry their arguments as a JSON array. Range inputs report `ev.value` as text, so `UIModel::ArgNumber` parses both forms.
- **Register every bound key before the document loads.** When a model gains a key after a document bound to it loaded, the engine reloads that document (`RmlUiCore::SyncModels`), which resets scroll and focus. The controllers set all `detail_*` keys up front for that reason.
- **Scene changes** go through `LoadSceneEvent` (`Queue()`), from inline actions or controller code, exactly as before; the play handoff to `NoteHighwayCore` is unchanged (`Docs/Game-Architecture.md`).
- **Back** is `DrumMenuNav::BackPressed()` in each controller: the Escape key, or the UI's back signal (a crash on the kit, a gamepad's East). It closes the flyout or settings panel first, else leaves the scene.
- **The kit navigates** (`Docs/MIDI-and-Pads.md`, Menus from the kit): toms move the focus, the snare clicks, hi-hat and floor tom go left and right, a crash goes back. Where the focus lands first is the page's `autofocus` element: the PLAY station in the hideout (`data-attrif-autofocus`), the selected row in the library, the way onward on the results (`InGameMenuController`, focused in code), Resume on the pause menu.
- **Alt+Z** hides every page and the in-game HUD for screenshots, in every build including Retail. It is the engine's (`RmlUiCore::SetUIHidden`, `Engine/Docs/UI-RmlUi-and-ImGui.md`): pages keep updating but draw nothing and take no clicks, keys or gamepad navigation. Alt+Z again or Escape brings the UI back; that Escape also reaches the controllers, so in a song it shows the UI and opens the pause menu.

### Main menu (`main_menu`)

The hideout (`Docs/Hideout-and-Progression.md`) is the main menu when its room loads: the tier's 3D scene behind the page, a label over each station (`stations`), a header with the room, the next goal and the band's name and looks links, the band panel (`roster_*`), the station panels (the trophy wall's `records`, `gigs`, the wishlist, and the COLLECTION station's `collection`: `coll_*`, `coll_records`, `coll_strip`), a *While you were out* notice, and Vocal Test and Exit in a corner. The collection panel is the one wide panel (`#hideout-focus.wide`, a flex column whose covers scroll in their own box), and its covers pick on focus (`data-event-focus`), so the keyboard, a pad and the kit walk them; its three buttons put the picked record on the radio, play it, or practise it (`Docs/Hideout-and-Progression.md` → The records station). `MainMenuController` owns the `Hideout` and passes it the events it doesn't handle itself. `hideout` (0 or 1) switches the page between that and the flat menu below, which stays as the fallback when there's no room. The settings panel is the same in both; the hideout's mixer opens it.

Six links and a settings panel over the same backdrop. The panel is six tabs (`settings_tab`): **Game** (highway speed, technique, the crowd meter, lyrics), **Sound & Timing** (radio volume, the metronome, the two delays, the way into the calibration), **Venue** (stage lights, venue, room, camera), **Graphics** (tab 5, shown after Venue), **Drum Kit** and **Songs**. Graphics isn't `GameSettings`: its buttons are the engine's player-settings actions (`onclick="setting:Graphics.VSync|false"`, `window-mode:`, `setting-step:`, and `data-setting-selected` / `data-window-mode` / `data-options="quality"` for the selection; `Engine/Docs/Player-Settings.md`), so they apply and save on their own (`user://Settings.json`) without Save Settings: quality preset (Auto or the engine's Low..Ultra), display mode, VSync, frame rate limit, render scale, upscaling and dynamic resolution. RmlUi ignores those `data-` attributes because no data view has their names. The sliders bind two-way with `data-value`, and `ApplySettings( false )` copies them into `GameSettings` every frame while the panel is open; Back, Escape and Save Settings write the file.

**Crowd Meter** (Game tab; `crowd_meter`, the `crowd_meter( mode )` event) sets `GameSettings::CrowdMeterMode`: Standard, or Relaxed, where a miss costs half as much. It only matters in campaign songs, where the meter can end the song (`Docs/Gameplay-Note-Highway.md` → Crowd meter), and is saved with the rest of the panel.

**Drum Kit.** MIDI devices are listed from `MidiDevice::GetDevices()` as choice buttons; choosing one stores its name (`PreferredMidiDevice`) and opens it at once, and the list follows devices being plugged in and unplugged (`MidiDevice::GetGeneration`, `Docs/MIDI-and-Pads.md`). Below it every pad has a **Key** and a **MIDI** button (`pads` list; `RefreshPads`): press one, then press the key or hit the pad (`UpdateKitBinding`; Escape cancels, and Escape itself can't be bound). A captured MIDI note becomes the pad's main note and is dropped from its other strokes. *Clear* unbinds a pad, *Use the standard e-kit MIDI notes* calls `PadMappingStorage::ApplyStandardKitMidi`, and *Last hit* shows what every incoming note is bound to while the panel is open. Changes apply to `PadMappingStorage` at once and are written to `Assets/Config/PadMappings.json` with the settings (Save, Back or Escape).

**Songs.** The DLC servers (`GameSettings::DLCServers`) as rows with *Test* and *Remove*, and a text field with *Add and test this server* (a server typed but not added is added on Save). A test runs on a worker thread and the row shows the answer (`QueueServerCheck` / `PumpServerChecks`, `Docs/Songs-and-DLC.md`). *Convert Custom DLC* is here too.

**Calibrate audio and video** (the `calibrate` event) saves the panel, starts a `Calibration` session and loads `Assets/Example.lvl` with `LaunchPlayTrackEvent::TrackID = Calibration::kTrackId`, the way the practice page starts a lesson. The session runs on the highway and its HUD (`#hud-calibration`, `#calibration-results` in `InGameMenu.rml`; the `in_game` model's `calibration` and `cal_*` values); *Use these* (`cal_apply`, `InGameMenuController`) writes the delays and returns here, as do Back and Escape. It replaced the keyboard-only visual latency test that sat on this tab (`Docs/Latency-and-Responsiveness.md` → Calibration).

**The station labels and the type** (2026-12-12). A station's label is its name alone, large on its plate (`.station-label .station-name` in `MainMenu.rcss`, sized per room under `body.basement` / `garage` / `rehearsal` / `studio`); the line of subtext under it is gone from the page, though the `stations` rows still carry `hint` and the station's panel still shows it under its title (`hideout_hint`). The plate's width is fixed per room because the label is centred by a negative margin, so a longer name or a bigger size needs the width and `margin-left` changed together. `font-weight: bold` was a no-op on every page until the engine shipped `Inter-Bold.ttf` beside the regular face: RmlUi does not fake a weight it has no face for. Permanent Marker and Gochi Hand have one weight each. A new face is a `.ttf` or `.otf` dropped in `Assets/Fonts` (with its licence beside it), named in RCSS by its family.

### The radio widget (`TrackRadioUtils`)

Both pages that play menu music carry the same markup (`#track-radio`, styled by `Assets/UI/Radio.rcss`) and give their model to a `TrackRadioUtils`. It ticks `TrackRadio::Update`, auto-plays the next random track, and fills `radio_title`, `radio_artist`, `radio_art`, `radio_position`, `radio_duration`, `radio_progress` (0..1000), `radio_visible`, `radio_paused`, and `radio_locked` / `radio_lock_text` (a campaign song not beaten: Play is dimmed and does nothing, and the line replaces the caption). The widget slides in for a new track or a hover (`radio_show`, also raised by a hover zone where it hides) and slides out 15 s later. While the radio is paused the widget stays out. Events: `skip`, `seek(ev.value)`, `radio_pause` (the Pause / Resume button between Play and Skip: `TrackRadioUtils::TogglePause`), `radio_play` (the widget's Play button: `PlayRadioTrack` loads the gameplay scene with the song on the radio). `TrackRadioUtils::LaunchTrack( index, TrackLaunch )` is the one place a menu starts a song; the library, the DLC page, the radio and a gig all call it, and it refuses a library launch of a campaign song not beaten yet (`Docs/Hideout-and-Progression.md` → Story mode → Radio-only campaign songs). `MenuCore::Update` ticks `TrackRadio` itself on every page, so a page without the widget still loads, fades and finishes its songs; only a page with the widget starts the next random one (`Docs/Audio.md`).

`TrackRadioUtils::ArtSource` is the one place album-art paths are built: `/Assets/DLC/<song>/<art>`. The leading slash makes RmlUi resolve the path through the VFS instead of relative to the document. With a size (`ArtSource( track, 256 )`, which the radio widget and the song library use) the path ends `#image-256`: a copy that size, decoded in the background. Without one the whole file is decoded on the main thread when the page is laid out (the DLC catalogue still does this).

### Song library (`song_library`)

The header's ROCK BAND button (`band_guitar`, `band_state`, `band_label`, `band_difficulty`) is on the page only while a guitar controller is plugged in, and seats a guitarist for the songs played from here: `Docs/Guitar.md` → Joining.

`TrackListMenuController::PopulateModel` turns `TrackDatabase::SortTracks( sort, filter )` into the `tracks` list (category headers when sorting by title, artist or year) and the `filters` list with counts. Hovering or focusing a row selects it (details panel, and a radio preview of the song after 0.25 s); clicking anywhere on a row (or pressing Enter on it, or the details column's PLAY button) loads the gameplay scene with that track, and the selected row shows a PLAY tag to say so; the star is the one part of a row that doesn't play. Under the details' PLAY a smaller PRACTISE (`practise`, `TrackListMenuController::PractiseTrack`) starts song practice of the song, opening on the practice panel (Song practice panel, below); a locked campaign song (only an unbeaten campaign song is locked: `Docs/Hideout-and-Progression.md` → Radio-only campaign songs) has the big PRACTISE in PLAY's place when it is the campaign's next song, and RADIO ONLY otherwise (`detail_lock`, `detail_lock_text`, `detail_next_up`; `TrackRadioUtils::CanPractise`, `LaunchPractice`; who may practise what: `Docs/Gameplay-Note-Highway.md` → Song practice). A locked row has the LOCKED badge, its lock line and LISTEN for PLAY, and clicking it plays it on the radio. The library's compact rows and details column are the `.song-library` rules at the end of `Library.rcss`; the DLC catalogue keeps the older, taller rows; View Stats loads `Assets/TrackStats.lvl`. The footer button opens the sort/filter flyout; a scrim click or Escape closes it.

**The list is a window** (changed 2026-11-28; measured on the Profile build, headless, 270 songs: the page loads in 0.02 s where it took 1.40 s, and hovering a row costs about 2 ms of UI update where it cost 12 to 18; arrow-key navigation through it has not been tried). The page never holds a row per song. `tracks` is a pool of row slots, enough for the view and `kOverscanRows` (4) either side, and each slot is absolutely placed at its song's `top` inside a box as tall as the whole run (`list_total`). `LayOutRows` gives every listed song its place in dp (`kRowDp` 80 a row, `kHeadingDp` 52 for a category heading; `.song-library .track-slot` in `Library.rcss` has to match), and `UpdateWindow` binds the slots to the rows around `list_top`, which the list's `<scroll-view>` writes (`Engine/Docs/UI-RmlUi-and-ImGui.md` → Long lists). Row k is always on slot `k mod pool`. The covers are runtime images (`TrackRadioUtils::ArtSource( track, 256 )`, decoded in the background); the details panel shows that same small cover at once and a 512 one on top 0.25 s after the selection settles (`detail_art_hi`). The DLC catalogue and the practice list are still built whole. To profile the hand-over, `--library-toggle-frames 30,70,110` opens and closes the page on those updates of the menu (with the engine's `--trace` and `--frame-log`); the menu, hideout, library, radio and audio pack functions carry profiler markers.

**Details.** Under the song's fields the panel shows its source badge ("RB2", "DS"; `TrackDatabase::SourceBadge`), *DS READY* once the chart is known to be one saved from the Track Editor, and what the chart recommends (`advice` list, `ChartAdvice::For`: a double bass pedal, extra kit pieces, techniques), asked for 0.25 s after the selection settles. A chart not read yet is read on a worker (`m_adviceJob`, one at a time) and shown when it is in. *Hear the original on* links out to Spotify, Apple Music and YouTube Music (`MusicLinks::Open`: the chart's own `Links`, else a search for the artist and title, in the player's browser). *Remove* deletes the song after a second, explicit yes (`TrackDatabase::RemoveTrack`). In editor builds *Edit chart* and **F4** open the song in the Track Editor.

**The room behind it.** The library is not a scene of its own: `MainMenu.lvl` holds both pages, the library's document hidden until it is opened (the kit station, or PLAY on the flat menu). `MainMenuController::SetLibraryOpen` swaps the documents' `Visible` and puts the hideout in library mode, where the camera flies to the record shelf (`Docs/Hideout-and-Progression.md` → The library's shelf); nothing loads. Back and Escape (the `back` event; Escape first closes the filters, then clears the search) ask the menu controller to close it. The page fades in on the `open` model value. `TrackList.lvl` is the same scene with `StartInLibrary` set and the other document showing; a test keeps the two files otherwise identical. The page keeps its search, filters and selection while the player is in the hideout, until the next scene load. It sets `hideout` (1 with a room) and `hideout_tier`; the body takes the `hideout` class, which drops the backdrop picture and the page's own background and narrows the list and search to 43% of the width and the details to 26% (its cover sized by the window's height), with darker rows and details over the room; the gap between them, 43% to 74%, is where the hovered record is held up (`HideoutRecords::ScreenX` is its middle) (the `.song-library.hideout` rules in `Library.rcss`, scoped so the DLC and practice pages, which share the file, are untouched). Without a room the page is as it was. The details panel says what the song is in the collection (`detail_record`: "On vinyl", "Gold pressing", "On tape", "Not in your collection yet") while the room is there. In a dev build (anything but Retail and Profile) the details have **Mark perfect (dev)** (`perfect`, `TrackListMenuController::MarkPerfect`): it records a 100% full-combo play of the song without playing it, marks a campaign song beaten in its set, runs the progression rules, saves the profile and refreshes the shelf, so the record becomes a gold pressing. `--library-row N` hovers the list's Nth row at start (captures; `--no-ui` shows the room alone).

**Search and favorites.** The search box (`search`, bound two-way) narrows the sorted, filtered list as you type: every word must appear in the title, artist, album or genre, any case. The controller compares the model's text with its own copy each frame and repopulates when it moves; Clear or Escape (with the flyout closed) empties it. Each row has a star (`favorite(track.index)`), the details panel a Favorite button, and the Favorites toggle beside the search box (also in the flyout's Filter section) lists only favorites (`favorites_only`, `favorite_count`). Favorites are saved at once in `Settings.json` (`GameSettings::FavoriteTracks`) under the song's folder name (`TrackDatabase::FavoriteKey`), so a rescan or reinstall keeps them; two DLC folders with the same name would share a star.

**Chart versions** (`Docs/Songs-and-DLC.md` → Chart versions). The header's **Charts** button (`chart_pref`, `chart_pref_name`; on the page once any song has more than one chart, `any_versions`) steps the player's chart preference: Song default (a song's sheet-music chart where it has one), ChartGen, Sheet music, Original (`GameSettings::ChartPreference`, saved at once). A song with several charts has an "N CHARTS" badge on its row (`track.charts`; hidden over the room in a window under 1400dp wide), and its details name them and the one that will play (`detail_charts`, `detail_chart_playing`: "Charts: Original (Harmonix) / Sheet music", "Plays: Sheet music"); the note count and the best line are that chart's (`TrackListMenuController::ShowCharts`). PLAY and PRACTISE start it. In a dev build the details have a row per chart (the `versions` list, four slots made up front): **Play <kind> (dev)** (`play_version(slot)`) starts that chart whatever the preference says, as a gig's launch so a locked campaign song starts too, and **Make default** (`default_version(slot)`) writes it as the song's `DefaultVersion` into its `TrackData.txt` (`TrackDatabase::SetDefaultVersion`; the chart the song plays anyway clears the key).

### DLC catalogue (`dlc_store`)

`DLCMenuController` shows every song of every server in `GameSettings::DLCServers` (the formats and rules are in `Docs/Songs-and-DLC.md`):

1. **Index:** per server, a fetch of `dlc_index.hash`; the index itself is downloaded only when the hash differs from the cached copy's (`Assets/DLC/.catalogue/_servers/<server>/`). Each server's songs are appended as it answers (`AppendIndex`); a song an earlier server already lists is skipped. The status line counts songs and servers and names the servers that couldn't be reached (their cached catalogue is shown).
2. **Catalogue:** each entry becomes a `CatalogueTrack`. A track already in `TrackDatabase` (its source path contains `/<FolderPath>/`) is installed: PLAY, Preview, Remove and (editor builds) Edit chart (a campaign song not beaten yet has no PLAY, on its row or in the details, which say why instead: `TrackRadioUtils::LockedLine`, the rows' `locked` and `detail_lock_text`); when the server's `Version` differs from the one noted at download it also gets **Update** (`RefreshInstallState`). Rows carry the source badge and *DS READY* for charts made in the Track Editor.
3. **Art:** covers are prefetched one at a time into `Assets/DLC/.catalogue/<FolderPath>/<art>`; rows show `img/track-bg.png` until theirs arrives. The library scan ignores dot-folders.
4. **Download and update:** `download(index)` / `update(index)` queue every file of `FilesInFolder` into `Assets/DLC/<FolderPath>/`, ahead of the art prefetch; the row shows `Downloading n/m`. Sizes are checked; a new song that fails is deleted, a good one is registered and played on the radio (`PlayLatestTrack`), an updated one reloaded.
5. **Preview:** on a song that isn't installed, Preview fetches its main mix into the catalogue cache and the radio plays it as a guest (`QueuePreview`, `TrackRadio::PlayGuest`).
6. **Remove:** asks once in the details panel, then deletes the song's folder (`RemoveInstalled`). The other songs' library indices are re-resolved.

All network work runs on one worker thread, one `Transfer` at a time (`Web::DownloadFile` per file); `Update` polls it and does every model and database change on the main thread. Sorting and filtering are the library's (`TrackListSort`, `TrackListFilter` through `TrackDatabase::FilterForSource`). The details panel also has the *Hear the original on* links.

**On the laptop** (2026-12-02). In the hideout the page is on the laptop's screen in the room, not a scene of its own:

- **The entity.** Each room's "Laptop Screen" box carries `UIDocument` (`Assets/UI/DLC.rml`, hidden), `UISurface` (1600 x 1035, `DpRatio` 1.25, the box's -Z face; the engine side is `Engine/Docs/UI-RmlUi-and-ImGui.md` → In-world surfaces) and `DLCMenuController` with `StandAlone` false. `Tools/Hideout/hideoutgen.py`'s `laptop_page` adds them; the four room scripts call it, and `make_hideout.py` writes the rooms.
- **Opening.** `Hideout::Load` gives each Laptop station the nearest `UISurface` within 1.5 m (`Station::Screen`). Picking the station frames that screen square on, filling 90% of the picture (`Hideout::PoseOfScreen`, the station's field of view) instead of the side-panel pose. On arrival `Hideout::Update` returns `Action::OpenDLC`, and `MainMenuController::SetStoreOpen` hides the menu's own document, shows the laptop's (the page appears on the screen) and calls `DLCMenuController::Open`. MenuCore hands the controller over each frame (`SetStore`); a room without a laptop page still loads `DLC.lvl`.
- **Loading.** Nothing is fetched until the first `Open`: it fills the model and starts the index fetch. Closing keeps the catalogue, and downloads and art carry on while the laptop is closed (`Update` pumps the worker either way).
- **Input.** The mouse works on the screen itself (the engine casts the cursor onto it). Keys, the gamepad and the kit go to the page while it is up.
- **Back.** Back (Escape, crash, gamepad East) or the page's Main Menu link asks to close (`TakeCloseRequest`): the page hides, the wallpaper comes back and the camera returns to the overview. Installed songs closes it and opens the library (`TakeLibraryRequest`). The library's Download songs (`download_songs`, `TrackListMenuController::TakeStoreRequest`, `MainMenuController::GoToStore`) closes the library and flies to the laptop. The library's Refresh songs (`refresh_songs`, `TrackListMenuController::RefreshSongs`) runs `TrackDatabase::Rescan` and lists again, so songs copied into `Assets/DLC` while the game runs show up without a restart; the button then says how many were new or gone.
- **`DLC.lvl`.** Its controller is `StandAlone` (the default): open from its first update, Back loads `MainMenu.lvl`, Installed songs loads `TrackList.lvl`.
- **Known.** The radio widget overlaps the details panel's foot, as it does on the full-screen page. The laptop model's hinge blocks cover part of the footer line.

### Slot machine (`slots`)

`Assets/UI/Slots.rml` (with `Slots.rcss`) is DRUM ROLL, the hideout's slot machine, driven by `SlotMachineController` and shown on the cabinet's own screen in the room: a `UISurface` page of 1280 x 960, opened and closed by `MainMenuController::SetSlotsOpen` the way the laptop's store is (On the laptop, above). The rules, the money, the model's keys and the capture flags are in `Docs/Hideout-and-Progression.md` → The slot machine. Two things about the page itself:

- **The grid is moved from C++.** Each of the 20 cells binds a `transform` string (`cell.xf`: a `translateY` in dp and a `scale`), written every frame while a spin plays; the grid's box clips what is above it, so symbols fall in over its top edge. `.cell` is 132dp square, which `kCellDp` in the controller has to match.
- **It is laid out in absolute dp for its own screen**, not for the window: the surface's dp ratio is 1, so 1dp is a pixel of the 1280 x 960 target whatever the player's window is.

The results screen's `result_funds` line ("The band fund: +$86 ($1,326)") and the hideout header's `hideout_funds` are the band fund's other two appearances (`Docs/Hideout-and-Progression.md` → The band fund).

### Pause menu (`in_game`)

Escape or Resume toggles the overlay (in editor builds **Shift+Escape**: plain Escape belongs to Havana, which frees the mouse and hands input to the editor while the song keeps playing; the `pause_hint` model value shows the right key, and the results screen's leave-for-library key follows the same rule) and fires `InGamePauseCurrentTrack` / `InGameResumeCurrentTrack`; `NoteHighwayCore` also stops ticking while paused. In song practice the menu has SPEED AND LOOP under Resume (the practice panel, below), and before the first pass Resume reads START. Restart raises the same `retry` event as the results screen's Retry: it reloads `Assets/Example.lvl` and launches the song again from its lead-in (a practice lesson or a calibration starts over the same way). In a one-sitting story set both buttons read START THE RUN AGAIN (`restart_label`, `retry_label`) and start the set again from its first song (`GigSession::StartOver`), since a song of such a set can't be replayed on its own. Options has two tabs (the engine's `tab:` action, no model key): **Game** holds master volume, the two delay sliders, the metronome and highway speed (saved on Back), and **Graphics** is the main menu's Graphics tab again (the same player-settings actions, so the two always agree and changes save themselves). Exit returns to the library (to the lessons after a practice lesson, to the hideout from a gig or from song practice started on the results, the gig board or the records station) and drops a song practice request (`InGameMenuController::LeaveSong`), so the song played next from the library is a real play. The controller focuses the right button after each panel change so a gamepad can drive it. Resuming pulls the song back two seconds and fades it in (`Docs/Gameplay-Note-Highway.md`). If the MIDI device is unplugged mid-song the controller pauses and the menu says so (`midi_notice`); it also says when the device is back. In editor builds **F4** opens the song in the Track Editor.

### The crowd meter and the results (`in_game`)

`NoteHighwayCore` fills these; `Docs/Gameplay-Note-Highway.md` → Failing a song has the rules and the full list of model values.

- **The meter** is not on this page: it is a strip of lights on the highway's right rail (`NoteHighwayCore::BuildCrowdMeter`), like the streak strip on the left.
- **FAILED** (`#hud-failed`, `song_failed`) covers the highway for the 1.8 s the music winds down.
- **The results** (`#results`) gain a verdict for a campaign song (`#results-verdict` with the class `beaten`, `short` or `failed`; `verdict_detail`, `verdict_note`), NEXT SONG only when the song is beaten (`gig_next`), and PRACTISE IT after an unbeaten run (`can_practise`, the `practise` event: `InGameMenuController::PractiseSong` ends the gig and plays the song as song practice, opening on the practice panel with the section the run went wrong in picked; below it `practise_focus` says which section and why). After an unbeaten run the screen opens with PRACTISE IT focused, so one accept (Enter, a gamepad's South, the snare) takes it. CONTINUE raises `exit` now instead of loading the library itself, so the controller can drop a practice request on the way. The screen scrolls when it is taller than the window.

### Song practice panel (`in_game`)

Song practice (a library song slowed down, looping sections, nothing recorded: `Docs/Gameplay-Note-Highway.md` → Song practice) is set up on `#practice-panel`, inside the pause overlay. `InGameMenuController` owns it:

- **Before the first pass.** A run whose `PracticeRequest` has `Setup` (every menu way in sets it) pauses at once and opens the panel (`practice_setup` = 1): the button reads START, and the pause menu behind it (Escape or BACK) reads START for RESUME too. Starting clears `Setup` from the pending request, so Retry and Restart go straight in with the same settings.
- **In the song.** The pause menu has SPEED AND LOOP (`practice_open`, only in song practice); the button reads RESUME, and RESTART LOOP (`practice_restart`) starts the loop over from its count-in.
- **What it holds.** The speed as - / + in steps of 5 (`practice_speed(steps)`, 50 to 100%, `practice_pick_speed`), the pitch (the `practice_pitch` event toggles `practice_pick_pitch`: Pitch: KEPT or LOWER), the song's sections as a grid of buttons (`practice_sections`: `index`, `name`, `detail` (start time and note count), `selected`, `focus`), the loop's name and note count (`practice_pick_loop`) and WHOLE SONG (`practice_whole`). Picking a section (`practice_section(i)`, `PracticeSession::PickSection`): with no loop it is the loop; outside the loop the loop stretches to it; an end of the loop is given up (the only one: no loop); a section inside starts a new loop of itself. After a failed campaign song `practice_reason` says why the loop was picked and that section keeps a gold border (`focus`).
- **When it applies.** The picks are held in the controller and reach the highway in one call as the song resumes (START, RESUME, RESTART LOOP): `NoteHighwayCore::ApplyPracticeSettings`. BACK, or Escape, on the panel goes back to the pause menu and drops what was picked; before the first pass the pause menu's START still starts the run, on the request's settings.
- **The HUD** (`#hud-practice`, top left, no clicks) shows the speed, the loop, the pass, the last and best pass and the change, the count-in and the pitch note while it plays. The results of a practice run list the passes and add SPEED AND LOOP (`practice_setup_again`), which plays the song again opening on the panel.
- **The way out** (Exit, the results' Continue) goes back to the library, or to the hideout when the request has `ReturnToHideout` (PRACTISE IT on the results, PRACTISE on the gig board, PRACTISE IT on the records station).

Every key and the list are registered in the controller's first update. The panel is buttons only (`nav: auto` from `Drumsmith.rcss`), so a keyboard, a gamepad and the kit move through it like the other menus; the first focus is START or RESUME.

### HUD text and the first frame it shows (`in_game`)

The HUD's labels are outlined or shadowed (`font-effect` in `InGameMenu.rcss`) and most are hidden under a `data-if` until they are needed: the judgement and its timing, the lyric lines, the caption, FAILED. RmlUi builds a font's glyph textures the first time they are drawn, so the first judgement of a song used to cost a frame (9.8 ms of main-thread work against 3.3, in every run of a capture on the development machine). The engine now builds them when the document loads (`RmlUiCore::WarmText`, `Engine/Docs/UI-RmlUi-and-ImGui.md` → Text warm-up).

- `NoteHighwayCore::UpdateLyrics` hands the song's lyric lines, title and artist to `WarmText` once per song (`m_lyricsWarmed`), so an accent or a curly quote in a lyric doesn't rebuild the lyric line's textures the first time it is sung.
- Not covered: a story caption's characters (`VenueShow::StoryCaption` is asked by time, not listed), and text sizes that change with the window (`vh` units) after a resize.

### Practice (`practice_menu`)

`PracticeMenuController` lists the lessons of `Assets/Practice/Lessons.json` by category, with the chosen one's description, pattern, tempo (a slider and -5 / +5, remembered per lesson in `GameSettings::PracticeTempos`) and length (8, 16 or 32 bars). START builds the lesson's chart and click track (`Practice::Begin`) and loads the gameplay scene with `LaunchPlayTrackEvent::TrackID` set to `Practice::kTrackId`. The songs listed under a lesson have no PLAY while they are campaign songs not beaten yet (RADIO ONLY, with `LockedLine` in their detail line). `Docs/Practice.md` has the rest.

### Track stats and vocal test

Nothing records play statistics, so `TrackStats.rml` says so and offers Back. `Vocals.rml` shows the pitch meter `VocalsTestCore` writes into the `vocals` model (`pitch`, `meter`, `listening`); the core now survives a missing test vocals file instead of dereferencing a null channel.

### Editing pages

`.rml`/`.rcss` edits hot reload in the running game. The editor's UI designer (Window > UI Designer) can edit a loaded page in place (`Engine/Docs/UI-RmlUi-and-ImGui.md`). To check a page without a window: `./Engine/Tools/NixEnv.sh env -u NIX_CC ./Engine/Tools/Headless.sh ./.build/Game_linux_Debug/Game_EntryPoint_x64 --scene Assets/DLC.lvl --frames 400 --screenshot out.png`. Clicks need the editor: a flow of `play`, `ui-click #settings`, `screenshot ...` run with `Havana --scene Assets/MainMenu.lvl --editor-exec flow.edscript` (`Engine/Docs/Editor-Havana.md`). Escape can't be scripted (`Input::WasKeyPressed` reads SDL, not simulated keys).

## Caveats & Fragility

- **The library's room has only been seen in stills.** The page's layout over the room was checked at 1600x900 only; a narrow window squeezes the list (45%) harder than it did (69%), and long titles cut sooner.
- **RmlUi has no default stylesheet.** `Assets/UI/Drumsmith.rcss` makes `div`, `h1`-`h3` and `p` blocks; anything else is inline. Bare text inside a `display: flex` container renders nothing: wrap it in a `span`. The `disabled` attribute does nothing on a `button`; use the `.disabled` class. Transition tweens are RmlUi's names (`cubic-out`, `sine-in-out`), not CSS's `ease`.
- **An image path must name a regular file.** A `TrackData.txt` with an empty `AlbumArtFileName` gives the track a folder as its art path; the engine's VFS reader aborts on a directory (ext4 reports a huge size). `ArtSource` checks `Path::IsFile`; do the same for any new image source.
- **Model keys added late reload the document** (see the controller pattern). Add new bound keys to the controller's `PopulateModel`.
- **The DLC worker joins on scene change.** Leaving the DLC page mid-download waits for the file in flight to finish (the queue is dropped). `Web::DownloadFile` has no cancel hook.
- **Partial downloads still register.** A failed multi-file download leaves whatever arrived in `Assets/DLC/<song>/`; the song registers only if every file succeeded, but the next scan picks the folder up if `TrackData.txt` landed (`Docs/Songs-and-DLC.md`).
- **Tab is focus navigation, not the flyout.** The old pages opened the sort/filter flyout on Tab; RmlUi uses Tab (and the dpad) to move focus, so the footer button and Escape are the only ways to open and close it.
- **`MenuCore` ticks controllers by type.** A new controller must be added to its `Update`, and a new menu scene must declare `MenuCore` in its `Cores`, or the page stays static.
- **MIDI devices are matched by name.** The settings panel stores the chosen device's name; two devices with the same name are indistinguishable (`Docs/MIDI-and-Pads.md`).
- **Space and Enter also press the focused button.** Binding one of them to a pad would click the pad's Key button again, so `bind_key` / `bind_midi` events are ignored for 0.3 s after either is bound (`m_bindIgnore`).
- **A server check in flight is joined on scene change**, like the DLC worker.
- **The music links open the system browser** (`SDL_OpenURL`); nothing checks that the search finds the song.
- **Leftovers:** the Vue project (`Game/ui/`) and the old HTML/CSS/JS under `Assets/UI/` are unused and ship with the assets until deleted.

## Related Docs

- `Docs/Game-Architecture.md`: events the controllers fire, the settings table
- `Docs/Audio.md`: the radio the widget drives
- `Docs/Songs-and-DLC.md`: the index format and the download flow behind the DLC page
- `Engine/Docs/UI-RmlUi-and-ImGui.md`: documents, models, inline actions, the designer and hot reload
