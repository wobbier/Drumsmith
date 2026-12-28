# Venue Authoring

> Checked the `own/` wide shots on 2026-12-22 with the working tree based on eb1a9fb and engine 2900ad4. The tests cover the director and the generated highway. Reviewed frames from fixed-step Vulkan captures of the Harmonix chart.

> `VenueInfo.Picture` (the Ascii picture) and the Mainframe test venue against the working tree of 2026-12-12: three headless stills (lavapipe, 1259x1080), compiled for Vulkan and GLSL only. Not watched in motion, not seen on a GPU, and never with the note highway up.
> `VenueHold`, a `VenueSpot`'s `Flag` and `Station`, the story tracks `stretch_`, `split_`, `gather_` and `swirl_` (the last three on 2026-12-12: still sequences only), spoken lines mouthed from the lyrics, and Contact's ring drive desk, opening shots and stretch against the working tree of 2026-12-11 (late night): still sequences on an RTX 4090 under Xvfb, two short autoplay runs with the highway up, the unit tests. Nothing watched in motion or heard, and nothing played on a kit.
> The story flags `hud_decays` and `meter_taken` (the highway coming apart) against the working tree of 2026-12-13: still sequences of Contact on an RTX 4090 under Xvfb with autoplay; the crowd meter's strip only with a capture-only hack that armed a meter in a preview (a seek leaves a run without one). Nothing watched in motion or played on a kit.
> The story flags `band_kit_decays` and `taken_`, and Contact's order of destruction (the booms and walkway outside the window first, from an outside shot on the tremor; the window; then the house a guest at a time and the plates) against the working tree of 2026-12-11 (night): still sequences on an RTX 4090 under Xvfb. Nothing watched in motion or heard, and nothing played on a kit.
> The `haze_` story flag, the pull's look ahead, the night-sky dome (`NightSky` graph) and Contact's gyroscope, its floor of the multiverse and its `worm_under` shot against the working tree of 2026-12-11 (later the same day): stills and still sequences on an RTX 4090 under Xvfb, the unit tests. Nothing watched in motion or heard.
> The story flags `band_pulled` / `band_adrift` / `band_stripped` / `band_kit_taken`, `rush_` (and `VenueStory`'s `Rush`), `far_`, a story song's `NotesUntil`, and Contact's ending as rebuilt on 2026-12-11 (debris that keeps clear of the band and the cameras, the stage in layers, the fall down the tunnel in phrases, the crash, the multiverse) against that day's working tree: stills and still sequences on an RTX 4090 under Xvfb, one unattended autoplay run across the cut, the unit tests. Nothing watched in motion or heard.
> `VenueLens` (the traced hole, `SeenFrom`, the lens's overscan and the fringe pass), the story flags `lens_` / `cross_` / `cross_off` / `red_` / `ride_`, `crowd_gone` / `crowd_back` and `tv_off`, stepped track keys (`!`) and `VenueBeat`'s `Param` (Contact's ending in StoryEventHorizon) against the working tree of 2026-12-11: stills and still sequences on an RTX 4090 under Xvfb and unattended autoplay runs, nothing watched in motion (how hard `ride_` 180 shakes is a guess); the lens graphs compiled for Vulkan, Metal and GLSL, not for Direct3D.
> VenueFx and the crowd's PosedRows / RowsFrom / --crowd-size (DRU-67, DRU-66) against the working tree of 2026-12-02, headless stills only (lavapipe).
> VenueCrowdKeepOut and VenueCrowdArea's Outline (DRU-71) against the working tree of 2026-12-02, unit tests and headless stills only (lavapipe).
> Verified against game commit 6840e53 (the venue scene commits DRU-57 to DRU-61), 2026-11-17. Headless (lavapipe) captures only. Engine submodule as pinned in that commit.

A venue is the room the band plays in: the stage, the crowd's floor, the lights and the camera positions. Since 2026-11-17 a venue can be a **scene**, an ordinary Havana level (`.lvl`) with a handful of marker components that say where the game puts things. This guide is for modders and artists making one. How the show behaves once a venue exists (band, crowd, hype, cameras) is in `Docs/Venue-and-Band.md`; the light cues are in `Docs/Stage-Lighting.md`.

## What a venue is

A venue is a folder with two files:

- `venue.json`: the catalogue entry. Keys: `Name` (shown in the menu), `Author`, `Scene` (the `.lvl` file name in the same folder), `Version`, and optionally `Preview` (an image in the folder), `Hidden` (true keeps it in the registry but out of the menu; the Template is hidden) and the ambience keys below.
- the scene `.lvl`: the geometry, lights and markers.

**Ambience.** A venue can play a sound while a song loads and counts in, a crowd waiting for the band, which eases out over the song's first seconds:

| Key | Default | Meaning |
|-----|---------|---------|
| `Ambience` | none | The sound: a file in the venue's folder, or an `Assets/` path for one venues share (the Backyard's is `Assets/Sounds/crowd.mp3`). Streamed and looped, and started from a random point each play, so a long recording gives variety. |
| `AmbienceVolume` | 1 | 0 to 1. |
| `AmbienceFade` | 8 | Seconds from the song's start to silence. |

It plays in a game (and Play in Havana), not in the Track Editor's preview, and pauses with the pause menu. Only scene venues have one; the three built-in rooms have none. `check_venue.py` checks the file exists. Code: `VenueAmbience` (`VenueRegistry.h`), `VenueShow::StartAmbience` / `UpdateAmbience`, and `Docs/Audio.md` → Venue ambience.

The three built-in rooms (Arena, Club, Festival) are not scenes: they are procedural, built from `VenuePlan::ForStyle(0..2)` (`Game/Source/Venue/VenuePlan.h`). A scene venue goes through the same pipeline: the loader (`VenueScene`) reads the markers into a `VenuePlan`, and the show code builds the band, crowd, lights and screens from that plan, so a scene venue is not a second code path for the show.

## Where venues live

| Place | Id | Notes |
|-------|----|-------|
| `Assets/Venues/<Id>/venue.json` | the folder name, e.g. `Backyard` | Shipped venues. Read through the virtual file system. |
| `<song folder>/Venue/venue.json` | `song:<folder>` | A venue that belongs to one song. |
| A mod's `Assets/Venues/<Id>/` | the folder name | Mods overlay `Assets/...`; see `Engine/Docs/Modding.md`. |
| `Mods/Campaign/Assets/Venues/Story*/` | the folder name, e.g. `StoryHell` | Story mode's venues, in the campaign mod (`Docs/Hideout-and-Progression.md` → The campaign mod). Same logical paths (`Assets/Venues/StoryHell/...`) in scenes; the generators write there through `venuegen.venue_folder`, and the editor opens and saves them in place. |

`VenueRegistry` (`Game/Source/Venue/VenueRegistry.h`) scans these. A folder with bad JSON or a missing scene is skipped with a log line, not an error.

## How a venue is chosen

`ChooseVenue` / `ChooseForSong` apply these rules in order and the first that gives a venue wins. The rule is logged once per build.

1. `--venue <value>`: a registry id, `Arena` / `Club` / `Festival`, or a path to a `.lvl`.
2. `--venue-style N`: a built-in room.
2a. The gig being played's venue (`Docs/Hideout-and-Progression.md` → Gigs).
3. If the **Song Venues** setting (`SongVenues`, default on) is on: the song's `Venue` field in `TrackData.txt` (a venue id or a room name), then the song's own `Venue/` folder.
4. The player's pick in Settings (`VenueId`, set from the menu's Venue tab).
5. The `VenueStyle` setting (Arena / Club / Festival / Random), as before.

Rules 4 and 5 only pick venues free play has unlocked (`Progression::VenueOpen`, `Docs/Hideout-and-Progression.md` → Venues in free play): a locked pick falls back to an open room, else the first open scene venue.

F7 and `--venue-swap-every` cycle Arena, Club, Festival, then each non-hidden scene venue, then back to Arena; an F7 pick wins over `--venue-style`. F4's **Venue > Venues** debug panel (not in Retail) jumps straight to any of them, hidden ones included when *Hidden venues* is ticked.

## Units and axes

Everything is in metres, in **venue space**: positions are relative to the venue scene's root (the game parents the scene under the venue root at `VenueLayout::kVenueOrigin`, so author as if the venue sat at the origin).

- **+x** is the crowd's right.
- **+y** is up. The floor of the main crowd is usually y = 0.
- **+z** runs from the crowd toward the band and the back wall.
- The crowd faces +z. The band faces -z, back at the crowd.

```
            back wall / house            +z
   ------------------------------        ^
   |  Keys     Drums(riser)       |      |
   |       Guitar      Bass       |      |
   |            Vocals            |      |
   |------------ stage edge ------|      |
   |   crowd areas (face +z) ...  |      |
   |                              |      |
   |           desk (DeskZ)       |      |
   ------------------------------        |
   <-- -x         0         +x -->     (z = 0 near the front of the stage)
```

Each marker's position, rotation and scale come from its entity's Transform. Rotation is Euler degrees. A camera, a Light and a `VenueCameraSpot` look along local +Z (positive X rotation pitches down); a `VenueSpot` performer faces local -Z; a `VenueCrowdArea` faces local +Z. A fresh entity with identity rotation therefore already faces the right way for a spot (the crowd), an area (the band) and a screen (the crowd).

## The markers

All of them are in Havana's Add Component menu under **Venue**. They are reflected components, so the inspector and the `.lvl` serialization come for free. Source: `Game/Source/Components/Venue/VenueMarkers.h`.

A scene with **no `VenueInfo` or no Drummer `VenueSpot` is not a venue**: the game logs why and uses the room it would otherwise have picked.

### VenueInfo (exactly one, required)

Names the venue and describes the room the director and lights work in (the numbers mirror `Director::Room`).

| Field | Default | Meaning |
|-------|---------|---------|
| `Name`, `Author` | | Free text. |
| `Outdoor` | false | Out of doors: sky, moon and the thinner haze. |
| `RoomBack` | -1000 | z of the back wall behind the crowd (the crowd side). The default means no wall. |
| `RoomCeiling` | 1000 | y of the ceiling. The default means none. |
| `RoomHalfWidth` | 30 | Half the room's width. |
| `DeskZ` | -22 | z of the sound desk: where the crowd's far edge and the Desk camera sit. |
| `BuildStage`, `BuildSet`, `BuildRig`, `BuildFx` | false | Also add the built-in stage deck, set dressing, light rig, or effects. Each switch defaults to false. `BuildFx` adds the stock effects at their standard positions. For a stock effect at a place of your own, add a `VenueFx`; for a burst of your own particle system at a specific prop, a `VenueAccent`. |
| `AmbientColor` | black | Indoors: the colour the camera clears to; also lights the room a little (black leaves a faint grey base). |
| `FogColor` | (0.01, 0.01, 0.015) | The light the haze scatters; lifts whatever is far off. |
| `FogStartDistance` | -1 | Metres of clear air from the camera before fog begins. Use 0 to start at the lens, or -1 to keep the room and lighting defaults. The maximum distance is 500 m. |
| `FogMaxOpacity` | -1 | Maximum fraction of the background obscured by fog, from 0 to 1. Use -1 for the room default (0.55 outdoors, 0.9 indoors). |
| `Haze` | 1 | The venue's fog density: how thick the haze hangs, as a multiplier on the show haze's (`StageLights`: `PostProcess::FogDensity` is 0.016 a metre, 0.03 in a chart's `[FogOn]`, times this; outdoors times 0.45 more). |
| `Exposure` | 0 | Stops added to every shot's exposure in this venue (`Director::ApplyGrade`, and the program feed on the screens), on top of the looks and the close-up pull-down: +1 twice as bright, -1 half. 0 is the built-in rooms' exposure. |
| `SkyTime` | 22 | Outdoors: the night sky's hour, 0 to 24 (20 is dusk). The greybox Backyard uses 21. |
| `MoonBrightness` | 1 | Outdoors: the moon's brightness. |
| `CloudCoverage` | 0.25 | Outdoors: how much of the sky is cloud. 0 runs no cloud pass, which saves about 0.24 ms at 5120x1440 on an RTX 4090. At night the clouds light almost nothing and only hide stars. The Backyard uses 0. |
| `HazeFroxels` | false | Light the show's haze from the froxel grid (compute) instead of the per-pixel march. On the Backyard at 5120x1440 on an RTX 4090 the frame went from 5.3 to 3.1 ms (RenderDoc-serialised), and the haze looked nearly the same (RMSE 0.004; the glow under the canopy is a little softer and wider). Narrow beams come out softer, so it suits an outdoor haze more than a club full of crisp beams. Backends without compute fall back to the march. The Backyard uses it. |
| `Footage` | Broadcast | Who filmed the live show. `Broadcast`: the director's crew. `Camcorder`, `Phone` or `Mixed`: only the guests, from the `guest/` camera spots, on 2000s camcorders, flip phones or both (`Docs/Venue-and-Band.md`, Found footage). The music video always has the real cameras. Backyard Party uses `Broadcast` with optional guest coverage via `--venue-footage mixed`. |
| `Ride` / `RideUntil` | 0 / empty | The venue is on the move (a stage on a truck at speed). Every camera rattles with the road, heaves and leans on its suspension and takes a bump about once a second, this hard (1: a fast highway), until the story flag `RideUntil` is set (empty: always). Aerial (`heli`) story shots are left out (`Director::SetRide`). A song's `ride_<percent>` story flags take over from both (VenueStory, The shake). |
| `WindDirection` | (0, 0, -1) | Direction the air blows **toward** in venue space. +Y blows up and −Z blows toward the crowd. Length is ignored. A zero vector gives still air. |
| `WindSpeed` | 0 | Mean air speed past the stage in m/s, from 0 to 200. Zero disables wind. Works indoors and outdoors. |
| `WindGust` | 0 | Fractional speed variation from 0 to 1. At 0.12, speed varies by up to 12% and the direction wanders slightly. Zero keeps both steady. |
| `WindFrom` / `WindUntil` | empty | Start and stop story flags. Leave either blank for wind from the beginning or through the end. A named start flag must be set for wind to blow. |
| `KeepRed` / `KeepBlue` / `KeepWarmth` | 0 | What a look that takes the colour out (the black and white concert look, sepia) leaves in colour in this venue: how much of the reds and blues, and how far the reds reach into orange and yellow (0 pure red, 1 fire). Hell keeps its reds (`Director::SetColorKeep`, the engine's `SaturationKeep*`). |
| `LightsFrom` / `LightsUntil` | empty | Story flags between which every look keeps reds, blues and fire together: the police lights and the burning rig at a crash. Either may be empty (from the start, to the end). |
| `QuietLook` | true | A chart with no looks of its own plays its intro, bridges and breakdowns in the black and white concert look (`Director::BuildFallbackLooks`). Off: this venue stays in colour through them. The three afterlife venues turn it off: black and white with the police lights and the fire let through looked bad on Free Bird's opening. A chart's own looks still play. |
| `Picture` | Film | How the venue's picture is drawn. `Film`: as shot. `Ascii`: as text on a terminal (the post graph `Assets/ShaderGraphs/Venue/Ascii.shadergraph`, after the tone map and the camcorder's pass): the screen is a grid of character cells, each a glyph of a built-in 5x7 font, the denser the brighter the scene is under it and in the scene's colour there, and a cell just outside a silhouette (a step in depth) is a line along it (`\|`, `-`, `/`, `\`). The text needs light to read: a dim scene is mostly dots. The note highway and the HUD are not part of it, and neither are the venue's screens' own feeds. About 80 rows of text down the screen (`--venue-ascii-rows N` tries another); `--venue-picture <film \| ascii>` tries it in any venue. The graph's other properties (`Gain`, `EdgeStep`, `Backdrop`, `Mono` / `Tint` for one-colour text, `Mix`) are its defaults: nothing sets them from a venue or a story flag yet. Its source is `Tools/Venues/graphs/Ascii.glsl`, its font `Tools/Venues/ascii_glyphs.py`. The Mainframe (`Tools/Venues/make_mainframe.py`) is the test venue for it. |

**Wind on a moving stage.** Use the motion the band feels even when the scenery does all the moving. Kickstart My Heart blows toward −Z at 48 m/s until `wreck`. Free Bird blows upward at 72 m/s from `apex` through the road impact and stops at `landed`. In a scene generator, pass the settings to `Scene.info` as `wind_direction`, `wind_speed`, `wind_gust`, `wind_from` and `wind_until`.

`VenueShow::GetWindVelocity()` gives character and prop animators the same velocity in venue space for the whole frame. Gusts follow the song clock, including pauses and seeks. The **Venue > Venues** debug panel shows the speed and XYZ components for a venue with wind enabled.

Band members brace against the wind before reaching for instruments. On a fursuit the ears, crest and tail also bend and flutter as the performer turns. A `VenueFigure` dressed as a band member gets the full wind, including the singer out on the hood. Figures with their own outfits, including the police, keep their authored poses.

### VenueSpot (the Drummer required, the rest optional)

`Member` is `Drummer`, `Guitar`, `Bass`, `Vocals` or `Keys`. The position is the performer's **feet** (so a raised riser's spot has the riser's top as its y). The performer faces local -Z; yaw the entity to turn them. A member with no spot is absent from the band. The drum kit arrives as one unit at the Drummer spot, about 2.5 m wide and 2 m deep in front of the throne; plan clearance for it. The instrument, mic stand, follow spot and the director's shots of that member go with the spot.

`WindExposure` scales the air speed at this spot from 0 (sheltered) to 1 (fully exposed, the default). On the highway, the driver gets 0.1 and the bassist at the open window gets 0.4. The roof and trailer get 1. Pass `wind_exposure` to `Scene.spot` in a scene generator.

For a seated guitarist, bassist or singer, set `SeatHeight` on the spot to the height of the hip joints above its feet, in metres. The player stays on that mark through solos and vocal gaps. String players keep their instruments, and the singer uses a handheld mic and reaches forward with the other hand. These marks omit the standing backline.

`PowerStance` plants a standing guitarist or bassist wide (feet well apart, knees bent and dipping on the beat, leaning back into it) and keeps them on their mark through solos: for a spot with nowhere to walk, like Kickstart's guitarist on the truck's roof. `Gear` off leaves out the amp, wedges and mic stand of a stage spot (only the player and what they hold).

**A spot for one song.** `Flag` names a story flag: the spot is the member's only in a story song that has that flag (set before it, at its cue or in any of its moments), and there it takes the place of their plain spot, whichever the scene lists first. Give the song a moment at `start` with a flag of its own. The venue is built again for each song of a set, so the member is simply somewhere else for that one. StoryEventHorizon's singer has a second spot flagged `at_the_desk`, Contact's.

**A station.** `Station` is a member at a desk, a console or a lectern: they never leave the mark (a singer doesn't walk out between lines), hold no mic and play no percussion, look down at it between lines and up to speak, and their hands are free for the scene's `VenueHold` markers (below). Turn `Gear` off as well, or the mic stand and wedges go up in front of it. Only the singer has a station's pose so far; anyone's hands go to holds.

**Spoken lines.** A chart with lyrics but no sung notes (a recording, a talkie) has the singer mouth each syllable where the lyric is (`Band::NotesFromLyrics`), where they used to sing three beats in four through its sections.

**A spot that moves.** A spot under something that moves (a looping clip, a story clip) carries its member with it: the body, the instrument and the kit or amp go where the marker is each frame and turn with it (`VenueShow::CarrySpots`, `Band::Carry`). The body rides it on a spring: when the marker jolts, the member is a moment behind, thrown a little up off it and swayed against the lurch, and comes back (the drummer half as much, over a kit that stays put). Kickstart's rig works this way: the drummer's spot is on the trailer, which swings on the tractor's fifth wheel, and the others are on the tractor; both bodies bounce over road bumps and the jump's landing on clips of their own. Spots that never move cost nothing: they are left to the plan.

### VenueHold

Something a band member's hand is on: a lever, a dial, a fader, a rail (`VenueShow::UpdateHolds`, `Band::Hold` / `ApplyHolds`). While the entity is on show, the member's hand goes to its origin and stays on it as it moves: the palm toward its local -Y (down on to it), the fingers along its local +Z. So a hold on a dial that a clip turns turns the wrist with it, and one on a lever is thrown with the lever. It is on show unless a `VenueStory` group above it is hidden (or it is switched off): put each under a `Show` group with the flag that puts the hand on and `Unless` the one that takes it off. The hand takes 0.45 s to go over to a hold or come off one, keeps to a hold that moves, and goes straight across between two; with two on show for one hand the later in the scene has it, so list a resting place first and what interrupts it after. The arm is two-bone IK from where the hand was: keep a hold within about 0.6 m of the shoulder (1.39 m over the feet, 0.19 m out) or the arm goes straight and stops short. Once the band is stripped (`band_stripped`) or in the air, hands are on nothing.

| Field | Default | Meaning |
|-------|---------|---------|
| `Member` | Vocals | Whose hand. |
| `Hand` | Right | `Left` or `Right` (their own). |
| `Grip` | 0.5 | How far the hand closes: 0 an open hand laid on it, 1 a fist round it. |
| `Watch` | 0 | How far their head turns to look at it while they hold it, 0 to 1. |

`venuegen.Scene.hold( name, parent, pos, hand, member, rot, grip, watch )` writes one; `spot( ..., flag=, station= )` the spot. Contact's desk has seven (`Tools/Venues/story_event_horizon_desk.py`): both hands on its rail, the right on the dial four times, the left on a lever once.

### VenueCrowdArea

A floor rectangle the crowd fills. Position is the centre and its y is the floor height (a roof or a rise works). Scale x and z are the full width and depth in metres (y is ignored). Faces local +Z, so identity faces the band.

| Field | Default | Meaning |
|-------|---------|---------|
| `Figures` | Mob | `Mob`: the cheap instanced figures (bob, jump, hands and lights up), for the back. `Posed`: the full figures the built-in rooms put in their front rows, each with its own moves, cheers, phones and lighters, and the crowd surfer (behind the first posed area's front rows). Posed figures cost more: keep them to the people near the stage (the Backyard's three front knots are 85). |
| `HeadCount` | 60 | People at a full house. |
| `DanceFloor` | false | On posed areas, alternate beat-timed jumps across the combined dance floor during loud sections and crowd lifts. Every fourth four-beat bar brings both sides up together. |
| `Jitter` | 0.5 | Spread from the grid position as a fraction of the spacing: 0 a neat grid, 1 a loose mob, 0.5 normal. |
| `PosedRows` | 0 | On a `Mob` area: its first this many rows from the front edge are posed figures instead, the rest stay mob, as the built-in rooms' front rows stand before their back of the house. The rows take as many of `HeadCount` as they hold (a figure every 0.58 m across and a row every 0.64 m, thinning toward the back: about 0.7 of those spots filled), the mob behind the rest. One rectangle instead of two. |
| `RowsFrom` | PlusZ | The edge posed rows fill from and the crowd surfer is carried toward. `PlusZ`: the rectangle's +Z edge in venue space, whichever way the area faces (every venue before this field). `Facing`: the edge the area faces, the nearest of the four to the marker's local +Z: a crowd beside the stage facing in, or one behind it. |
| `Outline` | Bounds | The floor they stand on, seen from above. `Bounds`: the square around the marker's rectangle as it lines up with x and z, so a turned marker fills that square's corners too (every venue before this field). `Rectangle`: the marker's own rectangle, turned as it is. `Oval`: the ellipse inside it. |

A posed area fills the whole rectangle in rows from its front edge (`RowsFrom`) back, so face posed areas at the stage; `Jitter` is for mobs only. Rows and the mob's grid run along x and z whatever the `Outline`: a `Rectangle` or `Oval` area lays its rows across the square around it and leaves out the spots outside its outline, and a turned area's rows start from the square's edge. For holes, add `VenueCrowdKeepOut` markers.

### VenueCrowdKeepOut

Floor the crowd keeps off: a mixing desk, a pillar, a tree, a pool (DRU-71). A box or an upright cylinder centred on the entity: scale x and z are its full width and depth (a round's two diameters) and scale y its height. Parent it anywhere: it is turned and carried by its parents like any other entity (put it under the desk it guards), and it cuts the shape it has seen from above. Keep it upright: a tipped keep-out still cuts its local x/z square seen from above. It cuts a hole in every `VenueCrowdArea` it overlaps whose floor lies within its height, from 0.25 m under its bottom to its top, so a pillar 8 m tall cuts a balcony's floor as well and a desk on the ground floor doesn't.

| Field | Default | Meaning |
|-------|---------|---------|
| `Form` (Shape) | Box | `Box`: scale x/z the full width and depth. `Round`: an upright cylinder, scale x/z its diameters (unequal: an ellipse). |
| `Margin` | 0.3 | Metres of floor kept clear around the shape as well. 0.3 keeps bodies off its edge (a posed figure strays up to 0.18 m from its place in the row). |

What a hole does (`VenuePlan::CrowdArea::Holds`):
- **Mob figures** stand only on grid spots outside the holes (`CrowdArea::MobSpots`, which also leaves out the floor posed rows already stand on). The grid is spaced for the floor the area still holds, so `HeadCount` people fit in what is left.
- **Posed rows** leave out each place in a row that falls in a hole and go on either side of it and behind it (`CrowdArea::LayRows`). An area's heads come down to what its rows hold (`RowCapacity` counts around the holes), so `--crowd-size` and the default count only figures that can stand.
- **The crowd surfer** is carried along a lane clear of the holes from end to end, swaying included, when there is one (`CrowdArea::SurfLane`); the same lane for the same trip.
- **An area a keep-out covers entirely** holds nobody and is dropped.
- **The director's cameras** step out of a keep-out they would stand in below its top (`Director::Contain`), except the venue's own camera spots, which stay where they were put.

The three built-in rooms keep their `Clear` floor (the arena's desk and aisles, the festival's towers) as before: it keeps the mob off, not their posed rows. Everything stays deterministic: the same scene lays out the same crowd.

**The crowd surfer** goes up behind the front rows of the first posed area (the first `Posed` area in the scene, or the posed rows of the first `Mob` area with `PosedRows`) and is carried over the heads to its front: to the barricade on a `PlusZ` area, to the front edge on a `Facing` one, at the area's floor height plus 2.4 m. A venue with no posed figures has no surfer. The director's surfer shot (`Docs/Venue-and-Band.md` → The crowd surfer) is placed for a crowd facing the stage.

**`--crowd-size N`** sets the posed figures (`VenuePlan::SizeCrowd`): with posed figures in the venue, N is their count and every mob is scaled by N over the authored posed heads; a venue of mobs alone scales its mobs by N over all their heads. At most four times the authored mobs, and past the authored count a mob's grid packs closer to make room (`VenueShow::FillHouse`).

### VenueCameraSpot

A position the director can cut to. Position is the eye; it looks along local +Z (use `look_rotation` in `Tools/Venues/venuegen.py`, or aim it in Havana).

| Field | Default | Meaning |
|-------|---------|---------|
| `Shot` | Wide | `Wide` replaces the director's band-wide shot, `Crane` its crane move, `Desk` its long-lens shot. `Close` and `Custom` become extra cuts (about 25% of the time) of the member they point at. |
| `FieldOfView` | 55 | Vertical degrees. |
| `Roll` | 0 | Degrees the camera is rolled about the way it looks (a Dutch angle). Positive tips it to its right, so the horizon climbs to the right of the picture. The marker's own rotation only aims the camera (its roll is ignored), so 0 is level. Applied to the camera's final aim, after the director's moves on the spot (the creep, a `Crane` spot's rise, lead room), under the camera's sway; a story shot between two spots turns from one's roll to the other's the short way round. Within about 25 degrees of straight up or down it eases away (the director's steep-shot fix), and the `arrival/` walk ignores it. |
| `Tag` | | Free text to tell Custom shots apart. `own/<name>` on a `Close` spot aimed at a member: that member's close cuts (the director's near, behind, head, hands, side, hero and push framings, and a close one of nobody in particular) all come from their `own/` spots in turn (`Director::KeepToOwnSpots`), for a member the director's framings can't reach, which are placed for a stage from the crowd's side (Kickstart's singer at the wheel and bassist at the passenger window, boxed into the cab). `arrival/01`, `arrival/02`, ... on `Custom` spots make the venue's intro instead: at the start of a song, a handheld fisheye walk through the marks in tag order (1.05 s apart), then the operator stops and crash-zooms onto the band (overshoot, pull back, hold) before the director takes over. A seek past the start skips it. |

