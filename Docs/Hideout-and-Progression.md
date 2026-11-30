# Hideout and Progression

> Verified against the working tree on 2026-11-18 (game commit 7ee80ad plus the uncommitted rooms work; the radio's room speakers against 43ba35b plus the working tree). Engine submodule at f401189d. Headless (lavapipe) captures, editor UI automation and unit tests only: nothing here has been played with sticks or heard on speakers yet.
>
> Story songs beaten one at a time (Story mode → Beating a song, One sitting, Older profiles, The gig board) were added on 2026-11-27 against the working tree on game commit 63e7ea2, and checked with unit tests, headless captures of the board and two autoplay runs.
>
> The band's looks (DRU-107: The band's looks, `BandRoster`, profile version 3, the player's own drummer) were added on 2026-11-28 against the working tree on game commit 63e7ea2, and checked with unit tests, headless Basement captures of the panel on three members, one KEEP IT driven through the real page, and a concert run with `--band-debug`.
>
> The library's shelf and the radio's records (DRU-109) were added on 2026-11-28 against the working tree on game commit 63e7ea2, and checked with unit tests and headless (lavapipe, night) stills of every room's shelf and crate, with and without the page over them. Nobody has seen a record slide out in motion or moved along the list with a mouse.

The main menu is a room, the hideout. It starts as a basement and moves up to a garage, a rehearsal space and a studio as the player plays gigs. A label floats over each thing in the room: the kit plays a song, the practice pad opens the lessons, and so on. What the player has done is kept in a profile. Data-driven rules turn that record into a room, items, lessons and venues. Library songs are never locked.

## Overview

Four pieces, each usable without the next:

1. **The record** (`PlayerProfile`, `Docs/Game-Architecture.md` → Player profile): each song's bests and each lesson's results, saved in `Profile.json` when a run finishes.
2. **The rules** (`Progression`, `Assets/Progression/Progression.json`): rooms (tiers), gigs, the lesson ladder, milestones, items and venue gates. `Progression::Evaluate` turns the record into unlocks and queues a notice for each new one.
3. **Gigs** (`GigSession`): a short setlist from the player's own library, played back to back at the gig's venue. Its average accuracy decides whether it is completed, and completing one moves the hideout up.
   **Story mode** (`Assets/Progression/Story.json`, below) rides on the same rules and sessions: thirteen authored five-song sets, their songs opened one at a time (beating a song opens the next, and the set passes when every song is beaten), with auditions that fill the band's seats between them.
4. **The room** (`Hideout`, `Assets/Hideout/*.lvl`): the tier's scene, loaded behind the main menu. It shows unlocked items, labels the stations, flies the camera to the one picked, and plays the menu music as the radio in the room would.

```mermaid
flowchart LR
    Run[A song or lesson finishes] --> Rec[PlayerProfile records it]
    Rec --> Gig{Part of a gig?}
    Gig -->|last song, average passes| Done[CompletedGigs]
    Gig -->|no| Eval
    Done --> Eval[Progression::Evaluate]
    Eval --> Unl[Tier, items, lesson steps, venues, notices]
    Unl --> Room[Hideout: the room, its items, the notice]
```

## Key Files

| Path | Role |
|------|------|
| `Game/Source/Config/PlayerProfile.h/.cpp` | The record and `Profile.json` |
| `Game/Source/CoreGame/Progression.h/.cpp` | The rules: loading, `Holds`, `Evaluate`, lesson and venue gates, `Setlist`, `Collection` and `MostPlayed` |
| `Assets/Progression/Progression.json` | The journey itself: tiers, gigs, lesson steps, milestones, items, venue gates |
| `Game/Source/CoreGame/GigSession.h/.cpp` | The gig (or story set) being played |
| `Assets/Progression/Story.json` | Story mode: the sets, the auditions and the rewards' items. Generated: don't edit it |
| `Tools/Story/make_story.py` | Writes `Story.json` from `Design/Story-Mode-Setlists.json`, the writers' manifest (staging, cues, alternates, casting) |
| `Tools/Story/make_stub_songs.py` | Writes a stand-in song in `Assets/DLC/Story/<Artist - Title>/` for every story song the library hasn't got |
| `Design/Story-Mode-Setlists.md` | The story as written: every set's songs, staging and rewards |
| `Game/Source/Hideout/Hideout.h/.cpp` | The room behind the main menu |
| `Game/Source/Hideout/HideoutDebug.cpp` | The debug menu (F2) |
| `Game/Source/Hideout/HideoutRecords.cpp` | The song library's shelf: the run of records behind the library page |
| `Game/Source/CoreGame/BandRoster.h/.cpp` | The hired band as the player made them: each seat's member, their look over the candidate's, `Keep` |
| `Game/Tests/Source/BandRosterTests.cpp` | Looks, fallbacks, names and saving them through a restart |
| `Game/Source/Components/Hideout/HideoutMarkers.h/.cpp` | `HideoutStation`, `HideoutItemSlot`, `HideoutView`, `HideoutMotion`, `HideoutDrummer`, `HideoutMember`, `HideoutSpeaker`, `HideoutBandName`, `HideoutWhen`, `HideoutReadout`, `HideoutRecords` |
| `Assets/Hideout/Basement.lvl`, `Garage.lvl`, `Rehearsal.lvl`, `Studio.lvl` | The rooms (generated) |
| `Tools/Hideout/make_hideout.py` | Writes the rooms with `Tools/Venues/venuegen.py`: `basement.py`, `garage.py`, `rehearsal.py` and `studio.py` in `Tools/Hideout`, with helpers from `hideoutgen.py` |
| `Tools/Hideout/make_textures.py` | Draws `Assets/Hideout/Textures/*.png` with ImageMagick: concrete, wood, cardboard, egg cartons, foam, blankets, rugs, the banners, the posters, the flyers, the screens, the whiteboard, the windows by day and night |
| `Tools/Hideout/make_sounds.py` | Synthesises the room tone in `Assets/Hideout/Sounds/*.wav` with ffmpeg |
| `Assets/Fonts/PermanentMarker-Regular.ttf`, `GochiHand-Regular.ttf` | The handwriting: marker and pen, in the textures, the world text and the labels (Apache 2.0 and OFL; their licences beside them) |
| `Assets/MainMenu.lvl` | The menu camera with the room's `PostProcess`, the menu's page, and the song library's page (hidden) |
| `Assets/TrackList.lvl` | The same scene started at the library (`MainMenuController::StartInLibrary`): where leaving a song, and the DLC, practice and stats pages, come back to |
| `Game/Tests/Source/PlayerProfileTests.cpp`, `ProgressionTests.cpp` | The record, the rules, the shipped journey and story, setlists, gigs, story songs (open, beaten, set pass, one sitting, shows, older profiles) and auditions, venue gating |
| `Game/Source/CoreGame/RecordCollection.h/.cpp` | The record collection's model: formats, the collection, most played, storage units, what changed |
| `Game/Tests/Source/RecordCollectionTests.cpp` | The collection's rules, ordering, storage, notices, and the shipped `Collection` block |

## How It Works

### The rules

`Progression.json` has six lists. A `Requires` object can sit on anything and holds when every field it sets holds:

| Field | Holds when |
|-------|-----------|
| `Tier` | the hideout is at that tier or above |
| `Gigs` | those gigs are completed |
| `LessonSteps` | every lesson of those ladder steps has passed |
| `LessonsPassed`, `SongsPlayed`, `FullCombos` | the profile counts at least that many (different songs) |
| `SongsAtAccuracy` + `Accuracy` | that many songs have a best accuracy of at least that |
| `StorySets` | those story sets passed |
| `Members` | those band seats filled (`bass`, `guitar`, `vocals`, `keys`) |

- **Tiers** are the rooms in order, each with its `Scene` and `Rewards` (item ids). The first needs nothing. The hideout moves to the highest tier whose requirement holds, and never moves back down.
- **Gigs**: `Venue` (a registry id such as `Backyard`, or a room name `Club` / `Festival` / `Arena`), `Songs`, a notes-per-second range (`MinNotesPerSecond`, `MaxNotesPerSecond`; `m_noteCount / m_duration`, a stand-in for difficulty since charts carry no rating), optional `SongKeys` (song folders to use first), `PassAccuracy` and `Rewards`.
- **LessonSteps**: the ladder. A step's `Lessons` (practice lesson ids) open together when its requirement holds. A step with no requirement is open from the start. Passing every lesson in a step gives its `Rewards`. The shipped ladder covers all 16 lessons, and a test checks that.
- **Milestones**: a requirement and `Rewards`.
- **Items**: `Id`, `Name`, `Description`, and `Slot`, the `HideoutItemSlot` that shows it.
- **Venues**: free play's gates. A venue with no gate is always open.

`Evaluate` loops until nothing changes, so one unlock can lead to another (a gig moves the tier up, which opens the next gig). Each unlock goes into `PlayerProfile::UnlockedItems` as `kind:id` (`tier:garage`, `item:practice-pad`, `step:grooves-1`, `lessons:rudiments-1`, `milestone:first-song`, `gig:club-night`, `venue:Club`), so it is announced once. Its text is also queued on `PlayerProfile::Notices`. It runs after every recorded result (`NoteHighwayCore::RecordResult`, which shows the new unlocks on the results screen) and when the hideout loads, which also gives a new player the first room's rewards.

`--unlock-all` (`Progression::UnlockAll`) opens every lesson, gig, venue and item, without touching the profile. A missing or broken `Progression.json` also opens everything, with a log line.

### Story mode

`Progression` also loads `Story.json` (`LoadStory`; a root passed to `Load` with `Sets` or `Auditions` loads them too, for tests). The design is `Design/Story-Mode-Setlists.md`; `Tools/Story/make_story.py` turns its manifest into the game file, keeping only what the game reads.

- **Sets** (`ProgressionStorySet`): `Act`, `Name`, `Description`, `Venue` (a gig venue, or empty to keep the player's own: the basement and the radio studio have no stage room yet), `VenueBase`, `PassAccuracy`, `Meter` (the crowd meter's tuning for its songs: `Docs/Gameplay-Note-Highway.md` → Crowd meter, Failing a song), `Requires`, five `Songs`, `Rewards`, `MovesInto` (a tier id), `Audition`, and the flags `Credits` (passing it ends the story), `PostCredits` (shown only once the credits have rolled) and `OneSitting`.
- **Songs** are recordings, not charts: `Artist`, `Title`, `Spotify` and `Flags` (the venue's state once the song is done). `StorySetlist` finds each in the library by the chart's `Links.Spotify` track id, else by the first artist and the title with "- Remastered…" and "(feat. …)" cut. A song with no chart is -1, and the set can't start until every song is found. **When charting a story song, put its Spotify link in the chart's Links** so a retitled chart still matches.
- **Stand-ins.** `make_stub_songs.py` gives every story song the library lacks a folder in `Assets/DLC/Story/` (the library reads that folder's song folders too, `TrackDatabase::kStoryFolder`): a 120 BPM click as `song.ogg` for the recording's length, a plain rock beat as `NoteData.txt`, and a `TrackData.txt` with the recording's Spotify link, `DLCSource` `story-stub` and `Genre` "Story: <set>". So every set plays now. The manifest's `ProposedSets` (sets not yet placed in the campaign, such as `Design/Highway-to-the-Afterlife.md`) and any song's `Backup` get stand-ins too. A song already in `Assets/DLC` by artist and title gets none (five of the 65), and an existing folder is never rewritten without `--force`. To chart the real song, put its audio and chart in that folder, or put the real song anywhere in `Assets/DLC`: `StorySetlist` takes a real chart (by link, else by artist and title) over a stand-in (`DLCSource` `story-stub`) even when only the stand-in carries the link. The stand-ins are ordinary songs, so free play and the side gigs list them too. Deleting one from the song list doesn't work (`RemoveTrack` only deletes folders directly under `Assets/DLC`).
- **Beating a song.** A set's songs open one at a time. The first opens with the set; each one after it opens when the song before it is beaten. A run beats its song when its accuracy reaches the set's `PassAccuracy` (the mark itself is enough) and the crowd meter didn't fail it: `GigSession::SongBeaten( GigSongRun, set )` is the one place that rule lives. `GigSongRun` is the run's `Accuracy` and `MeterFailed`; `NoteHighwayCore` runs the meter in a story song and reports both (`Docs/Gameplay-Note-Highway.md` → Failing a song: a run the meter ended reports its accuracy over the whole chart). `GigSession::Verdict` words the same rule for the results: BEATEN, NOT ENOUGH (finished under the mark) or FAILED (the meter). The set passes when every song is beaten. The set's average no longer decides anything (a side gig still passes on its average: Gigs, below).
  - *What is kept.* `NoteHighwayCore::RecordResult` gives each recorded run to `GigSession::RecordSong`, then `GigSession::Bank` writes the profile and it is saved, so leaving mid-set keeps it. A set's record (`PlayerProfile::Story[set]`, a `StoryRecord`) has `Banked`, each song's best accuracy from any finished run, beaten or not (-1 for none), and `Beaten`, a flag per song, set only by a run that beat it. A worse run later takes nothing back: the song stays beaten and `Banked` keeps the best. `Complete` sets `Passed` when the last song is beaten.
  - *The questions* (`Progression`): `StorySongBeaten( set, song, profile )`, `StorySongOpen( set, song, profile )` (the set is booked, and it is the first song, or the one before it is beaten, or it is beaten itself), `StorySongBest` (its `Banked`), `StoryNextSong` (the first song not beaten, which is always open; the top once all are) and `StoryPassed` (every song beaten, or the record's `Passed`). `CampaignSong( track, profile )` says which campaign song a library track is and whether it is beaten (also by song key); a set of `ProposedSets` is not the campaign.
  - *In a session.* `BeginStory` starts at `StoryNextSong` with the profile's beaten songs and bests counted. `JumpTo( song )` plays another song instead and refuses one that isn't open (`SongOpen`); the gig board's song lines use it. `CanGoOn` is whether NEXT SONG applies: there is a next song and the current one is beaten. `LaunchNext` refuses otherwise. `RecordSong` returns true once, for the run that beats the set's last unbeaten song.
  - *Runs that aren't recorded* (the debug panel's no-fail, a skip ahead) never reach `RecordSong`: they beat nothing. An autoplay run is recorded and beats its song.
  - *`--unlock-all`* books every set and opens every song (`StorySongOpen`; a `OneSitting` set's first only, since it is played from the top; `BeginStory`'s `inUnlockAll` takes the session's locks off) and beats none.
- **One sitting.** A `OneSitting` set keeps nothing until it passes. It is always played from its first song (only that one is open), every song has to be beaten in the one run, and a recorded run that doesn't beat its song ends the sitting (`GigSession::SittingOver`): there is no going on and nothing is written. Its songs can't be replayed one at a time: the results' Retry and the pause menu's Restart both read START THE RUN AGAIN and begin the set again from its first song (`GigSession::RetryStartsOver`, `StartOver`; a debug session with the locks off keeps the plain retry). When the last song is beaten `Complete` sets `Passed`, marks every song beaten and writes each one's best. Playing a passed one again is one sitting again, from nothing; the pass and the bests stay.
- **Older profiles.** Three rules, each in one place:
  1. A set with `Passed` set counts every song as beaten (`Progression::StorySongBeaten`). So a set passed on its average, and a `OneSitting` set passed when it kept no songs, stay passed and fully open. Nobody is locked out of anything they had.
  2. A profile from before `Beaten` (version 1) loads with every banked song beaten, at any accuracy (`PlayerProfile.cpp`, `V1BankedCountsAsBeaten`; `Docs/Game-Architecture.md` → Player profile).
  3. A set whose songs are all beaten but whose `Passed` isn't set (five songs banked under version 1, the average under the mark) counts as passed at once (`Progression::StoryPassed`), and the next `Evaluate` sets `Passed` and gives its rewards and notices, with no other play. `Evaluate` runs as the hideout loads.

  There is no version 3 step: a version 2 profile saved before these rules could hold a song banked and not beaten, which is also what a run under the mark leaves, so it reads as exactly that.
- **The venue's state.** Each set has its own venue scene, `Assets/Venues/Story*` (`make_story.py`'s `VENUES`; a set whose folder is missing falls back to its `VenueBase` room). `GigSession::LaunchCurrent` stages the song (`StageStory` into `VenueRegistry::Story()`): the flags of every song before it from the start, its own `Flags` at its `Cue`. The venue's `VenueStory` props follow them (`Docs/Venue-Authoring.md` → VenueStory). `StoryFlags` is the same from the profile's beaten songs.
- **Debugging a set.** The F2 panel's *Story sets passed* toggles a set (on: every song beaten at 100% and the set passed; off: its record forgotten; *Apply the rules* gives its rewards). In non-Retail builds each story set on the gig board has DEBUG: PLAY SONG 1-5, which plays that song of the set whatever is locked or beaten. `--gig <set> --story-song N` does the same from the command line. Both go through `GigSession::JumpTo( song, true )`, which also takes the locks off for the rest of that session: NEXT SONG and a show's hand-off go on whatever was beaten, while what a run beats, and whether the set passes, are judged as ever. `--unlock-all` books every set and opens every song.
- **Evaluate**: a set whose songs are all beaten is marked `Passed` (Older profiles, above). A passed set unlocks `story:<id>` ("Finished: …", or "The story is told: …" for the credits set), gives its rewards and moves the hideout up to `MovesInto` if it's higher. That is on top of the tiers' own rules, so the old gigs still move the room too. A set whose requirement now holds is announced as `booking:<id>`.
- **Auditions** (`ProgressionAudition`): a `Seat`, the set it comes `After`, `Optional`, and two or three `Candidates` (name, description, leanings, pitch, and a `Body` and `Clothes` from `People.generated.h`). `PendingAudition` is the first whose set has passed and whose seat is empty and not declined. `ChooseMember` writes `PlayerProfile::BandMembers[seat]`; `DeclineAudition` leaves an optional seat empty (`declined:<id>` in `UnlockedItems`). Whoever is hired is in the hideout (below, *The band in the room*) and on stage in every show, as the player has made them over (below, *The band's looks*); a seat nobody has is cast from the song as before.
- **The gig board** lists a pending audition first (a TAKE button per candidate, KEEP THE SEAT EMPTY for an optional seat), then the story sets (the bonus only after the credits), then the side gigs. A story set's card says what beats a song ("Play a song at 60% or better to beat it and open the next") and, once one is, how many are ("2 of 5 beaten"); PASSED, LOCKED (not booked) or NEEDS N CHARTS is its state. Under a booked set's card is a line for each song (`Hideout::FillGigs`):
  - **BEATEN** with its best accuracy, ticked, and PLAY AGAIN.
  - **PLAY** for an open song not beaten yet, with "Best so far 44.0%. It takes 60%." once it has been tried (bests to one decimal, as the results screen prints them). Any open song can be picked, not only the next one (`gig_pick( card, song )` → `BeginStory`, `JumpTo`, `LaunchCurrent`).
  - **LOCKED** with why: "Beat <the song before> first."
  - **NO CHART** for a song the library hasn't got: "Not in your library yet. The set can't start without it." A set still can't start until every song is found (`BeginStory` refuses), so while one is missing no line of the set has a button, beaten ones included.
  - A `OneSitting` set has one button, on its first line: START THE RUN (START THE SHOW for a continuous one). Its card says a song under the mark ends the run.

  The hideout's goal names a pending audition, else the first open story set the library can play and its next song, else the gigs as before.
- `--gig <story set id>` starts a story set at its next song, for headless checks.
- **Proposed sets.** `make_story.py` writes the manifest's `ProposedSets` to `Story.json`'s own `ProposedSets` (`Progression::ProposedStorySets`). Nothing books, unlocks or lists them in the campaign; `FindStorySet` finds them, so `--gig <id>` plays one, and in non-Retail builds (`Hideout::DebugAllowed`) the gig board lists each as "PROPOSED: …", always booked, with the usual DEBUG: PLAY SONG buttons.
- **A song's own staging.** Besides `Flags` at its `Cue`, a song can carry `Moments` (each a `Cue` and the `Flags` landing there, and optionally a `Caption` line shown on screen; the manifest's `Moments`, `On`, `StateAfter` and `Caption`) and its own `Venue` (forced while it plays, `GigSession::ApplyVenue`; otherwise the set's). `StageStory` stages a song's moments with its cue, and counts every earlier song's moments as already happened, except `band_` flags (the live band's state: `Docs/Venue-Authoring.md` → VenueStory), which are each song's own. The cue names are `VenueShow::StoryCueTime`'s (`Docs/Venue-Authoring.md` → VenueStory).
- **Continuous sets.** A set with `Continuous` is one show (`Docs/Gameplay-Note-Highway.md` → A continuous show): each song is recorded and banked at its last note, its tail plays while the next song's stems open, and the next song takes over in the same scene (`GigSession::Advance`), at its own venue, with no countdown or results screen until the last song. A song a recorded run has failed to beat stops the show there: `GigSession::NextTrack` and `Advance` give -1, so the tail and outro play out and the results come up on that song. A song already beaten hands off however this run went, and a run that isn't recorded changes nothing, so `--show-skip` still plays a show through (as does PERFECT autoplay, which is recorded and beats each song). A show started with nobody playing and no autoplay is recorded at 0% and now stops after its first song. A song's `OutroSeconds` (the manifest's `OutroSeconds`) holds the hand-off until that long after its last note, however short the recording's tail is: the venue plays on, its moments can land in it (`last_note+7.5`) and a `VenueSound` can be what is heard (Kickstart My Heart's 16 s: the wreck burning, then the bodies on the road). A Continuous set is usually `OneSitting` too: leaving starts it over. Retry restarts the current song as an ordinary play (with a countdown, the show's running score reset).

### Lessons

`Progression::LessonOpen`: a lesson in no step is open; one in a step opens with the step. A lesson already passed stays open, and so does one marked `lesson:<id>` in the profile (kept for unlocking a lesson from a song, which isn't built). The practice page tags each row PASSED or LOCKED. The details say what passing takes, or which step opens the lesson. START is hidden for a locked lesson, and `PracticeMenuController::StartLesson` refuses one. `--practice` from the command line is not gated.

### Venues in free play

`ChooseVenue` (`Docs/Venue-Authoring.md` → How a venue is chosen) gets two inputs. `GigVenue`, the gig's venue, comes after `--venue` / `--venue-style` and before everything else. `VenueOpen` gates the player's picks: the player's `VenueId` is skipped when locked, and a locked `VenueStyle` room (or a Random pick of one) falls back to an open room, or else the first open, non-hidden scene. `ChooseForSong` fills both from `VenueRegistry::GigVenue()` and `Progression::VenueOpen`. A song's own venue and the command line are not gated, and neither is anything in a run started with `--play-track` (headless captures keep the setting's venue). With the shipped gates a new player gets the Backyard until Club Night is played.

### Gigs

The gig board lists every gig: its description, venue, length and pass mark. An open one also shows its setlist and PLAY THE GIG. `Progression::Setlist` takes the gig's `SongKeys` first, then songs ordered by how far their notes-per-second falls outside the range (0 inside it, rounded to half a note a second). Within the same distance the order comes from an FNV hash of the gig id and the song folder, so the same library always gives the same set. One copy of each title is used (a library can hold a song twice). Songs with no notes are left out.

`GigSession::Begin` sets the venue (`VenueRegistry::GigVenue()`) and `LaunchCurrent` loads the gameplay scene with the first song (`TrackRadioUtils::LaunchTrack`). Each recorded song keeps its best accuracy this gig, so a Retry can only raise it. When every song has been recorded, the set's average against `PassAccuracy` decides (a side gig only; a story set passes song by song: Story mode → Beating a song). A pass adds the gig to `CompletedGigs`, then `Evaluate` runs. The results screen shows the gig and song number (`gig`, `gig_name`, `gig_progress`), NEXT SONG while songs remain (`gig_next`), the set's verdict on the last one (`gig_result`), and BACK TO THE HIDEOUT. Escape on the results moves on the same way. In a story set NEXT SONG only moves on once the song is beaten (`GigSession::CanGoOn`); the results screen doesn't ask that yet (it offers the button whenever a song follows, and prints no verdict on a song), so after a song that wasn't beaten NEXT SONG and Escape go back to the hideout, and RETRY plays it again. Exit from the pause menu, or BACK TO THE HIDEOUT, abandons the gig (`InGameMenuController::LeaveGig`). Loading the hideout ends any gig still open.

`--gig <id> [--gig-songs N]` starts a gig as the hideout loads, for headless checks. With `--highway-autoplay` the songs count.

### The room

`MainMenuController` owns a `Hideout` and starts it on its first update, under the menu's own camera entity. `Hideout::Start` reads the tier's scene (`--hideout-room <path>` overrides it) and instances it as a prefab is: fresh GUIDs, no cores. It then walks the entities:

- `HideoutView`: where the overview camera stands. It looks along local +Z with its `FieldOfView`.
- `HideoutStation`: `Station` (Kit, PracticePad, Radio, Laptop, TrophyWall, Mixer, GigBoard, Door, Wishlist), an optional `Label`, and `ViewOffset` / `FieldOfView` for the camera once it is picked. The entity's position is what the camera looks at.
- `HideoutSpeaker`: what the room's radio plays through (on the radio's station; see The radio in the room). A room without one plays the song clean.
- `HideoutItemSlot`: `Slot`. If an item names the slot and isn't unlocked, the entity and its children are deleted. A slot no item names stays. With `WhenLocked` it's the other way round: a stand-in (tape round where the pad will go, a note saying the gold record goes here) shown only until the item comes.
- `HideoutWhen`: `Day` or `Night` by the player's clock (day is 7:00 to 19:00), `MovingIn` only on the first visit after moving into the room, `Settled` on every visit after, `Menu` only in a room without a library shelf (the room's stand-in sleeves, which the shelf's real records replace). The rest is deleted at load, as a locked slot is.
- `HideoutRecords`: where the room keeps records. With `Library` set, the song library fills it (The library's shelf).

Each frame `Hideout::Update` eases the camera toward the overview or the chosen station, with a slow sway in the overview. Picked, the camera aims a little left of the station so it sits in the part of the screen the panel leaves open. Each station's position is projected through the camera (`GetProjectionMatrix() * WorldToCamera`, one frame behind) into the `stations` list as percentages, kept clear of the screen edges, for the labels in `MainMenu.rml`. Picking a station flies the camera there. Once it has nearly arrived (at least 0.35 s, at most 1.2 s), the station acts: Kit loads the library, PracticePad the lessons, Laptop the DLC page, Mixer opens the settings panel (closing it returns to the overview), Radio shows the radio widget, TrophyWall, GigBoard and Wishlist open their panels (`hideout_panel`), and Door quits. The trophy wall's records are the counts, the player's five best songs by accuracy (full combos marked), and the milestones. The wishlist lists every item, what's still to come first (what can be worked on now, then what needs something else first, then a later room's), each with how to get it (`Progression::HowToUnlock`: "Pass Rudiments I on the practice pad (1 of 2 lessons)", "Move into the Garage: play Backyard Party"), then what's already in. Each row's SHOW ME (`wish_show`, `Hideout::ShowItem`) flies the camera to where the item is, or will be (its tape outline or note, when the room has one), for four seconds with "SOON: <name>" and how to get it on the note (`hideout_reveal`, `hideout_reveal_how`). Every slot's place is measured as the room loads (`m_slots`), the locked ones' too, before their pieces go. `--hideout-show <item id>` does it once at start, for captures. Escape leaves a station or dismisses the notice. The header shows the room, its description and the next goal (`Hideout::NextGoal`). Notices queued since the last visit show once as *While you were out* (*Welcome to the Garage* on moving in), then are cleared from the profile.

The page binds `hideout`, `hideout_focus`, `hideout_room`, `hideout_room_text`, `hideout_goal`, `hideout_panel`, `hideout_notice`, `hideout_title`, `hideout_hint`, `hideout_status` and the lists `stations`, `records` and `gigs`. `Hideout::RegisterModel` sets them all before the first update. Events: `station(i)`, `hideout_back`, `dismiss_notice`, the band panel's `roster_*` (The band's looks, below), `gig_play(i)` (a side gig; a story set from its next song), `gig_pick(i, song)` (a story set's song line). `gigs` is one flat list: a card per audition, set and gig (`song` -1), and after a booked story set's card a line per song (`song` its place in the set, `index` its card's), since the page's lists don't nest. With no room (no tier scene, or one that can't be read) `hideout` stays 0 and the old flat menu shows.

`--hideout-station N` starts at station N, its action included; `--hideout-look N` only frames it. `--hideout-eye x,y,z --hideout-target x,y,z [--hideout-fov deg]` puts the overview anywhere. `--hideout-time day|night` sets the time of day, `--hideout-clean` hides the menu for a clean still, and `--profile <file>` runs on another profile (captures shouldn't touch the player's). All are for headless captures. Stations are numbered in entity order, which the log lists at start (`[Hideout] station N: LABEL`). `--width 1600 --height 900` captures at 16:9, as most players see it.

### The basement

The first room is dressed in full (`Tools/Hideout/basement.py`): an unfinished basement of painted concrete block with open joists, pink insulation, a duct and copper pipe, a lally column, the stairs up to the kitchen (its light spilling down), a window well with a streetlight spot shining through it into the haze, and dust in the beam. Its items:
- The kit is Band's real kit with the player's drummer at it (below), and a "BAND NAME TBD" logo on the kick.
- A spray-painted bedsheet hangs behind the kit, among egg cartons stapled up as soundproofing, with Christmas lights along the wall.
- Bucket drums from before the kit, a box fan on a milk crate, a setlist taped to the floor, and a guitar leaning on the amp.
- The couch has the cat asleep on it (breathing, its tail flicking), with the boombox over it, a CRT with rabbit ears and static on a milk crate, and a space heater.
- The furnace (with its pilot light) and the water heater stand in the corner.
- The workbench has a pegboard, a desk lamp, a dying fluorescent tube, a phone book taped up as a practice pad, magazines and a can of sticks. Next to it are the mini fridge and the gig board, carrying a "BASSIST WANTED" and a "LAWNS MOWED" flyer.
- The trophy wall holds a 7th-grade certificate and a participation ribbon.
- There are posters for bands that don't exist, a rudiment chart typed from `Lessons.json`, a calendar, a clock, laundry on a line, a beanbag, pizza boxes and cans.
- The room tone is the furnace's rumble, the tube's buzz, the fan and a drip, all looping 3D `AudioSource`s.

Every item slot of `Progression.json` has a place in it too.

**Moving in.** `PlayerProfile::SeenTier` is the highest room shown so far. A room above it is being moved into: its first visit plays the way in even if the session already has, shows its `MovingIn` things (the boxes, the dolly, the road cases), titles the notice *Welcome to* the room, and sets `SeenTier`. A new profile starts at -1, so the very first visit is moving into the basement; a profile from before `SeenTier` existed counts its own room as seen.

**Day and night.** `Hideout::IsDay` reads the player's clock (`Hideout::ClockSeconds`; the debug menu or `--hideout-time` override it, keeping the real minutes on a 14:00 or 23:00 hour). In the basement the sun comes down the window well in a dusty shaft by day and the streetlight and passing cars come through it by night. The garage's door is up a metre by day on the sunny driveway, the fence and a tree, and propped at 42 cm on the streetlight by night. The rehearsal space's transom is white by day and sodium orange by night, and the studio's lounge window shows the city by day (the sun through the blinds in stripes) or lit up by night.

**Words in the room (`HideoutReadout`).** A `TextRenderer` whose `Text` comes from the player, set by `Hideout::UpdateReadouts`:
- `NowPlaying`: the radio's song on the boombox's display, scrolling (`Scroll` seconds a letter through `MaxLetters`).
- `RecentSong`: the setlist taped to the floor (`PlayerProfile::RecentSongs`, the last twelve finished, latest first; the radio's song before there are any).
- `Wishlist`: a line of GEAR I NEED, `[x]` once the `Item` is in.
- `SongsPlayed`, `FullCombos`, `GigsPlayed`, `LessonsPassed`: the tally on the trophy wall.
- `NextGoal`, `BandName` (the rehearsal space's bookings whiteboard, the studio's neon), and `Clock`.

`HideoutMotion` `Hour`, `Minute` and `Second` turn a clock's hands to the same clock (about `Axis`, the face's normal). The writing is in Permanent Marker and Gochi Hand: a `TextRenderer` takes a `Font`, and every face directly in `Assets/Fonts` is loaded into RmlUi too (`RmlUiCore::Init`), so the page can name them (`font-family: Permanent Marker`).

**The debug menu (F2).** In non-Retail builds (or with `--hideout-debug`), F2 or the corner's *Debug (F2)* opens a panel on the right (`HideoutDebug.cpp`, `#hideout-debug`):
- The room, which reloads in place (`Hideout::Reload`). *Move in again* replays a move-in, *The way in* replays the intro, *Tour the items* tours everything in the room, and *Reload* reloads.
- The time of day: the player's clock, day or night.
- Each item, in or out. Turning one on shows it off as a new item would.
- Each gig played or not, and each lesson step passed or not (`PlayerProfile::SetLessonPassed`). *Apply the rules* runs `Progression::Evaluate`, so the notices and tour come as they would after a real gig.
- The next band name, hiding the menu for a clean look at the room, and starting over as a new player.
- *Free look*: the camera by hand. Right-drag looks, WASD moves, Q/E go down and up, Shift is faster, and the wheel zooms. The menu hides meanwhile, the radio's filter follows the camera, and Escape (or the button again) eases back to the overview.

Every change saves the profile. Before the first, the player's own is copied to `Profile.debug-backup.json` beside it, and *Restore my own profile* puts it back and deletes the copy. A room reload skips `Evaluate` (it would undo a removed reward), and the room's own reload keeps the camera where it was. `--hideout-debug-open` opens the panel at start, for captures.

### The garage

The second room (`Tools/Hideout/garage.py`) is the same story a step on: the kit has moved into the parents' garage after the first gig. It has painted drywall and the roll-up door propped open a foot behind the drummer, with the streetlight coming in under it into the haze and a car's lights now and then. There are the opener's light, party lights chasing the beat and two shop lights. It also holds the bench with a vise and the real practice pad's place, the lawnmower that paid for the cymbals, a bike, the paint shelves, the couch and the cat, the boombox, the CRT on a cooler with mom's camcorder still filming, a dartboard, a soda fridge, and the house door open on the kitchen light. The bedsheet hangs off the door tracks. Like the basement, it has the boombox's display, a setlist of the recent songs, the gear list taped over the bike, a tally, tape where the gear will go, a clock and moving boxes with a dolly.

### The rehearsal space

The third room (`Tools/Hideout/rehearsal.py`) is Room 14 of a lockout complex, rented after the club booking:
- Black-painted block with wedge foam either side of the kit, moving blankets nailed up on the left (the back one gives way to foam, the room's own reward), and a drop ceiling with a few tiles missing and a water stain.
- The kit on a carpeted riser under a printed vinyl banner: the shop's "BAND NAME TBD" sample, then the band's name.
- A guitar half-stack and a bass fridge with their pilot lights, a PA on tripods, a powered mixer on a road case (the settings), a floor wedge and a vocal mic.
- Two PAR cans on T-bars throw red and blue at the drummer on the beat, and a red LED strip runs along the top of the back wall. Two clamp lights light the banner, and there is a floor lamp with a red shade.
- The steel door is open on the hallway, where a tube flickers and a vending machine glows down the end. The way in starts out there.
- The lounge has a beat couch with fairy lights over it, a road case for a coffee table (the laptop, cans, pizza) and the fridge with a chrome boombox on it.
- The whiteboard shows the week's bookings, with the band's name on Mondays and Thursdays. The gear list is magneted to it, and the landlord's rules are by the door.
- The trophies hang over the bass rig's shoulder.
- The room tone is the band next door through the wall (`BandNextDoor`: a 120 bpm beat with nothing over 250 Hz, stopping for an argument), the hallway tube and an amp humming on standby.

The stand-ins are outlines in white paint pen on the black wall.

### The studio

The last room (`Tools/Hideout/studio.py`) is the live room of a real studio:
- An oak floor and a slatted oak wall behind the kit, fabric absorbers (the foam, grown up) and skyline diffusers down the sides, and wooden clouds overhead.
- Three Edison bulbs on long cords swing over the kit. It sits on a big old rug among gobos, overheads, room mics and a kick mic, and the band's name glows on the slat wall in pink neon once that's earned.
- Through the glass on the left is the control room: the console (the mixing desk, the room's reward) with its meters on the beat, the session up on a big screen, monitors with their woofers pumping, a rack of outboard blinking and the producer's couch. The settings station's label sits at the glass.
- The vocal booth stands in the back left corner. The gig board is on its front, and RECORDING over its door pulses while the radio plays.
- On the right are the lounge under a window with blinds, the turntable that is the radio (its record spinning, its valves and VU needles moving, its display scrolling the song), the gold and platinum on the wall (a "reserved: YOUR FIRST GOLD" frame until there is one), the guitars on stands, and the Hammond with its Leslie horn spinning.
- Track lights pick out the walls. The way in pulls back from the drummer's shoulder to the door.

The labels grow up with the rooms: masking tape in the basement, duct tape in the garage, gaffer tape and paint pen in the rehearsal space, brass plates in the studio (the page's `basement`, `garage`, `rehearsal` and `studio` classes, from `hideout_tier`).

### The band's name

`PlayerProfile::BandName` is empty until the player names the band from the link under the hideout's goal (`band_name_edit`; the panel's input is `band_name_input`, saved with `band_name_save`, up to 28 characters). `HideoutBandName` marks what shows it: `Unnamed` parts (the "BAND NAME TBD" bedsheet and kick head) show while it's empty, and `Named` parts (a blank sheet and head, and `TextRenderer`s whose `Text` becomes the name in capitals, shrunk past `FitLetters` letters) show once it isn't. Parts are hidden by scale, so a rename applies at once (`Hideout::ApplyBandName`). The text is the engine's Inter, drawn three times a hair apart for a heavier stroke.

**Motion (`HideoutMotion`).** A prop moves around how the scene left it, every frame (`Hideout::UpdateMotions`). The kinds:
- `Sway` swings about `Axis` (a hanging bulb, the laundry, the metronome's arm).
- `Flicker` dips the light at random (the dying tube, the TV, the pilot light).
- `Pulse` swells and fades.
- `Spin` turns (the fan).
- `Breathe` scales (the cat).
- `Blink` (the smoke detector).
- `Bob` moves along `Axis` (the boombox's speaker cones).

Each acts on the entity's `Light`, on its own mesh's emissive (a `StandardMaterial` set through its setters), or on its transform. With `Music`, `Sway`, `Pulse` and `Bob` follow the radio instead of a clock. The clock (`Hideout::UpdateMusic`) reads the playing song's beat grid from its `NoteData.txt` (the database's `TrackData` doesn't load notes until the song is played; the file is read on a worker, `m_beatRead`, so the room keeps no beat for the first moments of a song) at `TrackRadio::GetPositionMS`. An envelope peaks on each beat, harder on a bar's first and in a loud passage; loudness comes from `TrackRadio::GetLevel` (FMOD metering of the pack's group, `AudioPack::GetLevel`). A `Pulse` with `Phase` above 0 fires on one beat in four (`Phase * 4`): the Christmas lights chase along the string. Give an animated entity an identity rotation: its base rotation comes back from its quaternion as whichever Euler angles it likes, and the motion is added to those.

**The drummer (`HideoutDrummer`).** At the marker (the throne; `Yaw` 180 faces -z, a field because the same Euler problem applies) the hideout builds a `Band` with only the drums present, through its own `VenueKit` and an empty stage group. It rebuilds it for each song the radio plays, from a copy of that song's `TrackData` with its notes loaded, and updates it with the radio's position. So the player's drummer plays along with the radio, and sits idle at the kit between songs. The drummer is the player as they've made themselves (`BandRoster::Player`, through `Band::Picks`), so `Band::CastSeed` (the marker's `Cast`) no longer decides who sits there. The kit gets better with the room: the marker's `Finish` (with `FinishMetallic` and `FinishRoughness`) relacquers the kick, snare and toms once their models have loaded (`Hideout::ApplyFinish`, through the compact models' render parts): the basement's oxblood, a blue sparkle in the garage, gloss black in the rehearsal space, natural maple in the studio. The stage sits 50 m under the floor until `Band::BodiesReady` (the rigged model has loaded), so the drummer never shows in his T-pose.

**The band in the room (`HideoutMember`).** Once a seat is filled (`PlayerProfile::BandMembers`), whoever the player hired hangs out in every room: not playing, just there. Each room has one `HideoutMember` per audition seat (bass, guitar, vocals, keys), and `Hideout::BuildMembers` builds a `Performer` at each whose seat is filled, in the member's look (`BandRoster::Find`: the candidate's `Body` and `Clothes` unless the player changed them), through its own `VenueKit` (`m_memberKit`). Taking someone at an audition builds them at once (`Hideout::RebuildMembers`). The marker's `How` is the pose: `Lounge` (sat back on a couch, feet out, hands in the lap), `Perch` (sat forward, elbows on the knees), `Stand` (weight on one leg, shifting now and then) or `Floor` (knees up, leaning back on the hands); `SeatHeight` is the hip joints' height sitting, `Yaw` which way they face (0: +z), `Phone` puts a phone in both hands with the head down to it. `Hideout::UpdateMembers` poses them each frame: breathing, a slow sway, a nod on the radio's beat (deeper the louder the song), and now and then a glance at `LookAt` (the drummer's head in every room) and back, each on their own clock. A figure stays hidden until its model has loaded, so nobody shows in a T-pose. Where they are:
- The basement: the bassist sunk into the couch, the guitarist on the floor in front of it, the singer at the foot of the stairs on their phone, the keys player on the stairs.
- The garage: the bassist and the keys player (on their phone) on the couch with the cat, the guitarist on the floor by the couch, the singer by the roll-up door on their phone.
- The rehearsal space: the bassist and the guitarist (on their phone) on the couch, the singer by the half-stack on their phone, the keys player on the riser's edge.
- The studio: the bassist and the singer (on their phone) on the lounge couch, the guitarist on the rug by the kit, the keys player on their phone on the producer's couch in the control room (seen through the glass).

The spots are in each builder's `band()`; `hideoutgen.couch_seat` turns a place on the Backyard sofa into a spot. Every station's close-up (`--hideout-look N`) was checked in every room so nobody stands in front of what it shows, and nobody stands by the camcorder (they read as its operator). Recheck the close-ups after moving a spot: the couches sit under the radio shelves and the amps are the settings stations. A test checks each room has one spot for every seat the story auditions.

**The band's looks (`BandRoster`).** A second link under the goal, *You: your look and name* (*You and the band: N members (looks and names)* once anyone is hired), opens the band panel (`roster_open`; `Hideout::FillRoster`) from the first visit. It lists the player first (the drummer, `BandRoster::kPlayerSeat`, no audition), then the hired members in seat order (singer, guitarist, bassist, keys player), marking anyone made over. The player starts as the drummer the hideout always showed (`BandRoster::PlayerAsTheyCame`: *You*, `BodyType1_Son_01` in `PolygonTown_01_A`); their look is `PlayerProfile::PlayerLook`, kept as a member's is. Picking the player frames them on the throne (`Hideout::RosterPose`), and their changes rebuild the hideout's drummer (`Hideout::BuildBand` takes the draft through `Band::Picks`) rather than a hangout figure; *As they came* reads *As you started*. Picking one (`roster_edit(i)`) flies the camera to their spot in the room, in front of them and a little above (`Hideout::PoseOfMember`: the top of the head down to the seat, the panel to their left), and shows their name (`roster_name_input`, up to 24 bytes), their body (`roster_body(±1)`: *Body 3 of 8*, the cast's rigged characters, `People::kPeople`) and their clothes (`roster_skin(±1)`: *Clothes 7 of 12*, the Town skins, `People::kSkins`). Every cast body wears every Town skin (one atlas layout); `BandRoster::BodyWears` is where a body with skins of its own would say otherwise. The room's figure wears each change as it's made (`Hideout::DressMember` rebuilds that one `Performer`, hidden until its model has loaded); that draft is the panel's only. KEEP IT (`roster_save`) writes it through `BandRoster::Keep` and saves the profile; *Never mind* (`roster_cancel`), Escape, *Done* (`roster_close`) and picking someone else put the figure back as saved. *As they came* (`roster_default`, shown once something differs) puts the draft back to the candidate's own.

What is saved for a hired member is `PlayerProfile::MemberLooks[candidate id]` (for the player, `PlayerLook`): `Name`, `Body` (a People model name), `Skin` (a skin name) and `Attachments` (ids of what they wear on top: jewellery, chains, hats; kept and written back, nothing reads them yet), each only when it differs from the candidate's, and nothing at all for a member as they came. So a member nobody touched follows the candidate if `Story.json` changes them, and a look stays with its candidate if they leave the band and come back. `BandRoster::Find` builds a member from the hired candidate and that entry; a saved body or skin the cast no longer has falls back to the candidate's, and a candidate's own that's gone to the plain body (`BodyType1_Rigged`) and the first skin. Names are trimmed, lose control characters (a tab is a space) and are cut to 24 bytes on a character's boundary; an empty one is the candidate's. Everything that builds or names a member asks `BandRoster`: `Hideout::BuildBand` (the drummer), `Hideout::BuildMembers`, `VenueShow` (on stage: `Band::Picks`, `Docs/Venue-and-Band.md` → The cast), the band panel, and the gig board's "<name> is in the band." The debug menu's *Hire / let go the band* fills every seat with its audition's first candidate, or lets everyone go (their looks stay saved). `--hideout-roster <seat>[,<body>,<skin>]` opens the panel on that member for a capture, in that body and skin (cast indices, not saved) when given.

**Arriving, pointing, unlocking.** The first time the menu opens in a session, the camera starts at `HideoutView.IntroEye` (the basement: the top of the stairs) and glides to the overview over 4.5 s (smootherstep), the labels held back until it's there; `--no-hideout-intro` and the capture flags skip it. Pointing at a label (or focusing it) fades up a soft light over its station (`station_hover`), and the overview leans a little toward the pointer. Items unlocked since the last visit (`PlayerProfile::NewItems`, filled by `Progression::Evaluate`) get a tour once the notice is dismissed: the camera visits each one for 2.6 s, lit, with "NEW: <name>" on a note (`hideout_reveal`); Escape skips it. It stands back from the item toward the doorway, as far as the item's size needs (its pieces' reach, their own half-sizes included) and at least at head height, or where the slot's `ViewOffset` says (the rugs from above, the studio's console through the glass).

**More life in the basement.** `HideoutMotion` `Pass` sweeps a light along its axis every so often (a car's headlights across the ceiling through the window well). A camcorder on a tripod by the kit is a `Camera` rendering into `Assets/Hideout/Camcorder.rendertexture` every fourth frame with no AO, volumetrics or sun shadows; the CRT's screen shows it (its Diffuse and Emissive), so the TV plays the drummer live.

**The camera's look.** The menu camera (`Assets/MainMenu.lvl`) carries a `PostProcess`:
- AgX tone mapping, bloom, SSAO, film grain, vignette, a little lens fringe, and a light share of the `Warm` LUT.
- Fog and volumetric fog (for the window's beam). Lights opt in with `VolumetricMultiplier`.
- Depth of field. `Hideout::UpdateFocus` keeps `DoFFocusDistance` on what the camera is looking at.

The overview is framed for 16:9; a narrower window widens its vertical field of view (`FitToWindow`, up to 100 degrees) so the stations at the sides stay in the picture. The labels are pushed apart where they would overlap (`Hideout::UpdateLabels`, about 19% by 7% of the screen each), and each is tilted a few degrees (`tilt`). In the basement (`hideout_tier` 0, the page's `basement` class) they are strips of masking tape, the header a piece of cardboard and the notice a sticky note.

### The radio in the room

`Hideout::ApplyRadio` calls `TrackRadio::SetSpeaker( speaker, open, pan, level )` every frame. The radio keeps those values across songs and applies them to each pack (`AudioPack::SetSpeaker`). Across the room `open` is at most 0.35, more as the camera nears the radio (from the overviews it is 0 to 0.04). Picking the radio eases it to 1 and the pan to the centre. The level goes from 0.7 to 1. The `Hideout` destructor (leaving the main menu) sets a default `RoomSpeaker` with 1, 0, 1, which takes the effect off. This is not FMOD 3D positioning: the pan is worked out from the camera and the radio, on the stems' existing 2D group.

**The radio gets better with the room.** The speaker is the room's `HideoutSpeaker` (read at load into a `RoomSpeaker`): what the radio sounds like standing at it. `LowCut` and `HighCut` are its band, `Honk` a peak in dB at `HonkAt` (the box), `Width` its stereo (0 one cone, 1 as recorded), `Drive` how hard its amp breaks up (FMOD's distortion). `RoomSpeaker::Resolve` turns that, `open`, pan and level into settings:

- The band at `open` 1 is the speaker's own. At 0 both ends move four tenths of the way (on a log scale) toward a small speaker's 300 Hz to 3 kHz, and `open` moves between the two on a log scale.
- The width is `Width` up close and its square across the room, so a boombox blurs to mono from across the room and a wide pair stays wide. The pan is a balance: the far side quieter, neither side louder than it was.
- The drive's waveshaper lifts quiet passages by 1 + k (k = 2·Drive / (1 − Drive), measured on FMOD 2.02.34); half of that comes back off the volume.

| Room | Radio | Band up close | Honk | Width | Drive | From the overview |
|------|-------|---------------|------|-------|-------|-------------------|
| Basement | The boombox, cassette deck, batteries going | 170 Hz to 5.5 kHz | +5 dB at 1.3 kHz | 0.3 | 0.18 | 211 Hz to 4.4 kHz, near mono |
| Garage | The same boombox, new batteries, off the floor | 120 Hz to 8 kHz | +3.5 dB at 1.2 kHz | 0.45 | 0.1 | 172 Hz to 5.4 kHz |
| Rehearsal space | The big chrome boombox | 70 Hz to 13 kHz | +1.5 dB at 1 kHz | 0.7 | 0.04 | 125 Hz to 7.3 kHz |
| Studio | The turntable and valve amp | the song as it is | none | 1 | 0 | 59 Hz to 9.4 kHz, full width |

`Tools/Hideout/hideoutgen.py`'s `speaker()` puts the marker on the radio's station; each room's builder sets its values. `ProgressionTests.cpp` checks that each tier's room is no worse than the one before at every distance, better at both ends up close, and that the last room's radio, up close, is the song as it is.

In `AudioPack::SetSpeaker` the effect is two DSPs at the tail of the pack's channel group: the distortion first, then a multiband EQ (A: a 24 dB high-pass, B: a 24 dB low-pass, C: the honk, a peaking filter with Q 1). Then the group's mix matrix does width and pan. The matrix is as wide as the output's speaker mode (the group mixes at it): an identity, with the stereo pair's 2×2 in its corner. Then the group's volume. Each DSP is bypassed when it does nothing, so a clean speaker up close costs nothing but the matrix. Measured offline through FMOD's WAV writer (2026-11-18): the peaking filter's gain and Q are as set, the matrix works on a stereo and a 5.1 group, and two DSPs added at the tail run in reverse order, so the last one added is first in the chain.

### The library's shelf

The song library (`TrackListMenuController`; `Docs/UI-and-Menus.md` → Song library) is a second page in the main menu's scene, over the same room. Opening it loads nothing: the two documents swap (`UIDocument::Visible`), `Hideout::SetLibraryMode` flies the camera to the room's shelf, and the page fades in; leaving it is the same move back. Whatever the room has been upgraded with is there because it is the same room. The records stand on the shelf in the order the list is in (its sort, filter, favourites and search) and the hovered song's record slides out to show its cover. They stand there in the hideout too, none of them out, the run kept full either side. `MainMenuController` owns the `Hideout` and the mode; `MenuCore` hands it the scene's `TrackListMenuController`, which it prepares (the list made, the shelf filled) as the scene comes up, so opening never builds anything.

**The flight** (`Hideout::ApplyCamera`, `m_flight`). `kFlightSeconds` (0.8), eased, on an arc that rises `kFlightRise` (0.45 m) above the higher end, over the shelf: up across the room and down onto the records, and the reverse on the way out. A straight ease went through the basement's TV aerial and low over the rehearsal space's desk. Picking a station or replaying the intro ends it. A room without a shelf leaves the camera where it is.

**Behind the library** (`Hideout::UpdateLibrary`). The menu controller gives the open page the frame, so no station acts, no `main_menu` value is written and the radio starts no song of its own. Each frame is `UpdateRoom` (the camera, the motions, the drummer, the members, the focus, the readouts) without `ApplyRadio`, so the hovered song's preview plays clean, then the shelf. The drummer sits idle as it was: a band built for every song pointed at would load its chart on the main thread each time.

**Arriving** (`Hideout::Arrive`). A scene that starts at the library (`TrackList.lvl`) builds the room but does none of the hideout's arrival: no progression `Evaluate`, no `SeenTier`, no intro, no tour, the profile's `NewItems` and `Notices` left alone, no gig ended, no lesson patterns read. The first time the player goes from there into the hideout, all of that runs; if `Evaluate` opens something, the room is built again first. The intro is skipped on that path unless the player is moving in.

**The marker** (`HideoutRecords`, on an entity whose position is the middle of the run at the bottom of the records; directions in room space):

- `Mode`: `Shelf` or `Crate` (records standing in a row) are what the library builds. `Wall`, `Tapes` and `Turntable`, with `Unit` and `Capacity`, are for the room's own displays of the collection, not built yet.
- `Library`: the library's. Of the markers the room keeps (a locked slot's go with it), the library takes the first with it set.
- `Along` (first record to last), `Out` (the way the hovered one comes out of the run: into the room for a shelf, up for a crate), `Spacing`, `Slots` (records on show, odd), `Sleeve` (across, high, thick), `SlideOut` and `Lift` (how far out of the run it comes, and rises, before it is held up; never less than clears its neighbours), `Lean`.
- The library's camera: `ViewOffset` from the entity, `FieldOfView`, and `ScreenX`, where across the picture the run and the held record sit (the middle of the gap between the list and the details, 0.585). `PoseOfShelf` stands the camera back from the run, so the room is in the picture, and turns it to put the run at `ScreenX`, low in the frame (`kRunScreenY`), for the window's shape. Its target is as far off as the held record, so the depth of field holds on the record and the room behind goes soft.

**The window** (`Hideout/HideoutRecords.cpp`). `Slots + 2` records are built once (`m_recordKit`) and never rebuilt. List position k is always on `m_sleeves[k mod (Slots + 2)]`, so a step along the list rebinds the one record leaving the far end. The run slides under a still camera, easing the hovered record into the middle; a jump of more than `Slots` (a new search, the other end of the list) is a cut. In the last place at either end a record shrinks away, as if behind a bookend. The hovered one is held up to the camera (below); its neighbours part, the room's hover light comes up over it and the depth of field holds on it. The controller passes the list on every `PopulateModel` (`SetShelf`) and the hovered song on every `SelectTrack` (`SelectRecord`).

**Held up** (`UpdateShelf`, `HoldDistance`; changed 2026-11-29, checked in headless stills of every room's shelf and crate at 16:9 and of two at 32:9, never seen in motion). The hovered record first comes straight out of the run, with no turn, until it is clear of its neighbours (`kClearBy` of the way: up out of a crate by its height, off a shelf by its width, or `SlideOut` if that is more). Only then does it turn its front to the camera and come to a point in front of it, at `ScreenX` across the picture and `kHoldScreenY` down it, near enough that the sleeve is `kHoldWide` of the picture's width or the sleeve and risen disc `kHoldHigh` of its height, whichever is further off. So it never cuts through the records beside it, and it is the same size in every room and window shape. It is held `kHoldYaw` off square. A tape is held nearer (`kHoldTapeNear`). The hold point follows the camera, so it stays in the gap through a flight.

**What each one is** (the record collection, `Progression::Collection`, worked out once per library size by the controller; the details panel's line says it too: `detail_record`):

| Format | On the shelf |
|--------|--------------|
| Vinyl | A sleeve with the album art on both faces, its spine in a colour from the title, the black disc a quarter out of its open edge, the art on the disc's label |
| Gold | The same with a gold disc and a gold sticker on the cover |
| Tape | A cassette case with the art on its J-card, a white spine to the room |
| None (not owned) | A plain kraft sleeve, its disc inside, the art on the disc's label showing in the die-cut centre |

The art is the track's album art file (only when it has an art file name, and that path is a file), loaded with `Moonlight::Texture::LoadRuntimeImage` at 256 texels, clamped (ME-423; cached by the engine per path). Until it arrives, and for a song with no art, the cover is a colour from its title (the label a paler one).

**The disc comes out** (`UpdateShelf`, `Sleeve::DiscOut`). Every record but a tape has its disc and the disc's paper label (`Sleeve::Label`, a little bigger than life at `kLabelAcross`) carries the album art, owned or not. Once the hovered record is nearly held up (`kDiscFrom`) its disc rises out of the top of the sleeve by `kDiscOut` of the sleeve's height, far enough to show the whole label; a printed sleeve's disc is tucked in from its open edge first. Up is the one way the page leaves clear: the list is on one side and the details on the other. In a plain sleeve the label seen in the hole is a piece of its own (`Sleeve::Peek`), shrunk toward the hole's edge as the disc leaves. A shelf with a board over the records needs a `SlideOut` that brings the record clear of it (the studio's cube: 0.36).

**In each room** (`records()` in `hideoutgen.py`; `record_crate()` for a locked shelf's stand-in). The old sleeves under each room's Shelf slot are `HideoutWhen` `Menu` now, so they go wherever the real records stand. A locked shelf's crate stands on open floor in front of the kit, its records facing the library's camera (`Along` -z), so the page has the kit, the drummer and the back wall behind it; it was against the side wall under the shelf's place until 2026-11-29, where the camera saw a corner and two boxes. A shelf's camera stands two metres into the room.

| Room | Shelf | Shelf item locked |
|------|-------|-------------------|
| Basement | On the wooden block under the trophy wall | A red milk crate |
| Garage | On the plank block | A red milk crate |
| Rehearsal space | On the shelving block, 15 on show | A blue milk crate |
| Studio | A walnut record cube beside the hi-fi, there whether or not the shelf item is in | (the cube) |

The markers, the crates and the cube are written after everything else in each room (`hideoutgen.later`, run by `finish` in `make_hideout.py`), so the entities before them keep their GUIDs. A test (`ProgressionTests.cpp`) checks each tier's room keeps a library shelf with its items in and with none.

### The radio's records

The menu radio plays the player's records. `TrackRadioUtils::PlayNextRandomTrack` picks from `Progression::RadioTracks( profile, tracks, favourites )`: the records on show in the profile's room (`RecordCollection::RadioKeys`: each unlocked storage unit's records, tapes and vinyl alike, in `Units`' order), then every favourite (`GameSettings::FavoriteTracks`) the room doesn't show, each song once, as library tracks (the first of a folder name; practice and calibration charts never). Better storage puts more on the radio, and a record with no room in it (`Loose`) isn't played unless it's a favourite. While that is fewer than two songs (`kMinRadioSongs`: a new player, nothing owned and nothing starred) the radio plays the whole library, as before. It still never plays the same track twice running.

### The record collection

> Verified on 2026-11-27 by unit tests, a scratch run of the model over this machine's library, and one headless autoplay run (lavapipe, a sandbox song, a scratch profile) whose result went from 72% to 95.2% and logged "Ninety pressed to vinyl" among the run's unlocks. Nobody has looked at the line on the results screen or in the hideout's notice. The library's shelf shows the collection (The library's shelf, 2026-11-28); no room's own display or panel lists it yet.

`RecordCollection` (`Game/Source/CoreGame/RecordCollection.h/.cpp`) works out which songs the player owns, on what, and which they play most. It reads nothing itself. It is given the profile's song records (`PlayerProfile::Songs()`), the library as a map from song key to title, artist and album art file (`RecordLibrary`; a song whose folder is gone isn't in it), the campaign's songs as a map from song key to beaten or not (`RecordCampaign`; a song not in it is a library song), and the rules (`RecordRules`). A song's format is derived from its record every time and never stored.

**The formats** (`RecordFormat`: `None`, `Tape`, `Vinyl`, `Gold`, each better than the one before). The marks are `Progression.json`'s `Collection.Formats`; this table has the shipped ones, and the rest of this section calls them the tape mark and the vinyl mark:

| Format | A library song | A campaign song | In the data |
|--------|----------------|-----------------|-------------|
| Tape | best accuracy 60% or more | beaten, at any accuracy | `"Tape": { "Accuracy": 60 }` |
| Vinyl | best accuracy 90% or more | beaten, and best accuracy 90% or more | `"Vinyl": { "Accuracy": 90 }` |
| Gold | a full combo | beaten, and a full combo | `"Gold": { "FullCombo": true }` |

- A rule can set `Accuracy`, `FullCombo` or both, and holds when everything it sets holds. A song is on the best format whose rule its record meets (`RecordCollection::FormatOf`). Nothing orders the marks: a vinyl mark set under the tape mark gives vinyl to a song the tape rule wouldn't take.
- Accuracies are compared rounded to one decimal, as the results screen prints them: a best a hair under the vinyl mark that reads as the mark on screen is a vinyl. A rule whose `Accuracy` rounds to 0.0 asks for none and doesn't look at the record's.
- A full combo is gold at any accuracy. Accuracy weighs each hit (Perfect 1, Great 0.75, Good 0.5; `NoteHighwayCore::SongAccuracy`), so every note hit a little late is a full combo at 50% to 75%. For a library song that is a gold pressing even under the tape mark.
- A campaign song that isn't beaten is not owned, whatever its record says.
- Only a song with a record in the profile can be owned. A beaten campaign song nobody has a record for (beaten from the debug menu, or another chart of a beaten recording: `Progression::CampaignSong` answers alike for the real chart, its stand-in and a second chart) is not in the collection, so one beaten song is one tape.
- A library song whose record has no plays is not owned (a record changed by hand).
- The best accuracy and the full combo are kept separately in the profile and can come from different plays.

**The collection** (`RecordCollection::Collect`) is every owned song the library still has, as `RecordEntry` (`Key`, `Format`, `Plays`, `ArtPath`, `Title`, `Artist`, `BestAccuracy`, `FullCombo`, `LastPlayed`, `Campaign`), in shelf order: by artist, then title, then song key, ASCII letters in either case together (anything else sorts by its bytes, so "Étoile" comes after "Zebra"). A song with no title in the library shows its key. `Count` gives how many are on tape, on vinyl and gold.

**Most played** (`RecordCollection::MostPlayed`) is by plays, then by the latest played (a record from before `LastPlayed` existed, 0, comes after those with a time), then title, then song key. Any song played at least once that the library still has is on it, owned or not: an unbeaten campaign song and a song under the tape mark are there with `Format` `None`.

**Storage** (`Collection.Storage`, `RecordStorageUnit`) is where the rooms keep records. Each unit has an `Id`, a `Name`, the format it `Stores`, a `Capacity`, the count at which it `Appears`, and the `Tier` (room index) it first belongs to; it is in that room and every later one.

| Unit | Stores | Capacity | Appears at | First room |
|------|--------|----------|------------|------------|
| `tape-stack` | Tape | 3 | 1 owned | Basement |
| `tape-shoebox` | Tape | 17 | 4 owned | Basement |
| `tape-crate` | Tape | 20 | 21 owned | Garage |
| `tape-rack` | Tape | 40 | 36 owned | Rehearsal space |
| `tape-wall` | Tape | 80 | 56 owned | Studio |
| `vinyl-lean` | Vinyl | 5 | 1 on vinyl | Basement |
| `vinyl-crate` | Vinyl | 15 | 6 on vinyl | Basement |
| `vinyl-cabinet` | Vinyl | 20 | 21 on vinyl | Garage |
| `vinyl-shelves` | Vinyl | 40 | 36 on vinyl | Rehearsal space |
| `vinyl-wall` | Vinyl | 80 | 56 on vinyl | Studio |

So the rooms hold 20, 40, 80 and 160 tapes, and as many vinyl. The story moves the hideout up after its 4th, 7th and 11th sets, with 20, 35 and 55 campaign songs beaten, and has 65 in all: what a campaign player owns by the time each room is left fits that room, whether it is all on tape, all on vinyl or between. Each later room's unit appears with the first campaign song beaten there (the 21st, 36th and 56th), so the campaign alone reaches every unit. A player with more than a room holds (library songs count too) has the rest `Loose` until the next room. `RecordCollectionTests.cpp` holds the shipped data to these numbers.

- `RecordCollection::Store( rules, counts, tier )` gives each unit's `RecordUnitState`: `Unlocked`, `Held`, `First`, `Capacity`, `Full()`. A format's records fill its unlocked units in the data's order; what no unlocked unit has room for is `Loose` (owned and in the collection, not on show in the room).
- A unit is unlocked when the hideout is at its `Tier` or above and `RecordCounts::Reached( its format )` is at least `Appears`. `Reached` counts records of the format or better (every owned song for Tape, vinyl and gold for Vinyl), so it never falls when a tape is pressed and no unit goes away.
- What a unit holds is `RecordCounts::Stored`: a Tape unit the songs still on tape (a pressed tape leaves it), a Vinyl unit every vinyl and gold pressing. A unit can `Stores` `Gold` too: it shows the gold pressings a second time (frames on a wall), and they stay with the vinyl. The shipped data has none.
- `RecordCollection::Stored( collection, format )` lists the entries a unit of that format holds, in shelf order; a unit's records are that list from `First`, `Held` of them.

**Announcing.** `RecordCollection::Changes( before, after )` compares each song's format before (a map from song key to format) with a collection after, and gives one `RecordChange` per song that is on something better, with its line: "New tape: X", "X pressed to vinyl" or "Gold pressing: X", X the title. A song has one line, for the best format it reached (from nothing straight to gold is only the gold line); a song gone or no better is no change. `NoticeLines` turns the changes into lines, or into one counting them when there are more than `kMaxNoticeLines` (6): "The collection grew: 12 new tapes, 3 pressed to vinyl, 1 gold pressing". `Announced( PlayerProfile::UnlockedItems )` reads back the best format already announced for each song from entries `tape:<song key>`, `vinyl:<song key>` and `gold:<song key>` (`Kind`), the form every other unlock is kept in.

**In the game.** `Progression` loads the rules with the rest of `Progression.json` (`CollectionRules()`), and gathers the model's inputs from the library:

- `Progression::Collection( profile, tracks )` and `MostPlayed( profile, tracks, count )` take `TrackDatabase`'s track list. A song's key is `TrackDatabase::FavoriteKey`, its title and artist the track's, and its art `m_albumArtPath` only when the track has an art file name (without one that path is the song's folder). Practice and calibration charts are not songs. Of two tracks in folders of one name, the first is the song. A track is a campaign song when `Progression::CampaignSong` says so, asked only for songs the profile has a record of.
- `Progression::Evaluate` announces the collection after everything else: each change (see Announcing) is an unlock of kind `tape`, `vinyl` or `gold` with the song's key as its id, its line as the text, queued on `PlayerProfile::Notices` too, and kept in `UnlockedItems` as `tape:<song key>` and so on. So the lines show on the results screen among the run's unlocks and in the hideout's notice, by the same path as any other unlock. More than six at once are one unlock of kind `collection`.
- `Evaluate( profile )` on the game's own, default-constructed `Progression` reads `TrackDatabase`'s library. `Evaluate( profile, tracks )` takes the library from the caller. `Evaluate( profile, nullptr )`, and `Evaluate( profile )` on a `Progression` built from JSON (the tests'), announce no records and mark nothing.
- **The first look at a profile's collection** puts `collection:started` (`Progression::kCollectionStarted`) in `UnlockedItems`. A profile with more than one song record at that moment is a returning player's: what it already owns is marked as announced and nothing is said. With one record or none it is a new player's, and a first record is announced. A returning player's first look waits until the library holds at least one of the recorded songs, so a missing or not yet downloaded library doesn't use it up and turn every song that comes back into news.
- The library's shelf (The library's shelf) and the radio (The radio's records) read the collection. The room's own displays and the trophy wall don't yet.

**The data's loader** (`RecordCollection::LoadRules( Progression.json's root )`): a missing block, key or value of the wrong type keeps its default (the table's marks, and no storage). A format's name, as a key of `Formats` or a unit's `Stores`, is read in any case. An accuracy is brought into 0 to 100, a capacity into 1 to 100000, `Appears` into 0 to 1000000 (0: there from the start, empty) and `Tier` into 0 to 64. A Vinyl or Gold rule that asks for nothing goes back to its default. A unit with no `Id`, an `Id` already used, or no known format is left out.

## How to Extend

**A story set or audition:** edit `Design/Story-Mode-Setlists.json` and run `python3 Tools/Story/make_story.py`. The shipped-story test checks the ids, rooms and items resolve, every set has five songs, and one set rolls the credits. A set's `Meter` block is its crowd meter tuning; a test checks no set is more forgiving than the one before it.

**A gig, an item, a lesson step, a milestone, a venue gate:** add it to `Progression.json`. No code. The shipped-journey test (`ProgressionTests.cpp`) checks that names resolve and that every gig opens when played straight through.

**A record format's threshold, or a storage unit:** edit `Progression.json`'s `Collection` block (How It Works → The record collection). The shipped-rules test (`RecordCollectionTests.cpp`) checks that every unit loads as written, that ids are unique and not item ids, that a new player's room has no storage, and that among the units storing one format a later one appears no later than the record that overflows the ones before it.

**A room:** write a builder like `Tools/Hideout/rehearsal.py` (a `Scene` with a `HideoutView`, the stations, a slot for every item slot name, and stand-ins, day and night, moving in and readouts as wanted; `hideoutgen.py` has the helpers), list it in `make_hideout.py`, run it, and point a tier's `Scene` at the file. A room nobody has dressed falls back to `make_hideout.py`'s greybox `build_room`. A hand-made room in Havana works too. Look at it with the debug menu (F2) or `--hideout-room <path>`.

**The library's shelf in a room:** a `records()` marker (`hideoutgen.py`) where the records stand, and a `record_crate()` stand-in if the shelf is an item; pass both to `later()` so the room's GUIDs stay put. Mark the room's own placeholder sleeves `menu_only()`. Look at it with `--scene Assets/TrackList.lvl --hideout-room <room> --library-row N`, with `--no-ui` for the room alone.

**A station kind:** add it to `HideoutStation::Kind` (and its reflect enum), name it in `KindName` / `KindHint` in `Hideout.cpp`, and act on it in `Hideout::Update`.

## Caveats & Fragility

- **Nothing has been played or heard.** Gig flow, lesson passing and the radio's filter were checked with autoplay and unit tests. Camera moves, label clicks and the sound of the radio need a person.
- **All four rooms are dressed, but tuned only on lavapipe captures.** Their GPU cost (the studio has about 600 KB of scene, many lights and volumetrics) hasn't been measured on hardware.
- **A room needs a shadow-casting ceiling.** A scene with no directional light gets the engine's sun. Through joists alone, with a subfloor that casts no shadows, it falls across the room in stripes. Every generated room's ceiling casts shadows now.
- **The drummer is rebuilt for every radio song** (`Band::Build` loads the chart's notes on the main thread), so there may be a hitch at each change of song. Measure it on hardware. Each build goes through its own `VenueKit` (`m_bandKit`), cleared first, so the last song's drummer and kit go with it (before that they piled up, one frozen copy a song).
- **The debug menu writes the real profile.** It keeps a copy first, but a change made by hand to `Profile.json` while a backup exists is lost on Restore.
- **The room tone hasn't been heard**: headless runs play silently.
- **The radio's room speakers haven't been heard.** Each room's settings were checked in the game, headless (each room's `HideoutSpeaker` reaches FMOD, the calls succeed, the studio's radio up close bypasses everything), and FMOD's effects were measured offline. Whether the basement sounds like a boombox, and the studio like a hi-fi, needs ears. The values are in the room builders.
- **Before 2026-11-18 the radio was 3 dB quieter in the hideout than meant**: `setPan( 0 )` on a stereo group is a constant-power pan, 0.707 a side. The matrix replaced it, so the hideout's radio is up to 3 dB louder than it was, and the song at the radio is at full level.
- **Gig difficulty is notes per second**, which says little about how hard a chart is.
- **The band in the room has only been seen in stills** (lavapipe, night, the overviews and a close-up of each spot). How the idle reads in motion, and what four more skinned figures cost per frame on hardware, are unmeasured. The phone is a dark box with no screen. Sitters don't clip their seats in the stills, but the poses are fitted by eye.
- **The Backyard sofa's front is its -z as imported**, so a sofa prop faces the room at yaw 90 on the right wall (it was placed at -90 in the garage, rehearsal space and studio, and 180 for the producer's couch, all facing the wall until 2026-11-27).
- **The band panel's preview is the room.** A member with no `HideoutMember` spot in the current room has no figure to dress: the panel says they're not in this room and only the stage shows them. The camera's place in front of a member is worked out, not authored, so a new spot by a wall or behind a couch can put the camera in the wall or someone else in the way; check `--hideout-roster <seat>` in every room after moving a spot. Only the Basement's four spots were captured (2026-11-28, lavapipe, night).
- **Story mode is missing pieces.** The credits aren't built. 60 of the 65 songs are stand-ins (a click and a rock beat) until they're charted.
- **Failing a song has only been run by autoplay.** The crowd meter, the fail and the results' verdict (BEATEN, NOT ENOUGH, FAILED) are wired in (`Docs/Gameplay-Note-Highway.md` → Failing a song) and were checked headless; nobody has played a campaign song against the meter, so its tuning is untried. A side gig's results still give the set's average, which is its rule.
- **The gig board grows with the campaign.** Every booked set keeps its five lines, passed ones too, so late in the story the set being played is a long scroll down. Seen only at 1600x900 in the basement's style, on stills: the lines' buttons haven't been clicked by a person or reached with a pad.
- **A set with a missing song can't be played at all**, even its beaten songs from the board (the library still plays them). With the stand-ins from `make_stub_songs.py` no shipped set is in that state; a machine without `Assets/DLC/Story/` would be.
- **Gating the venue changes free play for everyone with no profile**: a fresh profile gets the Backyard until Club Night, whatever the Venue setting says. `--unlock-all` lifts it. The Venue tab still lists every venue and doesn't mark locked ones.
- **No-fail and skipped-ahead runs don't count.** Autoplay runs do (it is a development tool), so a gig can be passed with it.
- **The library's shelf has only been seen in stills** (lavapipe, night, a scratch profile, 2026-11-28). How the slide and the run's easing feel with a mouse, and whether a fast wheel through the list keeps up, are unknown. Loading the room on every visit to the library costs its load time (61 ms basement, 99 ms studio in a Debug build) plus the drummer's build, and every way back to the hideout loads it again.
- **Each library visit reads the collection once** (`Progression::Collection` over the whole library; about 47 ms in Debug at 300 records, measured 2026-11-27). The radio's pool does it again for every song it picks.
- **The library camera is authored per room** (`ViewOffset`) and was placed by stills: in the basement a box and a hanging cable cross the edge of the shot. A changed room can put something in front of it.
- **Labels can overlap** when two stations line up from the camera. Picking either still works.
- **Lesson ↔ song links are half built** (`Docs/Practice.md` → Songs that use a lesson). The practice page lists the songs that play each lesson, and a groove played in a song opens its lesson (`Progression::SongLessons`). Showing a lesson's sticking on a song's highway isn't built.

## Related Docs

- `Docs/Game-Architecture.md` → Player profile
- `Docs/Practice.md` → Passing
- `Docs/UI-and-Menus.md` (the main menu page)
- `Docs/Venue-Authoring.md` (how a venue is chosen; the scene format the rooms share)
- `Docs/Audio.md` (`TrackRadio`, `AudioPack`)