For a moving set like Kickstart, tag at least one `Wide` spot `own/<name>` to keep the director on the venue's cameras. Place the wide spots in the order you want them used. A single member's close shots rotate through their `own/` spots. The director uses the wide rotation for groups and for members without a matching camera. It leaves at least two seconds between chart cuts and skips the automatic neck, crane and big-moment moves. Story shots still take priority. Keep the wide markers visible throughout the song.

For a steady entrance like Bellwoods, use `arrival/glide/01`, `arrival/glide/02` and so on for the whole path. The first tag selects the camera style. The camera eases through the marks over the full intro with a level horizon and a straight lens. Aim the last mark at the composition you want to hold. Use the same field of view at each mark for a fixed lens.

Spots tagged `guest/<name>` (any `Shot`, usually `Custom`) are the guests' cameras in a found-footage venue (`VenueInfo.Footage`), and the only places its live show is filmed from. Broadcast venues and the music video never cut to them. Put them where someone at the party would stand with a camera, at the height they'd hold it (about 1.6 m, nearer 2 m held up over heads, 1 m sat down), aimed at what they'd film; crowds, posts and other people in the way are part of the look. Add `@dv` or `@phone` to the tag to pick the device (`guest/sofa@phone`); without it a Mixed venue picks one from the tag. Camcorders zoom (narrower than the spot's field of view, never wider than 1.25 times it), so give them a fairly wide one. Check each with `--venue-shot spot:guest/<name>` (the whole tag). Backyard Party has thirteen guest cameras in `Tools/Venues/backyard_cameras.py`.

A spot belongs to the place it stands in: parent it under that place's `VenueStory` group (or `VenueMood` prop) and the director treats it as absent while the place is hidden or below half size during a fade (`VenuePlan::CameraSpot::Shown`). A cut handed to such a spot takes the shot it would have had instead (`Director::AvoidHiddenSpot`; a guest's clip is held up in the crowd), and back when the place shows; a `Wide`, `Crane` or `Desk` spot falls back to another of its kind on show, else the director's own; a hidden `peak/` spot sits out the accent. Story shots (`story/`) are cut to whatever is shown. Hell's lake and stair-head spots (`Camera lake`, `Camera stair head` in `make_story_afterlife.py` `hell()`) are under the floor's group, so the director has them only after the band lands, never through the shaft wall during the fall; the spots it uses all song stand within 9 m of the shaft's axis.

Custom shots tagged `peak/01`, `peak/02` and so on share a venue accent in tag order. With two shots the director switches halfway through. The intro, guitar-neck and crowd-surfer shots retain their usual priority.

Use `Custom` spots tagged `cutaway/<name>` for action away from the band. The director cycles through them in scene order on automatic group shots lasting 1.25 to 5 seconds. The first can start 15 seconds into the song, with at least 20 seconds between starts. Charted cuts, member shots and crane moves stay in place. Backyard Party uses these for the pool, cup game, DJ and rooftop.

### VenueAccent

Attach this marker to a `Sequence`, a `ParticleSystem`, or both. The show starts these cues together on a chorus, a qualifying player streak, or sustained high crowd energy. A long intense passage can start another performance after 32 beats.

| Field | Default | Meaning |
|-------|---------|---------|
| `Beats` | 12 | Duration on the chart tempo map, from 1 to 32 beats. The longest cue determines how long the peak cameras cover the event. Use matching rest poses at the first and last keys and turn off sequence autoplay and looping. |
| `Particles` | 0 | Number of particles on a major peak, up to 512. An ordinary lift uses half this count. Set the particle system’s automatic emission and startup burst to zero for isolated hits. |
| `FullLightingOnly` | false | Holds this sequence at its first key with gentle or disabled stage lighting. Keep lamp tracks on a separate marked entity when people or props should animate at every lighting setting. |

### VenueFx

One of the show's effects where the scene wants it (`StageFx::Add`): a flame pot, a CO2 jet, a spark fountain, a confetti cannon or a fireworks launcher. It is the stock effect of that kind (`Docs/Venue-and-Band.md` → Hype and effects), built under the marker's entity, so it moves with whatever the entity hangs from, and while a `VenueStory` group above it is hidden it does not fire (no particles, no flame, no glow). `VenueInfo.BuildFx` is separate: it adds the stock set at the stock places; a scene may have both, either or neither.

Flames, CO2 and sparks shoot from the entity's origin along its local **+Y** (identity: straight up; tip it to lean them). A cannon blows its paper along +Y too, so pitch it toward the crowd (`rot=(-50, 0, 0)` in `venuegen` blows it out over the -z side). Fireworks burst around the entity, each of its three shells up to `Spread` metres off it (half that up and down). Leave the entity's scale at 1: the emitter takes it.

| Field | Default | Meaning |
|-------|---------|---------|
| `Kind` (Effect) | Flame | `Flame`, `CO2`, `Sparks`, `Confetti` or `Fireworks`. |
| `Cue` | Show | What sets it off. `Show`: as the stock effect of its kind: flames on the chart's `[bonusfx]` and on peaks; CO2 on lifts and peaks; sparks and confetti on peaks; fireworks on lifts (a third of the shells) and peaks (two thirds). `Peak`: only the show's peaks. `Lift`: every lift and peak (a kind the stock show keeps for peaks gets a smaller dose on a lift; flames a full burst). `Pyro`: only the chart's `[bonusfx]`. Lifts and peaks are `VenueShow::BigMoment`'s (`--venue-moment N` fires a peak every N seconds). |
| `Size` | 1 | A scale on how high and wide it reaches (0.25 to 4). |
| `Housing` | true | The stock base under it: the flame pot, the jet's box, the fountain's can. Off when the scene dresses its own. |
| `Glow` | true | Flames: the warm point light that flares with the burst (range 14 m times `Size`). Off saves the light. |
| `ColorA` / `ColorB` | black | Confetti and fireworks: the two colours it is loaded with. Black takes one of the stock pairs, a different one for each marker in turn. |
| `Spread` | 6 | Fireworks: how far from the entity a shell bursts, in metres. |

Cost: each is the stock effect's particle systems (a flame is two systems and a light; fireworks three systems of 600), so a dozen is fine and a hundred is not. Particles run on real time, not the song clock (a seek does not rewind them). `venuegen.Scene.fx( name, parent, pos, kind, cue, rot, size, housing, glow, colors, spread )` writes one.

### VenueScreen

A screen that shows a feed. The entity's scale x and y are the quad's width and height in metres; the picture faces local -Z (the same way a spot faces, so identity already faces the crowd). **The game creates the quad: author only a frame** (a box or a model around it), and keep your own geometry out of the quad's volume.

| Field | Default | Meaning |
|-------|---------|---------|
| `Source` | Stage | `Stage` (the stage camera feed), `Program` (what the audience-facing director is cutting), `Lyrics` (the lyric band there, turned with the marker's yaw like the feeds; its height is the band's own). |
| `Emissive` | 2 | HDR multiplier on the picture's light. |

### VenueShowLight

Put it on an entity that **also has an engine `Light`**; the Light still supplies type, colour, cone and range. `Kind` and `Group` decide how the show cues it.

| Kind | Behaviour |
|------|-----------|
| `Wash` | Cued colour and level. The group maps to a wash row (`group % 3`); lights in the same group are cued together. The colour shown is the cue colour mixed 30% with the authored colour. |
| `Beam` | Sways about its authored aim (pan up to 30 degrees, tilt up to 12). |
| `Spot` | A follow spot on a member: the drummer first, then the singer, guitar, bass, keys. Never below 35%. |
| `Blinder` | A low glow that flashes on peaks. |
| `Strobe` | Strobe cues, peaks and full hype; odd and even groups alternate. |
| `Static` | Never touched by the show (a moon, practicals, a house's windows). |

`Group` is any int; 0 is the default.

**Intensity units.** The authored `Intensity` is the light's level at full, in engine units, not a 0 to 1 ratio. A point or spot falls off roughly as intensity / d^2, so a few hundred lights a band from 3 to 4 m. The Template uses 1,200 for its spot washes and 80 for a point key; the greybox Backyard spans 40 to 150,000 (a directional moon and long-throw lamps). Cone angles are the engine `Light`'s `InnerConeAngle` / `OuterConeAngle`, both **half-angles** in degrees (0 to 89): full intensity inside the inner, none outside the outer.

**Budgets.** At most **one shadow-casting light**, which should be a directional one; with no directional light in the scene the game adds a key light. Keep `VenueShowLight` entities to **40 or fewer**.

**Light cost.** Every pixel loops the lights in its cluster, so a light costs where its `Range` reaches, not by its intensity. A faint light with a long range costs as much as a bright one and shows only as a haze smudge: give a practical its range only where it lights something, and let an emissive mesh carry a bulb that lights nothing. The engine's `--cluster-stats` logs the main camera's lights per non-empty cluster every 60th frame. Backyard Party v3 has 39 local lights. In the earlier 34-light version at 5120x1440 (2026-12-02) a held shot averaged 5.3 (`spot:back-gate`) to 9.5 (`spot:sticks`) lights per non-empty cluster, longest list 19. Two hand lamps at intensity 2 with an 8.6 m range (DRU-79) were taken out: they were 1.4 of the 8.9 lights a cluster on `cam_crowd` and showed only as a faint pink smudge in the haze.

### VenueBeat

Moves its entity with the song's beat (`VenueShow::UpdateBeats`), for dressing that should feel the music: figures baked into a mesh, a lamp on a chain. The entity's own position is where it rests; put it on a parent that does any other moving. It works in any venue, story or not.

| Field | Default | Meaning |
|-------|---------|---------|
| `Offset` | (0, -0.08, 0) | Where it is at the peak of each move, from rest, in metres in its parent's space. |
| `Every` | 1 | One move every this many beats. |
| `Phase` | 0 | How many beats late it starts (0.5: the off-beat). |
| `SyncSequence` | false | With `Trigger` set to `Beat`, sample the entity's Sequence once every `Every` beats, starting at `Phase`. Bind moving children so the mount can also sway. For a clip inside a story clock use `PlayOnStart` true and `Speed` zero to keep other clocks from advancing it. Put contact on the first and last frame and the wind-up near the end. |
| `Sway` | false | Off: out on the beat and easing back, like a nod. On: smoothly to `Offset` and to its opposite. |
| `Sharp` | false | Out at once on the beat and straight back, with no gathering before the next: a blip. A heart monitor's spike stands just behind its screen and comes through it on the beat (My Hero's ambulance and ward). |
| `Turn` | (0, 0, 0) | How far it is turned at the peak of the move, in degrees about its own origin, on top of its own rotation: a cage swinging from its chain (the pivot at the top of the chain, `Sway` on), a tree lashing from its root, a shove leaning in. With `Offset` the two go together. |
| `Nod` | 0 | Degrees: a `VenueFigure` on the same entity nods its head this far at the peak of each move, on top of its own `Nod` (set `Offset` to zero to keep the figure where it is). The highway's cops bang their heads to the band this way (`make_story_afterlife.head_bang`). |
| `Calm` | 1 | How much of the move is left while the player plays at their worst (`VenueShow::Mood`, below): 1 the same whatever the playing, 0.2 a wallflower who hardly moves unless the drums are right. |
| `Param` | empty | A shader graph parameter of this entity's own `Mesh` and `Model` (every part) that is set to how far out the move is, each frame: 0 at rest, 1 at its peak (a `Sway` runs -1 to 1). For a surface that lights up on the beat rather than moves: give its graph a float parameter of that name and add its light by it. Leave `Offset` at zero to keep the entity still. The wormhole's wall is twelve stretches, each with `Every` 4, its own `Phase`, `Sharp` and `Param` `Pulse` (`story_event_horizon_beyond.wormhole`). |
| `Trigger` | Beat | What sets the move off. `Beat`: the song's beats (`Every`, `Phase`). `Hit`: each note the player hits. `Accent`: each crash, china, splash or kick they hit (the big notes). `Miss`: each note they miss (a stumble, a bump). On one of the player's it goes out at once and eases back over about half a second; `Every` and `Phase` are not used. |

Hell's circles use one shared model per crowd part and place it on each repeat of the ledge. The heads nod on a child of the crowd. `Dress.piece` puts a single mesh on a local pivot. `Dress.rig` mounts an articulated Blender model with bindings for its moving parts. See [the descent shot sheet](../Art/Venues/StoryHell/REPORT.md) for the kit and rebuild steps. Greed samples a weight shift over two beats. A kick or crash advances the team and rolls the axle an additional distance on the same pulse, while a miss sends a disordered team back. Fraud uses the same beat clock for the weapon arms. A flexing lash follows the grip through the crack while the demon keeps both feet planted.

On hell's floor (`Tools/Venues/story_afterlife_heart.py`) the demons dip on the beat with `Calm` 0.25, each on its own `Every` and `Phase`, so they barely stir unless the drums are right. Satan is rigid parts on pivots, and each pivot is a `VenueBeat` with a `Turn`: his neck nods on the beat, his waist rocks his shoulders (`Sway`, every two beats), his forearms come down on the player's hits (`Trigger` `Hit` on the right, `Accent` on the left), and his heart, inside his chest, comes out through it on each beat (`Sharp`). One rig of him for each way he moves, each shown between two story flags; they swap at rest, with no fade.

### VenueMood

Answers to how well the player is playing (`VenueShow::UpdateMoods`). The mood (`VenueShow::Mood`) is 0 at their worst and 1 at their best: a running share of the notes they hit, each note counting for about a tenth, with their streak since the last miss on top (thirty clean notes in a row win it back); a miss costs most of it at once. Until a note has been judged (the Track Editor's preview, a venue capture) it is 0.8. `--venue-mood <0..1>` holds it, to see a venue's good and bad sides.

| Field | Default | Meaning |
|-------|---------|---------|
| `Offset` | (0, 0, 0) | Where the entity is while the player plays at their worst, from its resting position, in its parent's space; back at rest at their best, and in between in between: a hound that keeps pace with the band falls behind as the notes go. |
| `Show` | Always | `Good`: shown only while the mood is at or over `Threshold`; `Bad`: only while it is under. A third-second fade from the pivot ends with the hidden visuals disabled. A crowd that dances when the drums are right, and its twin that is thrown about when they aren't: switched on the mood itself, so the two never both stand. |
| `Threshold` | 0.5 | The mood that divides good from bad. |
| `Seconds` | 1 | About how long `Offset` and `Speed` take to follow a change in the playing. |
| `Speed` | 1 | The speed of the `Sequence` on this entity while the player plays at their worst, of its own (1 at their best). Not for a sequence under a `Clock` story group, which is seeked, not played. |

On an entity with a non-looping `Sequence` and `VenueStory` set to `Clock`, the offset grows from zero over `Seconds` of clip time. Cerberus starts his dive at the same paw position at every mood, then loses ground as the player misses.

Particles and lights under a `Good` or `Bad` group are not switched with it (a `VenueStory` switches its own): keep such a group to meshes and motion. A `VenueBeat` reads the same mood through its `Calm`.

### VenueAim

Keeps its entity's local +Z on a point in the venue however its parents move (`VenueShow::UpdateAims`): a searchlight slung under a helicopter that hovers and turns, held on the stage. Put it on a Spot light, or on the parent of a lamp housing and its light, so the housing turns with the beam. The entity's own rotation is only what the editor shows; in a show it is overwritten every frame.

| Field | Default | Meaning |
|-------|---------|---------|
| `Target` | (0, 0, 0) | The point it is held on, in venue space. |
| `Wander` | 0 | How far the aim strays from the point, in metres, before it is pulled back: a light held by hand. 0 holds it dead on the point. |
| `Seconds` | 3 | Roughly how long one drift across the point takes. A faster correction and a slight tremor ride on top of it. |

The afterlife highway's two police helicopters and the one over My Hero's ambulance hold their searchlights this way (`make_story_afterlife.police_helicopter`).

### VenueLens

A black hole. Where this entity stands, gravity bends the picture, and from a song's first `cross_` flag the hole itself is drawn there (`VenueShow::UpdateStoryLens`, `Director::SetLens` / `SetHole`; the post-process graphs `Assets/ShaderGraphs/Venue/GravityLens.shadergraph` and `GravityFringe.shadergraph`, the venue camera's first passes, before the tone map). One to a venue; the first found is used. It does nothing until a song's flags bring it on (VenueStory, Gravity).

**The bend** (`lens_<percent>`; `--venue-lens <percent>` holds one). The scene's own picture is bent round the hole: each pixel shows what the picture has nearer the mass (a lens with a core: the bend is greatest `Radius` off the mass and dies away inside it and far outside), so what stands beside the hole is drawn out into arcs. Ripples go out from it, the picture is carried a little way round it, and in the second pass the colours part, the fringe breathing with the ripples. It is a screen-space bend, so it needs picture from past the edges of the view: while it is on, the director films wider than the shot (`Director::LensOverscan`, up to 1.3 times at a 24 degree bend) and the lens pass takes the view out of the middle; past the picture's own edge it is folded back on itself. The shot's framing is unchanged; it costs up to a quarter of the picture's sharpness.

**The traced hole** (`cross_<percent>`; `--venue-cross <percent>` holds one, `--venue-red <percent>` its redshift). From the song's first `cross_` flag, behind everything the scene draws, each pixel's light is followed back round a Schwarzschild black hole (`Tools/Venues/graphs/GravityLens.glsl`: about a hundred steps of its path): into the horizon (black), through the accretion disk, or out to a night sky of stars and a Milky Way. Nothing of it is a picture, so it has no edges and it is right from any distance and from inside: the far side of the disk stands over the black in an arch and under it in a ring, never across it; the sky behind is drawn round it in arcs. **Hide the scene's own picture of the hole and its stars on the same flag** (and do it under a cut-away: StoryEventHorizon swaps on `tremor`, whose shot is on a wall).

- **Where and how big.** Every camera has the hole in the direction it has from `SeenFrom` (venue space) and at that distance, as the sky is: a camera across the room sees the same hole and is no nearer the disk's plane. `Shadow` is the radius of its black seen from far off, in the marker's own metres (give it the size of the scene's picture and the swap holds); its horizon is `Shadow` / 2.6.
- **The fall.** `cross_<percent>` is how much of the sky the black takes, as an angle: 100 is the whole sky, 180 degrees off the hole's middle. The camera is put at the distance that makes it so (`Director::HoleDistanceFor`: a hovering camera's view), never further than where it stands, so `cross_0` is the hole at its own size. At 50 the camera is on the photon sphere and the black is half the sky, its edge a straight wall; past that the sky is a circle behind the camera with everything outside drawn into it, the disk a band across it and a ring round its rim, closing to a point at 100, the horizon. One track, so a crossing is continuous: no cut is needed between looking in and looking back. `cross_off` takes the hole away (the wormhole); a later `cross_` flag brings it back.
- **The disk** lies in the marker's XZ plane and turns about its up, between `DiskInner` and `DiskOuter` horizon radii (thinning to nothing over its outer third). Its body is a sheet, drawn where the light crosses the plane; over and under it are thin streams with clear space between them, which is what goes by a camera skimming it. The side turning toward the camera is brighter and whiter. Tip the marker with a clip to bring the camera down to the disk (`story_event_horizon_beyond.gravity`).
- **The sky**: the Milky Way lies round `SkyPole` and is brightest toward `SkyCentre`. Close to the horizon the whole sky is in a small circle and as bright as that makes it; `red_<percent>` (a track like the others) shifts what is left to the red and dims it, as it is for something falling away from the light. From far off the Milky Way is drawn four times as bright as its place in that pile would have it, so it is there to see across the sky all the way in, not only from inside. A scene that wants the same sky before the trace starts hangs it on a dome: the `NightSky` graph (`Tools/Venues/graphs/NightSky.glsl`) is this sky's own code, star for star, drawn from a sphere's UV (the sky's own frame: `story_event_horizon_props.night_sky`, given the marker's `SkyPole` and `SkyCentre`). The two sources have to be kept the same by hand.
- **What it is not.** It is behind the scene by the scene's depth: particles and other things that write none are added over it, and fog does not dim it. Depth of field and the anti-aliasing pass run before it and leave it sharp. It does not bend the note highway or the HUD.

`Near`: once the black is a good part of the sky (from about 40 degrees), what is nearer the camera than this is left unbent: the band falls in with the camera.

| Field | Default | Meaning |
|-------|---------|---------|
| `Radius` | 20 | How far off the mass the light is turned the most at `lens_100`, in degrees of the camera's view. |
| `Ripple` | 0.5 | How strong the ripples going out from the mass and the twist round it are. 0: a still lens. |
| `Light` | (1, 1, 1) | The tint of the traced disk's light. |
| `Shadow` | 0 | The radius of the hole's black seen from far off, in the marker's own metres (it grows with the entity's scale). 0: no traced hole. |
| `Near` | 0 | What is nearer the camera than this many metres is left unbent once the hole is close. 0: everything bends. |
| `DiskInner`, `DiskOuter` | 1.65, 10 | The traced disk's edges, in horizon radii. |
| `DiskHeat` | 1 | How bright the disk burns. 0: none. |
| `SkyPole`, `SkyCentre` | (0, 1, 0), (0, 0, 1) | The traced sky's frame: the Milky Way round the first, brightest toward the second (world directions). |
| `Stars`, `MilkyWay` | 1, 1 | How bright they are. |
| `SeenFrom` | (0, 0, 0) | Where the traced hole is seen from, in the venue's space. |

`venuegen` has no helper; `story_event_horizon_beyond.gravity` adds the marker at the hole (26 degrees, ripple 0.6, shadow 19 at the picture's scale of 2.2, near 46, a disk out to 6.5 at heat 0.35, seen from the band).

The graphs' Custom Functions are kept as GLSL in `Tools/Venues/graphs/` (`GravityLens.glsl`, `GravityFringe.glsl`, and the cloud's `Wormhole.glsl`): `Tools/Venues/build_graphs.sh` writes each into its graph, regenerates the graph's `.sg/` sources and compiles them. A source that starts `//@ Graph PostProcess BeforeTonemap` is the whole of its graph and is written from scratch (`graph_function.py`); `//@ Graph Unlit` is the same for a surface that is nothing but its own light (opaque, both faces, no fog: `NightSky.glsl`), whose function takes the mesh's UV and `Seconds`. The hole's shader was worked out in an offline preview (glslViewer, a few seconds a still), which is far quicker than a game capture for anything about its look.

### VenueSound

Plays a sound once when a story flag lands (`VenueShow::BuildSounds`, `UpdateSounds`): a crash, sirens, what a song's outro is heard by. 2D and streamed. It starts only if the song reaches the moment (a song picked up later doesn't play it late), pauses with the game, and stops with the venue: at a hand-off to a song in another venue it is cut, so keep it shorter than what is left of the song.

| Field | Default | Meaning |
|-------|---------|---------|
| `Flag` | empty | The story flag whose landing plays it. A flag set before the song has had its sound. |
| `Sound` | empty | The sound file's asset path (`Assets/Venues/<Venue>/Sounds/Wreck.ogg`). |
| `Volume` | 1 | How loud, 0 to 2. |
| `Delay` | 0 | Seconds after the flag. |

The afterlife highway's `Wreck.ogg` is the only one so far: the trailer going over, the blast, the fire, ears ringing and the pursuit's sirens, 15 s, on the flag `wreck`. It is synthesised by `Tools/Venues/story_afterlife_sound.py` (ffmpeg, fixed seeds) and covers Kickstart My Heart's outro (the song's `OutroSeconds`, `Docs/Hideout-and-Progression.md` → Continuous sets). Nobody has listened to it yet: it was balanced from level readings and a spectrogram.

### VenueFigure

A person in the scene: one of the band's rigged characters (`Performer`, `Docs/Venue-and-Band.md` → The body), skinned and posed from this marker's fields every frame (`VenueShow::BuildFigures`, `UpdateFigures`). The entity is the figure's feet (kneeling: the floor under its knees) and it faces local +Z. Every point and direction below is in that space, in metres: the feet at the origin, the right hand toward +X.

It exists because a figure baked from the crowd's rigid pieces has no shoulder, wrist or fingers and can't put a hand on anything. A `VenueFigure` reaches by inverse kinematics, so a palm lands on the point it is given.

| Field | Default | Meaning |
|-------|---------|---------|
| `Character` | `BodyType1_Rigged.fbx` | A T-posed Rigify character from `Assets/Models/People`. The demon (`Demons/BodyType1_Demon_01.fbx`) goes with an `Atlas` of her own from the same folder (`BodyType1_Demon_01_A.png`, `_B`, `_C`), not a Town one. |
| `Atlas` | `PolygonTown_01_A.png` | The atlas the character's UVs index: its clothes. |
| `As` | Own | Whose look it wears. `Own`: `Character` and `Atlas`. `Drummer`, `Guitar`, `Bass`, `Vocals`, `Keys`: whoever plays that part in the song, in their clothes (`Band::LookOf`; its own look when nobody does). The band's bodies on the road are dressed this way, so they are the band. |
| `Height` | 1 | A scale on the whole figure. |
| `TuckTail` | false | Hide the tail of a costumed figure resting against a mattress or backrest. The stage performer keeps their tail. |
| `Stand` | Standing | `Standing`, `Seated` (the hip joints at `SeatHeight`, the feet flat ahead) or `Kneeling` (the knees on the floor under the hips, the shins laid back). |
| `Offset`, `Crouch` | 0 | The whole figure moved; how far the hips drop. |
| `Bow`, `Lean`, `Side`, `Turn` | 0 | Degrees: the trunk forward from the hips, the spine curled forward, to the right, the chest turned right. |
| `Nod`, `HeadTurn`, `HeadTilt`, `Mouth` | 0 | The head down and turned right, in degrees; the mouth from shut to open. |
| `LeftArm`, `RightArm` | hanging | `Raise`, `Spread`, `Elbow` in degrees; or with `Reach` on, the palm goes to `Hand` and the elbow bends toward `Pole`. `Fingers` and `Palm` turn the hand, `Grip` closes it. With `OnChest` on as well, `Hand` is measured from a patient's breastbone instead of from the figure's feet (see Hands on a chest). |
| `LeftLeg`, `RightLeg` | planted | `Spread`, `Toe`; or with `Reach` on, the sole goes to `Foot` and the knee bends toward `Knee`. |

- **Motion.** A Sequence can key any number or vector here by its path (`Bow`, `LeftArm.Hand`, `RightLeg.Foot`), so it moves under a `VenueStory` group like any other clip: slow motion, or once on a flag. Flags such as `Reach` can't be keyed.
- **Hands on a chest.** An arm with `Reach` and `OnChest` finds the figure lying under its hands: the nearest other shown figure whose breastbone is within 1.5 m of this one's entity (`VenueShow::UpdateFigures`). Its `Hand` is then an offset from the middle of that breastbone, on the skin (`Performer::Breastbone`), in the reaching figure's own directions, so the hands land on the chest wherever the patient lies and however it is posed. Above zero is off the skin; below zero pushes in, and the patient gives to the deepest palm on it (`Performer::Pose::Press`, 7 cm at most): the bone the breastbone is skinned to goes back into the body and the belly's comes up a third as far while the ribs, shoulders and neck stay put, the head rolls back and an arm lying loose lifts and bends a little, those two 0.08 s behind the push. Key `LeftArm.Hand` and `RightArm.Hand` down and back for compressions (`story_afterlife_people.kneeling_over` and `compressions`: 5 cm, the left heel on the breastbone and the right hand over it). With nobody in reach the arm goes by its angles.
- **Cost.** Each is a skinned draw of its own for every camera and shadow cascade, and its skeleton is posed every frame. Budget first for the people the camera follows, then for the neighbours reacting to them. A `VenueStory` group switches its hidden figures off. See the [small room measurements](#small-room-measurements).
- **The editor.** Havana shows only the marker: the figure is built with the show.
- **From Python.** `story_afterlife_people.actor` places one, with `arm`, `leg`, `ftrack` (a track on the figure), `gait` (a stride on the spot), `to_figure` and `turn_to` (a venue point in the figure's space, and the head turn that faces it).

- **Drivers.** The band's character is 1.82 m and 1.08 m from a seat to the top of its cap, more than the modelled cars had between cushion and roof (0.71 to 0.75 m). So the vehicle exports (`Tools/Venues/export_patrol_cruiser.py`, `export_vehicles.py`) write the road vehicles a tenth larger than modelled and lower the front seats of the ones the story mans (the patrol cruiser, whose floor is also cut down to a well, and the Trail Duster and Ranger) until a driver clears the lining. They record where the hips and heels go (`Seat`, `Heel` in `Tools/Venues/story_vehicles.json`), and `make_story_afterlife.driver` seats a `VenueFigure` there with its hands on the wheel. A new manned vehicle needs an entry in `export_vehicles.DRIVERS`.

The afterlife's cop, EMS crews and nurse are these: the compressions and the medics at the crash site, the gurney going into the ambulance, the paddles and the bag in the back of it, the run down the corridor, the cop at the wheel and by the ward's window, the drivers of the pursuit. The band at the crash, in the ambulance, on the corridor gurneys, on both operating tables and in the four ward beds all use `story_afterlife_people.band_actor`. Each figure's `As` field selects the stage member's model, colors and accessories. In My Hero, parent each patient to the moving cot, table or bed. Pitch the reclining figures −90° and use a seated pose with extended legs for the ward. Hell's six demon babes on the plinths of the staircase's balustrade are these as well: the succubus (`story_afterlife_people.demoness`, a character with a palette of her own passed to `actor` as `look`), each shifting her weight on a slow looping clip of figure fields (`Side`, `Crouch`, an arm) and nodding on a `VenueBeat` `Nod`, with a small light of her own once the fire is back. The other demons, the damned and the nurses along the corridor wall are still baked.

### Small room animation

`story_room_people.play` takes independent 30 fps key lists for each figure field. Start each list at frame zero and leave the last frame free. The writer adds the return to the first pose. For gestures that land on the music, pass `beat=(beats_per_loop, delay_in_beats)`. Give conversational partners the same loop length and speed so they take turns.

In `story_coffee_shop_people.guest`, keep the marker on the floor. The chair, banquette and stool tops are 0.43, 0.55 and 0.70 m high. The Town hip joints sit about 0.10 m above the seat. For props in motion, key the grip and the prop pivot from the same path, as in `Sip`. For a fixed prop, use `to_figure` to express its position relative to the actor. Give distinct target paths different clip names.

### Small room measurements

Start with **about 24 active skinned extras** in a small venue. Check the busiest shot with shadows, reflections and any extra video feeds running. A mirror double also costs a pose. Leave audiences in the distance to crowd areas. This is an authoring target, with no runtime cap.

The coffee shop benchmark added one group at a time to the original room in `61c899c`. At 24 extra people, median frame time grew by 6.5%. At 48 it grew by 11.0%, the first sample over 10%. The increase was gradual throughout. The test measures the cost of adding actors to the existing scene. Replacing several separate body meshes with one rig can have a different cost.

| Extra rigs | Draws | Median GPU ms | Median frame ms | 95th percentile frame ms |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 1330 | 22.05 | 25.16 | 27.48 |
| 24 | 1474 | 23.68 | 26.80 | 28.19 |
| 48 | 1618 | 24.69 | 27.94 | 29.25 |
| 72 | 1762 | 25.64 | 29.04 | 30.15 |
| 96 | 1906 | 26.54 | 29.96 | 31.48 |
| 120 | 2050 | 27.40 | 30.91 | 32.44 |

Measured on Linux release, Vulkan device `1002:67ef`, 1280 × 720, stage lighting 2. Use a scratch copy of the café and the finale’s `over-the-hats` camera at 35.43 s. Add standing Town bodies in rotation across eight rigs, with raised arms and beat-driven nods. Hold the camera, lighting, profile and positions constant as the group grows. Use `--venue-only --venue-capture-from 35.43 --frame-time 0.01 --no-audio --frames 292 --warmup 0 --frame-log frames.csv` with autoplay. Run the counts in ascending order, then descending. Discard the first 92 frames of each run and combine the other 400 frames per count. Use the measured frame times in the CSV. The 10 ms simulation step only controls the song clock.

The following counts are peaks across the credits cues after applying the story visibility flags. They include reflections, stand-ins and people outside the current lens. The performers on the stage and crowd areas are counted separately.

| Room | Active `VenueFigure` markers | What to check |
| --- | ---: | --- |
| Subway | 9 | The family joins the platform listeners. Preserve the scarf and headphone attachments. |
| Coffee shop | 15 | The finale starts with `chairs_turned` so the spare chair is ready before the guest starts tapping their knees. Check the keyboard, cups and stool footrests. |
| Dive bar | 19 | Count both sides of the mirror. Hands meet on the clap. |
| Legion | 20 | Check the mourners in the rain, the portrait and the family dance inside. |
| Roller rink | 16 | Track the trio on a lap. Clear the lane before the circle appears. |
| Radio station | 14 | Keep the phone bank and rent tally legible as the poses change. |
| Food court | 23 | One guard and one skater stay in view when the shops close. |
| Savior | 14 | Check the umbrella pair, entrance, bench and morning streetcar. |
| Drive-in | 27 | Keep the quilt pair together and allow for the extra screen view. |

### VenueStory (story mode)

Story mode (`Docs/Hideout-and-Progression.md` → Story mode) plays five songs at one venue, and the venue changes as they go: each song sets some flags (`Design/Story-Mode-Setlists.json`, each song's `StateAfter`). A `VenueStory` marker shows its entity and children only while its flag is set, or with `WhenSet` off only until it is set (the dessert table against the wall; the dessert table in the middle of the floor). The flags of the songs before the one playing are set from its start; the song's own flags land at its **cue** (its `Cue.On`: `intro`, `verse`, `first_chorus`, `bridge`, `solo`, `outro`, `song_end`), found in the chart's sections, else at a share of the song (2%, 15%, 30%, 60%, 55%, 85%, the end). A song can also carry **moments** (`ProgressionStorySong::Moments`), more flags each landing at their own cue. Besides the names above, a cue (`VenueShow::StoryCueTime`) can be `section:<name>` (the chart section of that name, else the first with that in its name: `verse_1` is never Bat Country's `preverse_1`), `at:<share>` (a share of the song, 0 to 1), `time:<seconds>`, `drums_in` (the first note), `last_note` or `start`, and any cue can be moved by seconds: `last_note+2`, `section:chorus_3+12`. `a|b` is cue `a` when the chart has the section it names, else `b` (`section:bre+4|at:0.957`), so a set bound to one chart still plays in order on a stand-in with no sections. A chart can move a moment itself: a cue on its **Story** track named for one of the moment's flags (`VenueData::m_story`, saved as `Venue.Story` in `NoteData.txt`) is when that moment lands in that chart, whatever the set's cue says (`VenueShow::StoryMomentTime`). In the Track Editor, *Story > Place the Set's Moments* lays a story song's moments out on that track where the set has them, to drag; with the preview's venue on *Song's Venue* the preview builds the set's venue and plays its story, and rebuilds as they move.

**Hiding props.** In `Show` mode, a positive `FadeSeconds` animates the size from the pivot. At the hidden endpoint the pivot returns to its authored scale and the visual components switch off. With a zero duration only visibility changes. A prop returns when every story, mood and animation condition above it allows it. The show leaves components that were already disabled alone. Loops keep their phase. Put a looping sequence on a pivot or a compact model so that the animation can run independently of legacy mesh children.

**Animated visibility.** Use a `VenueVisibility` marker with a held `Shown` track. Use 0 for hidden and 1 for shown, with the initial value matching frame zero. The generator provides `visibility_track` and `bind_visibility` in `Tools/Venues/venuegen.py`. For an object that never appears, disable its entity or renderer directly. Never park a hidden object at a tiny scale. Run `python3 Tools/GpuLab/venue_visibility.py` to check authored levels and animation keys.

**Lighting and particles.** Lights dim with the fade. The rig still cues a `VenueShowLight` before the group dims it (`VenueShow::DimStoryShowLights`). A story particle system stops emitting when its group leaves. Local particles clear and world particles already in flight drift on. The system restarts when the group returns, including one-shot bursts. The show controls `VenueAccent` separately.

| Field | Default | Meaning |
|-------|---------|---------|
| `Flag` | | The story flag. |
| `WhenSet` | true | Shown once set; false: shown until set. |
| `Unless` | empty | A later flag that takes `Flag` back: while it is set, `Flag` counts as not set. With `WhenSet` false: gone from `Flag` until `Unless`, then back (Free Bird's Earth, hidden from `earth_lost`, once the cloud has closed over it, until the downward cut at `free_fall`). `Scene.story(..., unless=)`. |
| `FadeSeconds` | 0.75 | Grow/shrink time (0 pops). |
| `Mode` | Show | `Show`: shown or hidden by the flag, as above. `Play`: always shown; the `Sequence`s on it and under it (author them with `PlayOnStart` off) play once when the flag lands, and a flag already set when the song starts leaves them at their end; a seek back before it, at their start; any other jump of the song's clock (the debug scrubber, a retry, a practice loop) puts them where they would have got to since the flag landed, playing on from there, and while the clock stands still (a pause) they are held at that point. A `Sequence` under it that has `PlayOnStart` on (a looping road, beating wings) is left running. A `Play` group inside another is its own: the outer one leaves what is under it alone (a circle of hell arrives on one flag inside the group that carries it away on the next). `SlowMotion`: always shown; the `Sequence`s under it run at `Speed` until the flag lands, then at full speed. `Clock`: always shown; the `Sequence`s on it and under it (`PlayOnStart` off) are held to the song's clock from the moment the flag lands, a looping one wrapping, whatever a pause, a seek or the frame rate did, so a story shot can be timed against them (each circle of hell streams on its flag's clock, and the cameras on its ledges are cued from where a ledge then is: `Tools/Venues/story_afterlife_circles.py`, `pass_time`). |
| `Speed` | 0.3 | `SlowMotion`'s speed before the flag. |
| `Rush` | false | `Clock` only: the clips run at the song's `rush_<percent>` flags instead of at one speed (below, The rush). |
| `Cull` | false | Also sleep the entire entity between cues. Use this for large groups whose simulation can pause, such as Hell’s circles or Highway’s road after the wreck. Simulation wakes three seconds before the next cue with the visuals still off. Keep the venue’s only directional light outside sleeping groups. The renderer supplies a daylight sun if it loses the last directional light. Use `Scene.story(..., cull=True)` or `between(..., cull=True)`. The `--highway-log` option records each switch. |

**The band.** Flags starting `band_` move the live band rather than props (`VenueShow::UpdateStoryBand`, `Band::SetStoryState`): `band_ghost` turns them and everything they play (kit, guitars, stands, amps) into ghosts over two seconds: see-through, all of one pale blue with their clothes showing only as light and dark in it, glowing at the edges, and taking only a share of the venue's light (`StandardMaterial::Rim`; `Band::GatherGhosted` finds the materials, the players' own inside their compact models). Only a ghost's outside is drawn (`StandardMaterial::Shell`, `Engine/Docs/Rendering-Pipeline.md` → Shell): the world shows through them, but not their own far side, the arm behind the chest or the ghost standing behind; the poses `band_down` (on their backs at their marks, tipped over about them: anyone off theirs, the singer out working the stage or a soloist out front, is back on it first, `Band::m_down`, or they would go down through the floor), `band_falling` (tumbling for the first seconds, then from two to nine seconds in straightening out into a head-first dive for as long as the fall lasts: guitarist, bassist and singer pitched past flat about their hips, legs trailing and kicking, still playing; the keyboard player leaning out over the keys, which dive with them; the drummer stays on the throne with the kit. The amps and wedges come loose and tumble beside them, each its own way (`Member::Loose`), the mic stands are gone and the singer has a mic in hand; all of it eases back as they land. `Band::DivePose`, `DivePitch`), `band_floating`, `band_aloft` (lifted a little off the floor with everything they play, riding the air there; as in a fall there is no floor under them, so the drum rug and the mic stands are gone and the singer has the mic in hand, `Band::m_air`; nothing under their feet, so the standing members' legs hang long and tread the air slowly, a knee coming up as its foot swings forward, the two out of step, toes pointed: `Band::FloatPose`, `m_aloft`, also under `band_reach` and `band_shield`; the drummer keeps to the pedals, and a dive starts from where the floating legs are), `band_reach` and `band_shield` (aloft and hanging still, the singer's head tipped back to look up and their free hand at work, `Band::m_reach`, `m_shield`: `band_reach` first turns the singer round to face upstage over the 2.5 s blend into the pose (`kReachTurn`; Free Bird's gates stand up behind the band), then takes the hand up ahead of them to full stretch over about a second and a half, open, straining; `band_shield` pulls it in across their eyes in about half a second, the palm to their face; whatever pose comes next takes it down as it blends in. Free Bird's plea, seen through the singer's eyes; for as long as it lasts the singer's own ghost is backlit, nearly solid and dark with little glow, `Band::m_backlit`, so the hand stands against the light from heaven instead of glowing pale in it), `band_pulled` (a fall at something instead of down: the venue's `VenueLens` marker, the black hole; with none, far overhead. They come off the floor tumbling and flailing, turn to face it over four seconds and are head first at it by seven, legs trailing, each a few degrees off the line their own way, strung out along it and drawn in toward it by nearly half; the kit and the keys go over with their players, the drummer still on the throne; amps and stands stay on the floor until something takes them. From about two seconds in every head comes up, as far back as a neck goes, to look along the line at where they are going, the back arching after it (the drummer's too, over the kit; `Band::DiveOnly`). `Band::SetPull`, `PullTilt`, `PullAhead`), `band_adrift` (weightless with no floor and no gear: thrown end over end for the first seconds, a turn or two each, then turning slowly over, each their own way, legs treading), `band_rising` (lifted off the floor and away), `band_hidden` and `band_playing` (back at their marks) hold the band from when they land, the latest landed winning and blended in from the one before over 2.5 s (into or out of `band_hidden` pops). One cued at the song's `start` is how the song opens: it holds from before the first frame, the count-in too, already blended in (and a `band_ghost` there is a ghost from the first frame), rather than the band standing there as themselves and going over into it as the song begins. They never carry over to the next song of a set (`GigSession::StageStory`): each song sets its own. What stands on the floor (the kit, rug, amps, wedges, mic stands, keyboard: each member's `Backline` group) doesn't lift with them: it stays put through `band_rising` and `band_down` (but for the drummer's kit, which goes over with them) and is gone while `band_floating`, back when they play again. Guitars and sticks go with their players.

**Stripped.** Two more flags take what the band plays away from them, toward the same point as `band_pulled` (`Band::SetPull`, `Torn`): they are not poses and go with any. `band_stripped` takes everything the standing players hold or stand beside: the amps, wedges and mic stands off the floor in the first second and a half, then the singer's mic (1.6 s after the flag), the guitar (2.0 s), the keyboard (2.3 s) and the bass (2.6 s). Each strains toward the pull for 0.8 s first, dragged a hand's breadth and shaking harder, with its player's hands still on it and their arms drawn out after it; then it lets go and is gone down the line in a second and a half or two, tumbling, to nothing. From there the hands are empty (`Band::EmptyHand`): flung out after it for an instant, flailing through a tumble, floating loose when adrift, and in a dive swept back along the body and lifted off it or, for the bassist and one of the singer's, stretched out ahead; and with nothing to play the rest of the body is loose too when they hang in the air (the back arching, the head going slowly round to look). `band_kit_taken` does the same to the drummer's kit, a piece at a time: the crashes 0.85 s and 1.0 s after the flag, the ride, the hi-hat, the toms, the snare, the floor tom, the stands and throne at 1.9 s, the kick at 2.05 s, and the sticks out of the drummer's hands last (2.3 s and 2.5 s); the drummer comes up off the throne as the stands go and is one more of them in the air. Cue it 0.85 s before the note the first crash should go on. Each song's own, like the poses. A seek back stands everything up again.

**A decaying kit.** `band_kit_decays` takes the kit as the song uses it up (`Band::KitGone`): from the moment it lands, each piece is torn off toward the pull 0.12 s after its own last note of the song has been played (the drummer's strokes, so whatever chart version and cut the song has: `Band::m_kitLast`; the pedal counts as the hi-hat), straining and shaking through the 0.8 s before as anything torn away does. The pieces that had nothing left to play when the flag landed go first, 0.9 s after it and 0.75 s apart: second crash, ride, first crash, hi-hat, the toms, the snare, the kick, whichever of them are idle. The stands and the throne go 0.15 s after the last piece, the drummer comes up off the throne with them, and the sticks follow 0.5 s and 0.7 s after it. So the drummer plays the song out on less and less of a kit, and the last note takes the last of it. A decaying kit's pieces are 1.6 times as long on their way as anything else torn off (2 to 3 s), so the last of them are still in the picture after a cut. With `band_kit_taken` set as well, each thing goes at the sooner of the two. `--band-debug` logs once a second when each piece goes. Contact sets it two seconds into `horizon`: the ride goes first, the hi-hat after its last stroke 3.9 s before the wormhole, the snare, the toms through the last fill, and the kick and the crash on the last note, the frame the picture cuts to the tunnel, where the kick, the stands and the sticks are still going away down it ahead of the band.

**The bird** (DRU-106, an exploration, off unless asked for): `band_bird` makes every fall from when it lands the bird instead of the dive (`Band::SetBird`; the game's `--band-bird` does the same without touching the story, adding `band_bird` to each moment that has `band_falling`, and `--band-bird-shape <glide | stoop | eagle>` picks the shape, `glide` by default). Over the first five seconds of the fall, or after `band_bird` lands if that is later (`kBirdGather`, `kBirdForming`), the band comes together on the kit as one shape (`Band::PlaceBird`, `BirdSeat`, `BirdBody`, `BirdHands`): the kit tipped nose down, the drummer still on the throne playing it, the guitarist and bassist stretched out to either side as the wings, both hands round an upright of the kit's hardware (the ride's stand, the hi-hat's), legs spread at the tips, and the singer behind the drummer as the tail, both hands round the throne's post. Hands are put on the uprights by the arms' two-bone IK (`Performer::Arm::Reach`, the palm turned to the upright and the fingers round it). The kick drum's front head comes down a metre over the middle of the band's spots (`kKickFront`, `kNoseHeight`), which in StoryHell is where the road breaks: the generator's `The drummer's force (the bird)` group (`make_story_afterlife.py`, shown only under `band_bird`) piles the air up white in front of the kit from `crash_returns` and at `fell` puts a flash, a ring of force and sparks out from the kick drum. The loose amps and wedges drift further out round it. `glide` goes down belly first, the kit tipped 28 degrees and the members face down (from below or above a bird in plan, from the house the drummer facing it over the kit); `stoop` and `eagle` are head first, the kit's top to the house, wings swept back or straight out. Landing (`band_playing`) blends it back as it does the dive. `--band-debug` logs how far each hand is from its hold and, once a second, the nearest any two members' heads, trunks, arms or the drummer's sticks come (`Band::BirdClearance`).

**Cloud scraps** (DRU-112, an exploration, off unless asked for): `cloud_scraps` puts scraps of cloud going by Free Bird's band while it is over the cloud (from `heavens_light` until `denied`), so that something passes between the lens and the band and the climb shows its speed. This optional effect runs above the main bank. The game's `--cloud-scraps` sets the flag at the song's first moment without touching the story. The generator's `Cloud scraps` group (`make_story_afterlife.py`, end of `hell()`, shown only under `cloud_scraps`) holds three particle systems from `A.cloud_scraps` (`story_afterlife_art.py`): 8 scraps a second in all, born anywhere in a 90 × 56 × 84 m box round the band and drifting down through it at the climb's speed (`CLIMB` 3.7 m/s: the `alt_` flags take the sky from 1050 m to 1250 m over `heavens_light` to `gates` and on to 1400 m at `apex`, just after the scraps go at `denied`), 8 degrees off the vertical. Each is an unlit billboard 8 to 20 m square, rolled no more than 6 degrees, carrying one of three `CloudWisp` textures (drawn by `_draw` in `story_afterlife_art.py`: a ragged column of small billows two to three times as tall as wide, shaded from above, fraying into wisps), so the scraps are upright and longer along the way they go; they fade in and out over 9 to 14 s, into what they touch (3 m) and within 16 m of the camera (the engine's `CameraFadeDistance`), and Local space so they go at once when hidden. Lit, the story's own gold lights blew them out white; stretched along their velocity, a camera looking straight down the climb saw them as round smears. The textures' `.dds` are written by a Debug or tools run (a Profile or Retail run without them draws the engine's soft dot).

**The highway comes apart.** `hud_decays` and `meter_taken` take the player's own HUD the way `band_kit_decays` takes the kit: whatever is no longer needed to finish the song breaks off and falls toward the pull (`Docs/Gameplay-Note-Highway.md` → The highway falls in). From `hud_decays` the streak strip and the score's readout go first, no new beat lines come down the highway, each lane crumbles behind its own last note and its pad goes once that note can't be hit any more, the idle lanes going first (crashes and ride, then the hi-hat, toms and snare), a divider goes once both lanes beside it have gone, and the strike bar goes last, after the last kick. `meter_taken` takes the crowd meter's strip, and from then the song can't be failed. A highway with `hud_decays` is built in lengths so it can come apart (more parts than usual: about 200 for Contact). Each song's own. Contact: `meter_taken` with `crowd_gone` (nobody is left to win over), `hud_decays` with `band_kit_decays`, so a lane leaves the screen as its drum leaves the drummer.

**The crowd, a guest at a time.** `taken_<percent>` flags are a track like `ride_`: how much of the house has been taken by what pulls at the venue (its `VenueLens` marker: `VenueShow::StoryPull`, the point `band_pulled` dives at), turning from each flag to the next (`VenueShow::UpdateStoryTaken`, `Crowd::SetTaking` / `PlanTaking` / `Take`). Everyone in the crowd, posed or mob, has a moment of their own on it: whoever stands nearest the pull goes first, give or take a few metres, and the track's slope is how many go a second. At theirs a guest is dragged at for 0.9 s (leaning into it, heels sliding, arms up, shaking), lets go of the floor and goes down the line to the pull in 2.6 to 4 s: slowly, then away, tumbling, and from two fifths of the way turned along the line and drawn out to three times their length and thin, to nothing as they arrive. Each one's way bows up or to a side (never down) round the band where it stands and round every camera spot that is on show when the plan is made, a story shot's spots joined into the line of its move: the smallest of some fifty bows that clears them all. The plan is made on the first frame of the song (and again if the song is taken back to before the first of them after a plan made later); a seek puts everybody where they should be. End the track at 100 and set `crowd_gone` a few seconds later, once the last of them has arrived, to switch the crowd off. Each song's own. Contact: `taken_0` six seconds into `falling_in`, when the window is open, 3 by `tearing` (one a second), 22 by `breaking`, 80 two seconds before `hall_torn` and 100 just after it; `crowd_gone` 5.5 s after `hall_torn`.

**The crowd, all at once.** `crowd_gone` takes the whole house away (`VenueShow::UpdateStoryCrowd`): over two seconds everyone shrinks to nothing from the venue's origin, and then the crowd's floor is switched off, so nobody is drawn or posed. `crowd_back`, landing later, brings them back the same way. A seek puts them where they should be at once. It is the only way to gate a crowd: crowd areas are built once and can't stand under a `VenueStory` group. Cut away while they go (a story shot looking somewhere else on the same moment): the shrink is a hand-off, not something to watch. Like the `band_` flags it is each song's own and is not carried into the next song of a set. Contact sets it with `hall_torn`.

**The picture.** `tv_off` switches the picture off like a tube television's (`Director::SetPictureOff`, the post-process graph `Assets/ShaderGraphs/Venue/PictureOff.shadergraph`, the venue camera's last pass): over the first fifth of a second the picture is squeezed to a white line across the middle of the screen, by half a second the line has drawn in to a dot, and the dot dies away by 1.7 s. It stays dark for as long as the flag is set, which is to the end of the song: cue it where the song's sound stops. The HUD goes dark with it (`in_game`'s `picture_off`: the score, the lyric line, the judgements); the highway is the highway camera's and is not touched, so cue it after the last note has gone (the highway melts away by itself a moment after the last note). The results screen comes up over the dark picture. Each song's own, like `crowd_gone`. Contact's is 17.65 s after its `Static` section, where the static cuts out.

**The shake.** `ride_<percent>` flags shake the cameras as `VenueInfo.Ride` does (`ride_100` is `Ride` 1), turning steadily from one flag to the next as the sky's tracks do, from the first to land: a room that jolts, trembles, and shakes harder as the song goes (`VenueShow::Update`, `m_storyRide`). While a song has any, they replace the venue's `Ride` / `RideUntil`. Each song's own. End it with `ride_0`, and put a flag just before a cut that should not be eased into (Contact: `ride_180` 0.2 s before `wormhole`, `ride_0` on it).

**Gravity.** `lens_<percent>` flags bend the picture round the venue's `VenueLens` marker, a track like `ride_`: 0 is no bend, 100 the marker's full `Radius` (below, VenueLens). `cross_<percent>` flags, another such track, draw the hole itself there from the first of them and bring the camera down to its horizon: how much of the sky its black takes, 100 the whole of it; `cross_off` takes the hole away again. `red_<percent>` shifts the light from outside to the red. Each song's own.

**The stretch.** `stretch_<percent>` flags draw the band out toward what pulls at the venue (its `VenueLens` marker, as `band_pulled` dives at) and thin them, a track like `ride_` (`VenueShow::UpdateStoryStretch`, `Band::SetStretch`): spaghettified. The number is how many hundredths of their own length the fall has added at the chest: `stretch_100` is twice as long, `stretch_900` ten times and about a quarter as wide. Each member, with whatever is in their hands, is stretched about their own chest along the line to the pull, the end nearer it the most (the head, in a dive), so where they are for the cameras and each other does not change; the kit and what stands on the floor are not stretched. It is the engine's `StandardMaterial::Stretch`, done in the vertex shader (`Engine/Docs/Materials-and-Shaders.md`): their shadows stay their own shape. None before the first flag. `--venue-stretch <percent>` holds one. Two more tracks shape it, both nothing while the band is not stretched: `split_<millimetres>` parts each member's colours into a red, a green and a blue strand wound round their thread, that far apart (the engine's `StretchSplit`: chromatic aberration on them alone, three draws of each mesh), and `gather_<percent>` closes the threads on one point ahead of the middle of the band, on the way to the pull and as far off as the stretch draws a point 0.15 m ahead of a chest; each member runs to it in a straight thread from their feet (so where they are does move, toward the point), their shoulders land on it, where a body is still wide, and the head and any arm held out ahead go on from it as one thread, the whole band's together, drawn out twelve times as far toward the pull (`StretchGatherRun`), so at 100 every thread and every colour meets there (`StretchGathered`, `StretchGatherReach`, `StretchGatherFrom`). A third, `swirl_<degrees>`, winds each thread's way in round the line through that point toward the pull, all the same way and further the nearer the point, by that much at the point when fully gathered (`StretchGatherSwirl`): the threads spiral into one line, and a rising track stirs them as they close. Nothing without a gather. Past a full turn a thread's few vertices show as corners, and a thread can sweep across a camera that is inside the band's spread. `--venue-split <mm>`, `--venue-gather <percent>` and `--venue-swirl <degrees>` hold them.

Contact starts at zero in `wormhole`. Each phrase adds length (30, 70, 120, 190, 510, 960, 1650 and 3400). The camera crosses the band broadside at 328.75 s so the limbs run past both edges. At 352 s the chest stretch reaches 35 times the original length and the threads meet in front of the exit. The colours part from `split_12` through 18, 26, 34, 42, 50, 58 and 66. The last four phrases key `gather_` at 0, 35, 70 and 100 and `swirl_` at 0, 90, 190 and 300. At 354.6 s, `stretch_1250!`, `split_18!` and `swirl_0!` take the band through the rim. On the multiverse cut they snap back to `stretch_350!` and `split_40!`, release the gather and return to normal over 0.8 s.

**The rush.** Speed keys belong to the current song. Free Bird uses `rush_0!` to hold the wall loops during each five-second crossing and `rush_100!` to resume them. The incoming and outgoing walls share the same lift on two independent `Clock` groups without `Rush`.

`rush_<percent>` flags are the speed of every `Clock` group marked `Rush`, a track like the others: `rush_100` is the clips' own speed, `rush_300` three times it, and with no such flag in the song they run as any `Clock` group does. The group is still held to the song's clock: where its clips are is the speed's sum since its flag landed (`VenueShow::StoryTrackSum`), so a loop that streams by speeds up with no jump, and a pause, a seek or a slow frame leaves it where it should be. Contact's tunnel streams on one (40 m/s at `rush_100`, `rush_560` at the crash), and before it the Hall's rings turn on another, from `rush_0` at the song's cue to `rush_600` as the last of them goes (the wormhole's `rush_100!` is stepped, so the tunnel starts at its own speed). What a generator hangs somewhere a `Rush` clip has got to has to do the track's sum itself (`story_event_horizon_beyond.spun`). A clip that should not speed up with it goes under a `Clock` group of its own.

**How far the camera sees.** `far_<metres>` flags set the venue camera's far plane (400 m in a venue, further under a story sky by day), turning from each flag to the next, from the first to land (`VenueShow::UpdateStoryFar`): for a place with no walls. The camera has its own back before the first, and after a seek to before it. Contact's multiverse is `far_100000!`.

**The haze.** `haze_<percent>` flags are how much of the venue's own haze hangs in the air (`VenueShow::UpdateStoryHaze`; 100 is all of it), from the first to land; before it, and after a seek to before it, the venue's own. The haze thickens quickly below a stage, so in a place that goes on far under the camera it paints out everything down there: Contact's multiverse is `haze_0!`, exposing the suspended folds and distant universe field. (A song with a story sky as well: the sky sets the haze for its hour first, and these have the last word.)

**The tracks' keys.** Every `<name>_<number>` track (`alt_`, `cover_`, `towers_`, `clear_`, `heaps_`, `high_`, `north_`, `detail_`, `ride_`, `lens_`, `cross_`, `red_`, `rush_`, `far_`, `haze_`, `taken_`, `stretch_`, `split_`, `gather_`, `swirl_`) turns steadily from each flag's value to the next one's. A flag that ends in `!` is not turned to: the value before it holds until it lands, and then it is taken at once (`lens_0!`): for a value that has to change on a cut. (`VenueShow::StoryTrackAt`.)

**The campaign finale.** Song five revisits these same rooms and their live story camera markers. See [Tonight, Tonight](Campaign-Finale.md) for the cut list and validation steps when moving a spot.

**A venue torn apart, and several places in one** (Contact, song four of `s13-event-horizon`; `Tools/Venues/story_event_horizon_beyond.py`). The Hall is sucked into the black hole from 3:17, piece by piece:
- **The singer runs the ring drive** (`Tools/Venues/story_event_horizon_desk.py`). Contact has nothing to sing after its opening lines, so for it the singer is at a walnut and brass console at the front of the stage (the flag `at_the_desk`, a moment at `start`: the desk is a `Show` group on it, and the singer's `Station` spot is flagged with it), facing the house over it: a sloped panel with a master dial that reads 0 to 10 and a red 11, 12 and 13 (Spinal Tap's amps go to 11, Guitar Hero III's to 12: ours go to 13), five ring levers, a meter bridge and a microphone. The dial's knob, the fifth lever and the hand holds that turn with them are tracks of one clip on a `Clock` group from the song's first frame (`DIAL_KEYS`, `DIAL_HANDS`), so a seek leaves them where they should be. The opening lines (the NASA recording, 19.6 to 57.4 s) are the singer's: the chart's lyric syllables open their mouth. At "eleven o'clock" the right hand nudges the dial from 3 to 4; the left throws the fifth ring's lever as the drums come in (`arm_fifth`, with the song's cue); through the break the dial goes 4 to 7 (`drive_up`) and 7 to 9 (`drive_more`); and 2.6 s before the tremor (`to_thirteen`) it goes 9 to 10, holds a beat, and past the end of the scale, catching on 11 and 12, to 13, a tenth of a second before the drums come back. The tremor is the next moment: the lamp by the 11 and a row of overload lamps light red, the array runs away, and the hole starts on the Hall. From there the singer is braced at the rail (`braced`) until the desk is torn off the dais out of their hands 4.45 s into `horizon` (`desk_goes`, just before it).
- **The opening is the venue's establishing shots** (`SHOTS` in the same file), cut against the singer at the desk, each a story shot on a moment of its own: the station from outside, on the hole's side (`establish_station`, with a light of its own for that shot); the Hall from high at the back of the house (`establish_hall`); the singer at the desk as the recording starts (`control_desk`); the hole through the great window (`bright_object`); up at the rings (`rotating`); the singer close (`desk_voice`); the drummer waiting at the wired kit (`rhythmic`); over the singer's shoulder down on the dial (`eleven_oclock`); the Hall from behind, a shape against the hole (`diameters`); and down the rings' axis at the hole (`something_out_there`). They take the place of the arrival walk. The two over-the-shoulder shots that play with the highway up (`arm_fifth`, `to_thirteen`) hold their subject clear of it (`leadl`, `leadr`). The song's intro is in the venue's black and white look until the recording starts, as any chart's intro without looks of its own is.
- **Every piece has a rig of its own** (`Wreck.tear`): the rotunda is written as the pieces it breaks into (`split_hall`: the shell's twelve sectors in three bands, the floor's 48 tiles in four rings), and each of them, each plaque, lamp and prop hangs under an entity aimed at the hole with a `Play` clip: it rattles where it stands for a second (position and rotation keys two frames apart, growing), snaps, and goes down the line to the hole, tumbling (a rotation track on a child), drawn out longer along the line and thinner across it (the rig's scale), to nothing as it arrives. The rig's aim is undone underneath, so what hangs there keeps its venue-space place until its moment.
- **Nothing flies through the band or a camera** (`Wreck.keep_out`, `bow`, `keep_clear`). The straight line from most of the house to the hole goes through the stage, and from the floor through whatever camera stands on it. So each piece is given its size, and its way is tried against a list of keep-outs, each a line with a radius and the seconds it counts for: the band where it stands and, once it is pulled, on its way; the rings while they are there (for anything over 2.5 m); every camera the director has in the Hall; each story shot's camera for as long as it holds; the whole of the crossing's orbit. A piece that would come inside one bows out to the side as it leaves, holds that while it passes, and comes back on the line as it arrives (`bulge`): the smallest bow of some hundred tried that clears everything, or the best there is. What starts inside a keep-out (the deck under the band) is let off its first moments. The Hall's cameras and story shots are written once (`HALL_CAMERAS`, `STORY_SHOTS`) and both placed and kept clear from there. The `hall_torn` shot stands beside the stage, not in the house: the crowd goes on the same moment, drawn in to the venue's origin, and a camera among them had the galleries go through the lens. Guests are not plucked up from within 7 m of a story shot's camera.
- **The outside goes first** (`story_event_horizon_props.exterior`, `story_event_horizon_beyond.exterior`). Two booms reach from under the great window toward the hole (a tapering truss in eight bays, six radiator panels standing off it, two tanks slung under it, a beacon mast at the tip), and a walkway runs round the outside of the sill: 45 pieces, each with its own rig. `tremor` takes the tip of the house's left boom (`TREMOR_GOES`: the mast, two panels, the last bay, a third panel, inside five seconds), and its story shot is outside, just over that tip, looking back down the boom at the lit rotunda as the pieces go by the lens; a spot from the hole's direction lights the outside for that shot only (a `Show` group `Unless` `ride_5`, which lands a second after it: move them together). The hole is behind that camera, so the swap of the Hall's picture of the hole for the traced one is not in the shot at all. Until `falling_in` the booms lose a piece every three seconds or so (`TREMBLE_GOES`), seen through the window as silhouettes on the disk; `falling_in` strips the rest from the tips in over eight seconds, the walkway with it, and then tears the window out (`WINDOW_GOES`, 3.6 to 12.6 s: `split_hall` cuts the window in 15-degree stretches of its sill and three storeys). Nothing inside the Hall moves before `T_OPEN`, six seconds into `falling_in`.
- **The schedule is the terror** (`Wreck.spread`): the plates from eight seconds into `falling_in` to `hall_torn`, the ones beside the window first, bunched toward the end; the dome on `tearing`; the columns and gallery walls on `breaking`, the hole's side first; the rest of the shell and the floor's tiles within three seconds of `hall_torn`; what stands on the stage on `horizon`, and then the stage.
- **The rings are a gyroscope that throws itself apart** (`gyro`, `SPIN_RUSH`, `RING_SPIN`, `RING_BREAKS`). From the song's cue (`fifth_ring_armed`: the clamps let go) the array turns: the outer ring flat in its own plane in the pylons' pins (tumbling, it would sweep through the drummer), each of the other four pinned across the ring outside it and tumbling end over end inside it, each entity the child of the one outside. One `Clock` group with `Rush` drives all five loops, so the song's `rush_` flags are its speed: from nothing at the cue to a stately turn, a kick on `tremor`, faster at every stage. Each ring is its bolted pieces (12, 10, 8, 8 and 6 of one arc mesh each, `RingArc<n>.obj`), and from five seconds after `breaking` they go, the outer ring first and the fifth last, three seconds before the horizon. A piece cannot fly off from under a turning parent, so each is two things: in the ring, a `Play` clip shakes it loose over its last second and takes it to nothing at its moment; and a copy stands in venue space where the ring had it at that moment (`ring_turn`, from the same sum of the `rush_` track the clock does), appears on the same frame and is torn away by `Wreck.tear` with a `fling`: it leaves the way it was moving, and the hole takes that out of it. A ring's charge nodes go out as its first piece goes; the core in the middle swells from the tremor on, flares as the last piece goes, and the beam goes out with it.
- **The stage comes apart in layers** (`story_event_horizon_props.stage`, `story_event_horizon_beyond.stage`, `STAGE_GOES`): 140 pieces, each its own mesh and rig. From two seconds into `horizon`: the rim in fourteen arcs; the deck's outer ring of tiles; the outer joists and ring beam that showed under it; eighteen things stored under the stage (road cases, sub cabinets, cable drums, lengths of truss), from the edge in as the deck over each opens; the middle ring of tiles; the footings in three tiers; the inner joists and beam; and last, once the band is off them (`band_pulled`, 7.5 s in), the tiles they stood on, the inner ring, the drum riser's wall and carpet, its frame and the hub: all gone by 10.6 s. The hole's side of each layer goes first.
- **The house goes a guest at a time**: the game's own crowd, on the song's `taken_` flags (above, The crowd, a guest at a time), from the moment the window is open. The generator bakes no guests.
- **Dust and glare** (`debris`, `glare`): stretched particles leave the Hall along the line to the hole, a `Show` group to a stage with `Unless` the next, each faster and thicker; a point light at the window is fiercer at each.
- **The hole is real from the tremor** (`gravity`, VenueLens). Until Contact's `tremor` the hole in the window is the Hall's own picture of one (the `KerrDisk` plane) among four meshes of stars, with the night sky itself on a dome behind them (`NightSky.obj`: the traced hole's own sky, the Milky Way across the window behind the hole, so the sky does not change at the swap). While the tremor's shot is on the gallery wall, they are hidden (a `VenueStory` group on `tremor`) and `cross_0` lands: from there the hole, its disk and the sky are traced, the same size and tilt as the picture was. The song's `cross_` flags then bring it on: a tenth of the sky's angle at `falling_in`, 19 by `hall_torn`, 29 at `horizon`. Nothing in the scene is scaled up to do it. The marker hangs under the venue's root, not the Hall's place: it is what the band is pulled at and stripped toward, and what the picture bends round, after the Hall is gone. On the frame of the cut to the wormhole a `Hold` key puts it at the tunnel's far end.
- **The disk** is the traced hole's. It lies a few degrees under the line from the hole to the band, so its near side runs out under the stage: when the floor goes (`hall_torn`) it is a sea of fire below. A `Play` clip on the marker tips it (6 degrees to 3.5 by `rings_taken`) until the band skims the gas, and back to 7 through the horizon, to show the disk from over it in the circle of sky that is left. Stretched particles and two lights put the gas across the stage (`disk`).
- **One hole.** There is one hole in the picture at a time: the Hall's picture, then the traced one. Anything else round and dark in the middle of it reads as a second one: a drive ring or a loop of cable dwindling down the axis (the last ring is gone a second before `horizon`, and the kit's leads go with the rings).
- **The horizon is one take** (`crossing`, `crossing_way`): a story shot with five waypoints goes half way round the band over the 15.5 s of the crossing, from the house's side looking into the hole to the hole's side looking back, climbing so that it ends on the line back the way they came, and closing from 10.5 m to 7 m for the look back. The waypoints are bunched so the turn is done by two thirds of the way and the shot holds while the circle closes behind the band. The song's `cross_` flags keep the black's edge a little ahead of the camera's turn (29 at the start, 51 as the camera comes side on, 76 on `last_light`, 100 at the end), so the edge is in the picture all the way round, and `red_` takes the circle to red as it closes. `leadr` keeps the band, and the circle behind them, right of the note highway. Under it: `band_stripped` 5.4 s in (the amps and stands go, then the mic, the guitar, the bass), `band_pulled` at 7.5 s (they come up off the deck as it goes from under them and dive at the hole, the drummer still playing on a kit that goes over with them), and `last_light` at 9.3 s, which is no cut: a spot from where the circle is, under a group that fades from `cross_84`. By the look back they are tumbling shapes on the circle, the last of the stage streaming past them.
- **The kit decays.** `band_kit_decays` lands two seconds into `horizon` (above, A decaying kit): each piece goes after its own last note, so through the crossing the drummer plays on less and less of a kit, and the last note, the crash and kick on the downbeat of the outro, takes the last of it on the frame of the cut to the wormhole, where the last pieces, the stands and the sticks are still going away down the tunnel. Contact's `NotesUntil` stops the chart there (`Docs/Hideout-and-Progression.md` → Story mode): the highway goes down as it does after any last note and the player watches the rest. The highway itself comes apart with the kit (`hud_decays`, above: The highway comes apart): the score first, then the lanes behind their last notes, the kick lane and the strike bar last, the final pieces flying down the tunnel's middle after the cut.
- **No lamps in the sky.** The Hall's show lights are under a group that hides on `tearing` (the dome they hang from goes), for the rest of the song; from there the band is lit by plain lights with `VolumetricMultiplier` 0 (`dark_light`), as everything in the wormhole and the multiverse is. A light the haze can see shows as a glow where it stands, and with no room round it that is a lamp hanging in space.
- **Three places, one on show** : the Hall, the wormhole and the multiverse are `Show` groups with `Cull` (`wormhole` hides the Hall; the wormhole is shown from `wormhole` `Unless` `multiverse`), and each holds its own `Wide`, `Crane`, `Desk` and story camera spots, so the director only has the cameras of the place on show.
- **The tunnel** runs on the way they were falling: its axis is the line from the band to the hole, the band in the middle of it. Its wall is twelve meshes, a third of the way round each of its four rolls, and each lights up from inside once every four beats (a `VenueBeat` with `Param` `Pulse`; the graph's `Flash` is the colour and `Arc` the stretch of UV x that lights), a beat after its neighbours, so each beat a different turn of the wall is lit; the far end's glow flares on the song's accents (`Trigger` `Accent`). The cloud is one unlit graph (`Assets/ShaderGraphs/Venue/Wormhole.shadergraph`: UV x the way round a roll, UV y from its dark root to its lit lip; a roll's back is a little lit, so there is something to see looking back up it); its `Origin` is in world space, so the generator adds the venue's origin (`VenueLayout::kVenueOrigin`), and played in Havana on the open scene the tunnel's far end is not brightened. Toward its far end the wall turns to `Mist`, the colour the far end's own light has at its rim (the halo's `Veil`); behind the band it goes to black over `Back` metres. The far end stands 340 m off.
- **The fall gathers speed in phrases** (`PHRASE`, `RUSH`, `STRETCH`, `NARROW`, `phrase_keys`): nine of them, four bars of the song each (7.75 s; the last is cut short by the crash). At the start of each the tunnel kicks on over a second and then creeps until the next. Three things carry it. The rolls stream on a `Clock` group marked `Rush`, at the set's `rush_` flags: 100, 120, 144 ... 430, and 560 at the crash (the generator's `RUSH` and the set's flags must agree). A `Play` clip on the tunnel's frame draws it out along its length (to 2.8 times) and closes it in (to 0.6): no further, because a roll is dark at its root and lit at its lip, and drawn out to seven times the wall beside the lens was all root and the tunnel a far-off lit ring in the dark. And the set's `ride_` and `lens_` flags go up with it: the shake, and the picture bent round the far end, which magnifies it and parts the colours. Streaks of the cloud's light come up the tunnel in three stages, more of them and faster. By the crash the wall is going by at about 630 m/s, sixteen rolls a second, from 40 m/s and three.
- **Each phrase is a shot** (`TUNNEL_SHOTS`, in the tunnel's own space): from behind as the kit goes; beside them; their faces from just ahead; the drummer close; over their shoulders, banking (`TUNNEL_ROLLS`); from further behind; from under them; behind and tight as the end starts to come; and the crash. All of them are inside the tunnel at its narrowest, as the director's own four spots are.
- **The end comes** (`END_COMES`, `END_AT_CUT`): for most of the fall it is a black disc in a bright ring, a dot in the far end's light. Eleven seconds before the multiverse it starts up the tunnel at 30 m/s, a `Play` clip: the ring grows to the width the wall has closed in to, and a black sheet wider than the tunnel spreads round it, so that nothing is seen past it. It eats the tunnel a roll at a time, goes through the band (they vanish into it one after another, the furthest ahead first) and reaches the last shot's lens on the frame the multiverse lands: black, and the cut.
- **The multiverse** begins at 355.75 s. The camera turns away from the shrinking throat toward five nearby universes and the destination. The distant families travel with them against a fixed star sphere. The clocked flight in `story_event_horizon_beyond.multiverse` slows exponentially to show successively smaller branches of the spiral. At `tv_off` (373.4 s) the destination’s local origin reaches `BAND`. Keep that mesh at unit scale with local +Y pointing back along the flight. The `UniverseBoundary` shader uses this alignment to measure the remaining gap and spread a wave over the surface, including on a direct seek. Hold the final camera beyond the cue so the CRT collapse covers the cut. The sky needs `far_100000!` and `haze_0!`.
- **They are strung out** (the set's `stretch_` flags, above): from the cut to the tunnel each of the band is drawn out toward its far end, a little more with every phrase, the head end the most: a third longer by the shot from beside them, twice their length by the drummer's close shot, stretching off both sides of the frame as the exit rushes toward them. Their colours come apart as they go (the `split_` flags) and, as the end comes up, the threads close on a single point just short of it (`gather_`): sewn together. Thrown out into the multiverse they snap back to their own shapes inside a second.
- **Its shots**: from ahead of them looking back as they are thrown out (2.4 s: the mouth falling away behind, a burst of the tunnel's light with them); from behind them the way they are going, the mouths coming up out of the dark and going by (3.1 s); from over them looking down past the band at the floor far below, the mouths hanging in between (5.5 s); from over them again, steeply down, as the floor comes up under them, takes them, and a tenth of a second later the lens.

All of it is a block-out.

**Captions.** A story moment with a `Caption` shows that line over the highway for `CaptionSeconds` (4 by default) from its cue (`VenueShow::StoryCaption`, the HUD's `story_caption`).

**The story sky** uses a song's own flags (`GigSession::MakeStage`, `VenueShow::UpdateStorySky`). With `sky_<hour>` the venue uses the procedural sky, indoors or outside. Hours interpolate linearly and can pass 24. For example, `sky_30` means six the next morning. Repeating the same hour holds the light steady. `sky_off` restores the venue background. A shot with its own `sky<hour>` tag temporarily uses that hour from the ground, as in My Hero's ward.

| Track | Effect |
| --- | --- |
| `alt_<metres>` | Adds virtual altitude to the camera while the set stays in place. The wind follows song time, including after a seek. The layer starts at 400 m, is 600 m thick and uses cloud density 0.64. |
| `cover_<percent>` | Controls how much of the low layer fills in. At full cover the tops still have relief. |
| `clear_<percent>` | Opens a gap around the camera in the low layer only. Leave this out to pass through the cloud. |
| `heaps_<percent>` and `towers_<percent>` | Set nearby cumulus congestus and distant thunderheads. In a climb the heaps can reach 3400 m above the base and drift past the camera. |
| `high_<percent>` | Sets the high deck of cirrus streaks and broken altocumulus. Free Bird uses `high_40` as the band emerges. |
| `north_<degrees>` | Turns north clockwise from +Z, rotating the wind and the direction of sunlight. |
| `detail_<percent>` | Holds the requested `CloudQuality` until the next key. The default is 100. At 400 the cloud image can reach full render resolution. The player's graphics preset caps the cost. |

All tracks except detail interpolate between their keys. The sun and moon follow the sky clock. Daylight reduces bloom, changes the haze and extends the far plane to 4.5 km. Build the ground out to the horizon and avoid a competing sky dome. The engine composites cloud up to each visible surface, including the band’s translucent shells. Ground haze fades away over the first 300 m. The climb also eases off film grain to keep thin cloud visible.

For a set with simulated altitude, `SceneUnderClouds` places scenery below −30 m or beyond 900 m horizontally behind the cloud. Keep foreground objects inside this region. Free Bird's fields, hedges and woods extend 3 km to a rim of hills. The far ground colour matches them. The sky's cloud shadow map shades the scene as the clouds move.

**Free Bird** starts at `ascent` with `detail_400` and `north_196`. The camera reaches 330 m at `clouds` and passes into full cover eight seconds later. It emerges at 1050 m at `heavens_light` with 62% cover, rises to 1250 m at `gates` and reaches 1400 m at `apex`. The gaps close before `earth_lost` culls the terrain. The downward shot at `free_fall` restores the terrain behind the cloud. The plunge still starts at `earth_back` when the band clears the 400 m base. Sunlight lasts through the crossing and fades on the way to `fell`. Edit the keys in `Design/Story-Mode-Setlists.json` and run `python3 Tools/Story/make_story.py`.

**Story shots.** A `Custom` `VenueCameraSpot` tagged `story/<flag>` is the shot the director cuts to when that flag lands during the song (not when it was already set at the start), over every other shot, the arrival intro included (`Director::SetStoryShots`). More of the tag, separated by `/`: a number is how long it holds (5 s without one), `hand` shoots it handheld, `pov` is through someone's eyes (the near plane comes in from 10 cm to 2 cm, so their own arm beside the lens isn't sliced off), `lin` runs its move at one speed from first frame to last instead of easing it, and bolts the camera to that move (a camera keeping pace with something on a `Clock`: the framing's usual easing leaves it 0.4 s behind, which at hell's 32 m/s was 13 m under the ledge it was meant to stand on). A `lin` shot ends at its authored duration even if the next chart cut is close. Holding its last frame would let the scenery run through the camera. With waypoints a `lin` move carries its first and last steps on past the ends, so evenly spaced spots in a line are passed at exactly one speed. `lights` keeps reds, blues and fire in colour through any look for that shot alone (heaven's cuts to the crash on Earth). `heli` shoots it from a helicopter on a long lens: the aim hunts and overshoots (by a share of the frame, so a tight lens keeps its subject), the airframe buzzes, the horizon rolls, and the zoom breathes and now and then punches in. `ride` (or `ride0.6`, an amount) bolts the camera to something on the move for that shot: it rattles, heaves and takes the bumps as every camera does in a venue with `Ride` set (1 a fast highway). The spot itself can't move with anything, so stand the vehicle still and run the world past it on loops (the inside of the ambulance and the gurney in My Hero's cut-aways, `Tools/Venues/story_afterlife_rescue.py`). `sky<hour>` (`sky12`) puts the shot under the engine's procedural sky (its clouds and sun) at that hour for as long as it holds, whatever the venue has behind it, and gives the venue's own back after (`VenueShow::UpdateShotSky`; the sun is kept low and due -z at midday, so a window facing -z has it). A second spot tagged `story/<flag>/end` is where the shot moves to over the hold (eased): a pull back, a crash zoom. Spots tagged `story/<flag>/w1`, `/w2`, ... are passed through on the way, in order, on a smooth curve (a crane up the stairs, a zoom that overshoots and comes back). `f<metres>` on the first spot or the end (`story/ascent/14/f0.46`) pulls focus to that distance and softens everything off it; when the two differ the focus racks from one to the other. `leadl` / `leadr` keep the shot's subject clear of the note highway, which runs up the middle of the screen: aim the spot at the subject, and while the highway is up the camera turns so that the middle of its view sits 60% of the way out to the left / right of the picture (the director's lead room, `Director::LeadRoom`), through the whole move; as the highway goes down for a rest and comes back, the turn eases out and in again. The turn is an angle from the lens's width, so it holds on any screen from 4:3 to 32:9. It turns about the vertical: no use on a shot looking straight up or down. Leave it off a shot that has to stay centred whatever the highway covers (a symmetrical reveal, a cabin too narrow to turn in). `calm` stops the picture pushing in on the beat for that shot (a quiet room after the last note: the beat grid runs on under the ring-out). Story spots are never used for the director's ordinary cuts. `--venue-shot spot:<tag>` holds one to frame it.

`venuegen.Scene.story( name, parent, flag, when_set, fade, pos )` makes the group; put the props under it. Crowd areas and spots can't be gated (the show builds those once): the crowd goes a guest at a time on `taken_` flags or whole on `crowd_gone`, above, and a camera spot under a hidden group is left out by the director. To preview a story state headlessly add `--story <set id> --story-song N` (1-based; the songs before N have happened) and `--story-cue-at <seconds>` to move the song's cue (0: already landed). The log says `[Venues] story: P props, set ... song N, F flags set, C at the cue (...)`. In a game, `--gig <set id> --story-song N` plays that song of the set, and in non-Retail builds the gig board has DEBUG: PLAY SONG 1-5 buttons on each story set.

## What the loader strips

`VenueScene` reads the scene (`SceneStreaming::ReadScene`), remaps asset references (so mods resolve), strips unsafe content, deserializes it under the venue root with GUIDs remapped and no cores, then collects the markers into a plan. Stripped, with a logged count:

| Stripped | Why |
|----------|-----|
| Scene Cores | The game owns the cores; a venue is data, not systems. |
| `ScriptComponent` | A mod scene must not run code on load. |
| `UIDocument` | The game owns the UI. |
| `Camera` (and `PostProcess`, `FlyingCamera`, `CameraSway` on that entity) | The director owns cameras; use `VenueCameraSpot`. |
| `AudioListener` | The game already has one. |

`Tools/Venues/check_venue.py` flags all of these as errors.

## Fallbacks

- No `VenueInfo` or no Drummer spot: not a venue; the game uses the procedural room it would have picked.
- A missing optional spot (guitar, bass, vocals, keys): that member is absent.
- A shot kind with no camera spot keeps the director's own shot (a `Wide` spot replaces only the wide, and so on).
- No crowd areas: the plan has no crowd to build.
- No directional light: the game adds a key light. More than one shadowed light is not supported.
- A missing model or texture is the engine's usual asset failure (logged); `check_venue.py` catches the path first.
- Bad `venue.json` or missing scene: the folder is skipped with a log line.

## Two ways to author

### In Havana

1. Create a folder `Assets/Venues/<Id>/` with a `venue.json` (copy the Template's).
2. Make a new level and save it there as the scene named in `venue.json`.
3. Build the room from meshes and models; add `Light` components and lights.
4. Add the markers: create entities and use **Add Component, Venue** for `VenueInfo` (one), `VenueSpot` (Drummer at least), `VenueCrowdArea` (and `VenueCrowdKeepOut` for the floor it keeps off), `VenueCameraSpot`, `VenueScreen`, and `VenueShowLight` beside each cued light's `Light`.
5. Run `python3 Tools/Venues/check_venue.py Assets/Venues/<Id>`, then preview it (below).

### From Python

`Tools/Venues/venuegen.py` is a small standard-library writer for the scene format. It is deterministic (GUIDs come from a seed and creation order, so rerunning gives the same bytes), which is what you want for a scene that is regenerated rather than hand-edited. `write` emits every parent before its children (the loader needs it) whatever order you created or reparented entities in, moving an entity only when its parent would otherwise come after it. Its `Scene` has `group`, `box` / `slab` (a cube is 2 m at scale 1; `box` takes metres), `prop` (a `Model`), `light`, `info`, `spot`, `crowd` (`posed_rows`, `rows_from`, `outline`), `keep_out` (`shape`, `height`, `margin`), `fx`, `camera_spot`, `screen`, `story`, and `write`; `write_venue_json` writes the catalogue file. A minimum, after `Tools/Venues/make_template.py`:

```python
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, repo_root, write_venue_json

s = Scene(seed=2001)
root = s.group("My Venue")
marks = s.group("Markers", root)
s.slab("Floor", root, -12, 12, -0.2, 0.0, -16, 11, (0.3, 0.3, 0.33))
s.light("Wash", root, (0, 6, 1), "Spot", (0.4, 0.5, 1.0), 1200.0, 16, rot=(70, 0, 0),
        inner=25, outer=45, show="Wash", group=0)
s.info(marks, "My Venue", "Me", room_back=-16, room_ceiling=7, half_width=12, desk_z=-13)
s.spot(marks, "Drummer", (0, 0.5, 6.0))
s.crowd("Crowd", marks, (0, 0, -8.5), 14, 9, 60)
folder = os.path.join(repo_root(), "Assets", "Venues", "MyVenue")
os.makedirs(folder, exist_ok=True)
s.write(os.path.join(folder, "MyVenue.lvl"))
write_venue_json(folder, "My Venue", "MyVenue.lvl", author="Me")
```

`make_template.py` and `make_backyard_greybox.py` are the working examples; keep the generator beside the venue so the scene can be rebuilt.

## The Template

`Assets/Venues/Template/` is the smallest valid venue and the place to start: a floor, a back wall, a 0.5 m stage with a raised drummer platform, all five spots, one crowd area, a camera spot, two cued washes and a static key light. It is `Hidden`, so it is loadable with `--venue Template` but not in the menu. Copy the folder, rename it, rename the `.lvl`, edit `venue.json`, and open it in Havana. `make_template.py` regenerates it.

## Checking and previewing

```bash
python3 Tools/Venues/check_venue.py Assets/Venues/<Id>
```

`check_venue.py` checks `venue.json` and the scene file, scene format v2, unique GUIDs, parents existing and listed before their children, registered component names, that asset paths exist, exactly one `VenueInfo` and one Drummer spot, at most one shadowed light, at most 40 show lights, `VenueShowLight` only on an entity with a `Light`, and no current Camera, scripts, UI documents or Cores. It exits 1 on errors; warnings do not fail.

To see it, run the game headless from the repo root (this uses the DLC sandbox so `--play-track 0` is a known song; run it from `/tmp/drumsmith-baseline-sandbox` for a stable track index):

```bash
flock /tmp/drumsmith-build.lock env HEADLESS_DISPLAY=:97 ./Engine/Tools/NixEnv.sh env -u NIX_CC \
  ./Engine/Tools/Headless.sh ./.build/Game_linux_Debug/Game_EntryPoint_x64 \
  --scene Assets/Example.lvl --play-track 0 --frames 60 --frame-time 0.016666667 --no-audio \
  --venue-only --venue <Id> --venue-time 60 \
  [--venue-eye "x,y,z,tx,ty,tz,fov"] [--venue-moment 5] [--venue-shot <name>] [--highway-log] \
  --screenshot out.png --exit
```

`--venue-eye` puts the camera anywhere in venue space to inspect the set; with `--venue-only`, `--venue-capture-highway` keeps the highway's board and rails drawn over the venue (and story shots take their `leadl` / `leadr` turn), to judge a shot's framing against it, and `--venue-lead` takes the turn without drawing the highway (the board darkens what is under it); `--venue-mood <0..1>` holds the player's mood (`VenueMood`); `--venue-moment 5` fires a peak every 5 seconds so the effects and strobes show; `--venue-shot` holds a director shot; `--venue-bloom 0` takes the director's bloom off, to see whether a member who whites out is over-lit or only glowing (`Docs/Venue-and-Band.md` → The glow up close). On a desktop, just run the game with `--venue <Id> --play-track N`. The other venue flags are listed in `Docs/Venue-and-Band.md` → Settings and flags; `--venue-plan-test` is a dev flag that moves the drummer to the bass spot turned 215 degrees and drops the bass and keys.

### Previewing in Havana

Two ways, both in the editor build (`.build/Editor_Debug/Havana`):

- **Play the venue scene itself.** Open the venue's `.lvl` and press Play. If the scene has a `VenueInfo`, `VenuePreviewCore` (added by the Track Editor widget whenever a scene loads, and never saved into the scene) builds the band, crowd, director cameras and cued lights around the open scene in place, playing to a demo chart (the first library song with a chart, else a built-in rock beat) on a loop. Stop puts the scene back. The Cores inspector shows "Playing to: ..." or why the scene isn't a venue. In this mode there is no highway, so F7 does nothing, and there is no audio.
- **The Track Editor's preview.** With a song open, the toolbar after the Game Preview (eye) button and the Both/Highway/Scene combo has a venue combo: the song's own pick (the default), Arena/Club/Festival, every registry venue (hidden ones marked), the song's own venue folder, and the open scene. A running preview rebuilds at once. **Reload Venue** (the refresh icon) rescans `Assets/Venues` and re-reads the `.lvl` and `venue.json` from disk, so a scene saved in Havana or regenerated by a script shows on the next click. Models and textures already loaded stay cached until the editor restarts. On a narrow window the combo can be clipped off the end of the toolbar.

Editor flows drive both: `track-preview-venue <id|room|path|song>`, `track-preview-reload-venue`, `track-assert-preview-venue <text>` and `track-assert-venue-play <0|1>`; see `Assets/Scenes/Tests/TrackEditorVenueFlows.edscript` and `VenuePlayFlows.edscript` (run with `Engine/Tools/RunEditorFlows.py --editor .build/Editor_Debug/Havana --wrapper Engine/Tools/Headless.sh --only TrackEditor` or `--only VenuePlay`).

A fixed-step venue reel can use `--venue-only --venue-capture-from 38.8 --frame-time .04`. The venue starts at that chart time and advances one simulation step per frame, including when software rendering runs slower than audio playback.

## Shipping: cooking

Retail builds never cook assets. A shipped venue, and any mod, must carry the compiled twins next to its sources: `.dds` for textures and `.assbin` for models. Run a tools build or Havana's Build Assets once and ship the results. Without them a venue works in a development build and renders without its models or textures in a Retail one. See `Engine/Docs/Cooking.md` and `Engine/Docs/Modding.md`. Models that are shared between venues belong in `Assets/Models/Venue/`, with a provenance README like that folder's (source pack, original file, licence).

## Known gaps

As of 2026-12-02 (DRU-66, DRU-67):

- The director's crowd-surfer shot is placed for a crowd facing the stage (+z): a surfer on a `RowsFrom` `Facing` area beside or behind the stage is followed from the usual platform.
- `VenueFx` are not on the song clock (particles run on real time) and are not cued by a story flag: for a one-off burst on a flag, put a `ParticleSystem` with a `BurstCount` under a `VenueStory` group.

As of 2026-12-11 (Contact's desk and the stretch):

- A stretched member (`stretch_`) casts the shadow of their own shape, and an outline round them is not stretched. What is torn from them goes by its own rig, unstretched.
- A hand goes to a `VenueHold` in a straight line and does not avoid what is between (the desk's own bridge, the other arm): place holds where the way to them is clear. Only the singer has a `Station` pose.
- A hold follows the scene one frame behind (the band is posed before the story's clips move).
- Contact's desk and the singer's place at it are Contact's only: the other four songs of the set have the singer at the mic as before, and nothing explains where the desk comes from at the hand-off.
- The desk's shots from the house's side are cut against the venue's show lights as they happen to be: the desk and the singer take the wash's colour.

As of 2026-12-11 (Contact's ending):

- A venue's show lights are not part of a place unless they are put under its `VenueStory` group: StoryEventHorizon's are under one that hides on `tearing`. A plain light shows as a glow in the haze where it stands unless its `VolumetricMultiplier` is 0.
- The traced hole (`cross_`) is behind the scene by the scene's depth: particles and other transparent things write none, so they are added over it and a near one is bent with the picture. The venue camera's far plane is 400 m unless the song's `far_` flags say otherwise: nothing else a story builds can stand further off than that.
- `tv_off` darkens the venue's picture and the HUD, not the note highway: a flag cued while notes are still coming leaves the highway over a dark screen.
- `crowd_gone` shrinks the crowd toward the venue's origin, wherever the story says they went. Guests taken one at a time (`taken_`) go round the camera spots as they stood when the plan was made, not round a camera the director has moved since; the mob's figures are rigid, so only their arms flail.
- The lens bends the venue's picture only: the note highway and the HUD over it stay straight.
- Nothing in Contact's fall has a sound of its own (`VenueSound` could carry a rumble).
- Something torn from the band (`band_stripped`, `band_kit_taken`, `band_kit_decays`) tumbles and shrinks; it is not drawn out long and thin as the venue's own debris is.
- A drummer coming off the throne (`band_kit_taken`, `band_kit_decays`) goes from seated to standing in one frame at the end of 0.8 s of easing the seat up: hide it in the moment's violence or under a cut.
- A `Rush` group's speed is the song's one `rush_` track: two streams at different speeds need a clip of their own each, and two uses of it in one song (Contact's rings, then its tunnel) have to share the track end to end.
- A story camera move whose lens passes under (or over) its own aim turns right over on the way: keep both ends of a move on one side of what it looks at (Contact's `worm_under`).
- The venue's haze thickens below the stage: anything hundreds of metres under the camera is painted out unless the song's `haze_` flags thin it.
- Contact's tunnel end comes up the tunnel at 30 m/s while the wall goes by at twenty times that: it reads as the end arriving, not as a thing at the wall's speed.
- Contact's debris is routed round the cameras it knows of (the Hall's spots and the story shots, where they are written in `story_event_horizon_beyond.py`): a spot added to the scene by hand is not kept clear.

As of 6840e53:

- The scene stage's shot offset is translation only.
- Directed shots of non-drummer members in the Backyard are under-lit.
- With `BuildSet` on, the riser and each member's floor dressing (pedalboard, wedge, setlist, tape, the keys corner) follow their spot (DRU-69), but the amp walls, DI boxes, cable runs, flight cases and the truss stay where the procedural rooms have them.
- No marker sets the sky's colours or lyrics screens beyond one band. Fog density is relative (`Haze`), not in absolute terms.
- Nothing has been seen on a real GPU or in motion at speed, and Win64 and macOS have not been built.
- Venue packs cannot come from the DLC server (it needs an index type and an install path).
- A crowd area's rows and mob grid run along venue x and z: a turned `Rectangle` or `Oval` area fills from the edge of the square around it, not from its own turned edge.
- The fog is distance fog whose density is the show haze's times `Haze` (above): nothing shows past about 150 m at the usual density, so a sky has to be a dome about that far out with its light turned up (StoryHeaven's is 185 m: it has to clear the wings of the great angel, and whatever stands outside a dome is cut off by it). A see-through surface fogs itself, so an additive glow card far off in a bright-fog venue shows as a square: use an emissive mesh there.
- A venue's own meshes (`Tools/Venues/story_afterlife_mesh.py` is the newest writer): in the OBJ, v = 1 is the image's top row, and a card facing +z seen from in front has +x on the left. A `Model`'s part override takes a whole `StandardMaterial`.
- The renderer reserves room for 1,024 see-through meshes a view (`BGFXRenderer::kMeshTransparencyTempSize`); a debug build asserts past it.
- Screen-space ambient occlusion fades out with distance (2026-12-09, ME-491): with the venue camera's 0.5 m radius it is full to about 230 m and gone past about 460 m (102 m and 205 m on a `plan.Eyes` shot's 0.02 m near plane). Far ground gets none, and no longer gets the thin dark rows it had before the engine fix (DRU-111). Checked in Free Bird's ascent stills only (185 to 216 s, Debug build, RTX 4090), not watched in motion.

## Key Files

- `Game/Source/Components/Venue/VenueMarkers.h`: the markers
- `Game/Source/Venue/VenuePlan.h`: the plan a scene is read into
- `Game/Source/Venue/VenueScene.h`: the loader
- `Game/Source/Venue/VenueRegistry.h`: discovery and the choice order
- `Game/Source/Venue/VenueShow.h`: the show that builds from the plan
- `Tools/Venues/venuegen.py`: the generator library
- `Tools/Venues/check_venue.py`: the checker
- `Assets/Venues/Template/venue.json`: the starting point

## Related Docs

- `Docs/Venue-and-Band.md`: how the show behaves
- `Docs/Stage-Lighting.md`: light cues
- `Docs/Venues/Backyard-GPT-Go.md`: the brief for building the real Backyard
- `Engine/Docs/Modding.md`: the mod overlay
- `Engine/Docs/Cooking.md`: compiled twins
