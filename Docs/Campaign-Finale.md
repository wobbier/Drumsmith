# Tonight, Tonight

**Contact ends with the picture collapsing to black. Tonight, Tonight pulls back from that same black to reveal the TV by the basement couch.** The camera pans left to the kit. The person on the stool is wearing the look the player chose. We meet the others as the rooms get bigger. By the time the band sees its name in the rafters we have seen each of their faces. Give the last few seconds to the band together.

## Where to make changes

| Change | Source |
| --- | --- |
| Order, unlocks, opening venue and story flags | [Campaign manifest](../Design/Story-Mode-Setlists.json), then `python3 Tools/Story/make_story.py`. It writes `Mods/Campaign/Assets/Progression/Story.json`. |
| Cuts, on-screen wording, names in the thanks | [StoryFinale.json](../Mods/Campaign/Assets/Progression/StoryFinale.json). Hand edited. The campaign generator leaves it alone. |
| Scenery, lighting, marker placement, props, story camera moves | The **original** venue identified by the song's `Venue` or the booking's home venue. Follow its `venue.json` to its scene and check [Venue authoring](Venue-Authoring.md) before regenerating anything. |
| Timing, fallback rules, card fades | [CampaignFinale.cpp](../Game/Source/Venue/CampaignFinale.cpp) |
| Live cuts, cast, staging and teardown | [VenueShow.cpp](../Game/Source/Venue/VenueShow.cpp), [VenueScene.cpp](../Game/Source/Venue/VenueScene.cpp), [Crowd.cpp](../Game/Source/Venue/Crowd.cpp) |
| Composition, lens and grade | [FinaleCamera.h](../Game/Source/Venue/FinaleCamera.h) and [Director.cpp](../Game/Source/Venue/Director.cpp) |
| The band's handheld takes | [Lost footage design and shot list](../Design/Lost-Footage.md), [FinaleTape.h](../Game/Source/Venue/FinaleTape.h) and [FinaleTapeMotion.h](../Game/Source/Venue/FinaleTapeMotion.h) |
| Offstage sets, poses and photo exposures | [FinaleAlbum.cpp](../Game/Source/Venue/FinaleAlbum.cpp) and [the seven render targets](../Assets/Textures/Finale) |
| Photo captions, autographs, reveal and sign-off | [FinaleCredits.h](../Game/Source/UI/FinaleCredits.h) |
| Title placement, type and colour | [InGameMenu.rml](../Assets/UI/InGameMenu.rml) and [InGameMenu.rcss](../Assets/UI/InGameMenu.rcss). Look for `#finale`. [NoteHighwayCore.cpp](../Game/Source/Cores/NoteHighwayCore.cpp) sends the directed shot to the HUD. |

### Personal credits

The byline comes from `Credits.creator.Name`. The special thanks card uses `Role` above the names and `Also` below the names. Both are optional. Separate names with `\n` in the `Name` string to give each person a line.

For another card, add a key such as `tour` with a short `Label` and `Name`, then add `"Credit": "tour"` to a shot that has no other title. Repeat a credit key on consecutive shots in the same room and on the same side to hold the title steady across the cut. Each named member and the band have at least eight seconds in the reference edit. The byline spans the first three angles from song zero to 9.10 s. Special thanks spans five stadium angles over about 9.6 seconds. Names use text bindings. Keep a test save with long and accented names.

Cast names come from `BandRoster::Find` and the same save as the stage performers. The drummer defaults to “You”. A skipped keys audition leaves the beam shot at the drive-in, with no invented player credit. If the band has no name, the group credit reads “The band”. A missing player marker suppresses the corresponding name in a live venue. The booked film turns the venue on for this song, even with Venue Off. The saved preference is unchanged.

## The cut

The edit has 85 timed entries across 22 rooms, including all 17 campaign venues, four hideouts and one side gig. The following times are approximate seconds from the start of the 257.904 s development chart. The downbeats and section changes are landmarks for editing. A different recording duration scales the cut times, delays and flag cues from song zero onward. A different arrangement needs another timing pass.

| Start | Room | What to preserve when dressing the room |
| ---: | --- | --- |
| −12.00 | Basement | Pull back from the dark TV. Cut to the earbuds at −6.50 s, the buckets at −4.50 s and the camcorder at −2.20 s. Hold “Take one” across the last two angles. At zero light the tally and introduce the byline without moving the camera. Hold it through the couch and shoulder shots. Name the drummer at 9.10 s. |
| 17.14 | Basement hideout | Look past the kit from the collection menu angle. Keep the drummer on the left and the empty sofa on the right. |
| 21.08 | Subway | Family on the platform, then the first dollar in the case. The coin returns at the stadium. |
| 35.42 | Coffee shop | Come in over the hats. The laptop goes down. Somebody takes the spare chair. |
| 48.31 | Dive bar | The mirror makes the size of this audience clear. Reveal the bassist in the first verse. |
| 58.91 | Garage hideout | Catch the bassist drumming on their knees. The garage overview covers an empty seat. |
| 63.07 | Legion | Start in the nave. Cut outside to the tower in the rain, then trigger the committal at 66.35 s to lower the casket under the umbrellas. Return to Dad’s portrait and the family dance. |
| 74.56 | Roller rink | Ride just ahead of the learner between the two silver jackets. Introduce the guitarist, then watch the circle open. |
| 87.48 | Radio station | The phones light up, then the rent is covered. Make the change legible past the left rail. |
| 93.86 | Rehearsal hideout | The singer turns the camera on the couch. Keep the band menu angle as cover. |
| 98.64 | Backyard Party | Look up from the pool at the singer. Cut to the bassist toasting the lens at 101.54 s. Lose the drummer off the top of the trampoline at 104.44 s, then catch the landing. |
| 106.74 | Food court | Full lineup, then the signed kick head. Move in beside the guitarist at 114.85 s. |
| 118.06 | Savior | Two umbrellas. At 121.27 s follow the drummer to the doors and the bassist’s pointing hand out to the couple. Cut back to daybreak at 127.68 s. |
| 130.89 | Drive-in | The horizon opens up. Keys, if hired. Find the quilt, then the enormous shadows. Cut over the drummer's shoulder at 146.74 s. |
| 148.34 | Steel mill | Cut on the downbeats across the rolling line, floor tom, case, guitar at the rail and pit. |
| 155.36 | Highway | Credit the singer from the phone held on the hood in Kickstart. The original cab move covers this portrait. Look back from the drums at the pursuit, catch the cop nodding, then take the jump. |
| 174.00 | Hell | Arrive in the thawed arena as the crowd turns to the throne. |
| 180.36 | Heaven | The choir turns to the drummer. The wings begin to part. |
| 188.46 | Gardens | Hit the goal lamp. Follow the wave up to the banner. Use the save's band name here. |
| 201.26 | Studio hideout | Hold the last room the band moved into after the Gardens. |
| 206.07 | Stadium | Leave the first five shots clear. Hold special thanks across the next five angles, then slow down for the last dedication. |
| 231.85 | Event Horizon | Return to the lamp. Look across the stage to the bassist, bring up the fifth ring. Start pulling back before the last crash. Hold the photos still as the thank-you fades in. |

The opening uses the closer's own `campaign_finale` cue in the basement. [The basement generator](../Tools/Venues/make_story_basement.py) keeps the CRT by the couch for this visit. Its picture, power light and blue spill stay off until `tape_rolling`. Contact's `tv_off` stays behind in the hall so the picture can open back up on the basement.

`LeadIn` starts the film twelve seconds before the recording, both after Contact and on a direct start. The opening room plays `CreditsIntro.wav` on the SFX bus. The TV hiss recedes into the amp and furnace hum. The last 2.3 seconds fade beneath the start of the recording. Keep its original silence intact. Regenerate the sound with `credits_intro()` in [story_basement_textures.py](../Tools/Venues/story_basement_textures.py). The booked credits omit the title, count-in, highway and performance HUD.

### Singing in the close-ups

The 257.904 s local chart uses `song.ogg` for the remaining instruments alongside `bass.ogg`, `drums.ogg` and `vocals.ogg`. Keep the full mix in `Sources/`. A `guitar.ogg` in the song folder would play over all four stems. The FLACs in `Sources/` preserve the original WAVs, including their headers, for decoding with `flac -d --keep-foreign-metadata`.

Edit the real song's `NoteData.txt` under `Assets/DLC`. Its `Venue` holds `Lyrics` for the syllables, `VocalPhrases` for the lines, `VocalNotes` for the lead's attacks and releases and `Singalong` for the guitar and bass responses. Times start at recording zero. Keep the hand-timed chart when importing again. A forced MIDI conversion or rerunning the Python chart converter replaces those edits.

The stage singer, rehearsal selfie, pool take and singer on the hood sample [Band::Singing](../Game/Source/Venue/Band.cpp) on the song clock. Check the hood at 156.3 s, the closed mouth at 158 s and the next entrance at 159.1 s. The cover angle should follow the same timing. Charts without vocal cues keep the original expressions.

## How the edit is read

- `Stops` follows the order of `Story.json`'s `Sets`. Each `Set` is a booking ID. For a multi-room show, repeat that ID once per change of venue. Use the one-based `Song` that starts each visit to resolve its venue override. The two songs in Heaven share one stop. The credits song itself returns to the first room and needs no extra stop. The registry and VFS locate each live scene. There is no finale level, baked screenshot, camera transform list or copied model directory. Rebuilding a venue updates the next play. Restart the song to reread the edit.
- A `Gig` stop borrows a side gig’s registered venue. The edit uses `"Gig": "backyard-party"` after rehearsal. This takes no booking, win or unlock and leaves the campaign order intact. The yard's set dressing comes from the existing venue. [FinaleParty.h](../Game/Source/Venue/FinaleParty.h) stages the saved performers away from the kit for this visit.
- A `Hideout` stop names a tier in [Progression.json](../Assets/Progression/Progression.json). Visit the first tier after the basement and each new tier after the set that opens it. The same staging slot reads the tier's scene. `hideout/overview` uses its `HideoutView`. A tag such as `hideout/band` uses the corresponding `HideoutZone`. The basement predates the band. Its transient copy uses the unnamed bedsheet, leaves the earned decorations out and seats only the drummer. In the later rooms the drummer plays with earned items on display and the other hires at their hangout markers. Menu controllers, interactive surfaces and room audio stay off. The visit leaves the player's current tier alone.
- Start at `-LeadIn` or zero. Negative times are real seconds in the first room. Only the opening shot can land a flag before zero. A legacy edit starting at zero runs its opening move over the whole lead-in. Nonnegative marks are absolute seconds in the reference recording and scale to the local recording. A shot ends at the next `At` or at `Duration`. Seeking selects the current shot directly. The visual song clock drives movement and opacity.
- `Through` counts completed songs in that room whose ordinary `Flags` form the starting state. The default includes the whole booking for a home venue. A stop with `Song` starts fresh. Set `Through` to zero for the initial room state. Use `Flags` to prepare specific details such as the thawed arena or the choir. The umbrellas in Savior disappear when the later drinks arrive, so we use zero there. The finale ignores the booking's extra `Moments`. Playing all of Contact's destruction beats again would destroy the restored hall.
- `Land` takes a flag out of that starting state and cues it at the shot's own time. The original room's visibility groups, lights, sequences and figures handle the change. A `Tag` selects a live camera spot. For a close-up, set `Focus` to the distance in metres along the marker’s forward axis (0.3 to 200). The director keeps the subject in focus when it pans to clear the lanes. The `finale/` prefix reserves these angles for the montage. A `Land` with no tag takes the existing `story/<flag>` path including its waypoints and focus pulls. A stationary path can hold its final composition until the next cut. Check for movement ending too early after retiming. Existing chart Story cues can override flag times as in the main show.
- On the Highway, `cop_radio` retires the driving pose before `cop_nods` replaces the radio pose. `pedal_jammed` puts the singer on the hood and clears the driver's seat. Keep the `ramp_ahead` cue six seconds before `big_air` in the reference cut so the ramp meets the truck.
- `Seat` frames a named player. Pair it with `Land` and omit `Tag` to use the authored story move while crediting the member, as on `hood_surf`. If provided, `Tag` on that shot serves as a fallback for an unfilled seat. `Silent` leaves the name off a reprise. `Right` puts the subject and its card to the right of the highway. `Band` uses the current band name. `Wide` takes the final group move toward the room's wide camera. `End` centres the sign-off and keeps it visible through the last frame. `Delay` holds back the text without delaying the camera.
- Keep the names in the outer thirds. Check legibility over the full-screen picture first. Use the highway comparison capture when considering a shot for a playable song.
- Anchor the names above the lower corners. A soft shadow behind the type fades into the picture. Long names use smaller type and wrap upward. Check both the lamp flare on the truck and the white phone lights in the stands.
- Static spots hold the lens still. A `finale/ride/` tag follows the marker’s live position and forward axis. Put it under the moving pivot, as on the learner’s lap, and make sure that pivot is active at the cut. Reduce Motion selects a steady wide angle for these tags. Story paths keep their original camera moves. In the montage, cue changes switch props and the crowd directly between hidden and full size. The original gigs keep their entrance animations.
- Eight untitled shots pair a `Tape` with a fallback `Tag`. The ninth, `hood-selfie`, keeps the singer’s `Seat`, `Label` and `Land` instead. `--finale-no-tape` or `Accessibility.ReduceMotion` uses all nine cover angles and ordinary poses. Leave both off for the scripted camera pass. See the [shot list and authoring guide](../Design/Lost-Footage.md) for timing and capture offsets.

## The photo album

The show builds the saved cast once on a small set outside the live cameras' range. One offscreen camera takes the lakeside hug, summit, diner, campfire, van, rooftop hug and sunset group portrait in turn. Every pose uses the current roster, outfits and accessories. A small band gets smaller groups. The camera waits for the performers to load and for three renders per picture. Change the target and scenery in the same update so clearing the set cannot erase a finished print.

After the last exposure the set, cast and camera go away. Six 512 × 384 prints and one 960 × 720 portrait stay in memory for the edit. No files go into the save. A missing target or unavailable camera leaves the dedication over the wide shot. A retry takes fresh pictures.

The centre print carries one signature per person in the saved lineup. The album keeps the names in camera order after the cast leaves. The UI moves the signatures with the print and places a paw under each performer wearing the fox body. [InGameMenu.rcss](../Assets/UI/InGameMenu.rcss) assigns a handwriting style and ink colour to each position. The five faces and their individual OFL licences are in [Assets/Fonts](../Assets/Fonts).

The last wide begins at 245.91 s. During play and in captures, hold on the band for 1.5 seconds after the final note or sustain so the crash can ring out. Give the prints at least 1.45 seconds to settle, then fade in “thanks for playing! <3” and hold through the end. The closer's `OutroSeconds` reserves 7.25 seconds after the last note even on a short recording. Seeking and pausing use the same song clock as the credits.

### Completion and return

[CreditsPlayback.h](../Game/Source/CoreGame/CreditsPlayback.h) waits for the edit, the recording and the chart outro to finish. Playback then freezes on the signed photo page. The unpaused two-second delay starts here. Continue appears under the thank-you and stays until selected. It ends the gig and returns straight to the hideout. If the album could not develop, the same action is available over the dedication.

[GigSession::FinishCredits](../Game/Source/CoreGame/GigSession.cpp) requires the four earlier songs beaten in this Event Horizon sitting and an uninterrupted watch through the final card. Pause and resume are fine. Seeking, entering through a debug jump, abandoning the film or a failed sitting cannot earn the first clear. The game saves the pass and unlocks the playable **Tonight, Tonight** at the end of playback, before Continue. The film has no score, misses, best, song payout or results screen. The first pass pays the usual set reward once. A replay preserves prior scores. Free play uses the normal chart.

## Lifetime of a room

1. The stadium unlocks Event Horizon. Its four performances and closing film run continuously in one sitting. The fourth ring charges at the end of Lateralus. Contact occupies slot four and owns the fall and the TV shutdown. `NotesUntil` gives it its full recorded tail even in a continuous show. `ResetStage` on song five prevents prior flags from following the player home. The normal hand-off clears the old highway wreck and loads the new song.
2. Only the staged `campaign_finale` flag opts a song into the edit. A library performance by title alone stays a normal show. Explicit venue and editor overrides and F7 remain useful for inspection. The opening venue loads normally. The film uses the same gameplay scene and song clock with input judgement suspended. The show owns a local story stage per stop. It never advances the gig to play a memory. A pass still depends on the actual gig verdict.
3. The next venue gets one staging slot. `VenueSceneStream` reads, migrates and strips the scene on the background lane. For a finale visit it also removes entire `Cull` groups that cannot become visible under the starting flags and scheduled cues. It keeps groups whose visibility depends on a live `finale/tape/` camera, including both sides of the Savior doors. Asset remapping and entity operations stay on the world thread. The engine's [incremental instance builder](../Engine/Source/World/InstanceBuilder.h) uses the same passes as synchronous deserialization with fresh GUIDs. It preserves forward references and withholds the entities from simulation until release. The venue loader strips foreign cores, scripts, cameras, listeners and UI as on ordinary venue loads.
4. The incoming room stays under an inactive root. Collect the markers there with the incoming flag set, cast the saved band and build one story performer per frame, or up to two on slow frames. The first frame uses the active state of each marker and its ancestors while the engine catches up with the newly active room. No additional active Director or highway camera is needed. At the cut, move the prepared scene to the show and bind cameras, stage dressing, story groups and lighting. The incoming camera inherits the last viewport size immediately so the first frame keeps its resolution and aspect ratio. Do not replay the venue's loading ambience or story sound cues.
5. The generated audience has its own floor and kit. Only its mesh and transform trees can enter the renderer in advance. The floor waits below the deepest camera range. This keeps the tens of thousands of parts in the largest crowds from joining the renderer on the same frame. Reserve the full front-row footprint before distributing distant figures. Build up to eight posed spectators or 48 distant ones per slice, with at most three slices per update. On the cut, put the floor at the venue origin. Move the outgoing floor out of sight, leave it active, and recycle up to 256 entities per update in reverse construction order. Marking the floor itself for deletion would also queue all of its children in one update. Keep the kit's models until after the last sync. A full show exit clears the queue immediately.
6. A seek cancels obsolete work. If a venue is missing or late, keep filming the current room. Suppress context-specific titles until the correct room is ready. Creator credits and sign-off can survive a missing venue. Skip a failed request for the rest of that play. A broken edit falls back to the song's normal venue. Replacing the show clears pending work as well as the live room.
7. The scene budget is soft. The builder checks the time every eight operations. Allow one 1.5 ms slice per 60th of a second on the song clock, with a minimum of one and a maximum of six per frame. Asset remapping, a single expensive component, actor creation, near rows, first material use, hierarchy activation, GPU uploads and teardown can still cause spikes. The hand-off log times the game-side swap only. Use a frame capture across each transition before signing off on a target device.

### Performance baseline for the next art pass

Before the Highway booking was added, two accelerated Vulkan editor runs landed all 13 room changes and 49 camera cues within one 0.1 s visual step. The full frame at the final room change still took **267–277 ms** even though the game-side swap took 8–9 ms. The 95th percentile across the edit was about 46 ms. These figures include editor costs and are specific to the development laptop. This is still visible as a hitch. Check the full frame on a normal song clock in a packaged build before locking the cut.

Record `--frame-log PATH.csv` alongside `--highway-log`. Compare frame time, GPU time and the log line for each venue going live. Check the frames during the preceding song section too. Loading the hall can already cause a spike during the stadium. Start by profiling deferred model expansion, shader setup, hierarchy activation and destruction separately. Keep the smallest room and the Gardens as controls. In the initial pass, admitting every spectator at once took the Gardens cut to 194 ms. Spreading admission across frames reduced that to 49–96 ms in the same test. Keep the front row, lights and flags in frame when comparing changes.

## What to revisit with the final art

- The portrait angle is relative to the performer's facing direction. Both string players have mic stands. Keep the mic capsule outside the face throughout the arc. Check that the singer on the hood stays clear of the cab pillar throughout the arc. At the drive-in the front of the crowd is ambiguous because people sit on both sides of the stage. The portrait respects real obstacles but ignores the inferred barricade.
- Keep the first part of the kick-head shot free of lettering so the signatures can be seen. Check the scoreboard and banner at the Gardens. In the gig and the credits, both signs use `HideoutBandName` and fit the saved name to the lettering area. A new band with no name sees “SOLD OUT” on the board and “Live” on the cloth.
- The last move uses the first available wide marker in the hall. View it with and without the highway. The sign-off appears over the still collage after the final crash. Keep faces clear of the lettering.
- Check a qualified watch, a seek and a replay on an older save. Compare the library lock, scores and funds at the album and again after returning home.
- Keep the original venues responsible for their own model and texture references. Cold development imports and material initialization can still take longer than one frame. Check per-frame times with production assets after any major rebuild. The active audience floor also carries a rendering cost while outside the view.

## Review routine

Run from the project root.

```sh
python3 -B Tools/Story/validate_finale.py
python3 -B -m unittest discover -s Tools/Story -p 'test_finale.py'
python3 -B -m unittest discover -s Tools/Venues -p 'test_*.py'
```

The validator checks the booking and tier order, the hideout views, and each venue’s camera, seat and story markers. A draft JSON path can follow the command. A renamed marker should fail this check. Preserve a useful tag in the source scene or choose a new angle in the edit. A marker can resolve and still be behind a wall.

[CampaignFinale.edscript](../Assets/Scenes/Tests/CampaignFinale.edscript) runs an accelerated, silent camera and UI pass in Havana. Use the command in its header with the local chart index and a scratch touring profile. Include bass, guitar and vocals. Keys are optional. Keep the 0.1 s frame step for the title checks and a warm asset cache. The script waits for the real room activations and checks the role labels, banner, creator and delayed sign-off. Tune those checks when changing the edit. A capture offset advances the visual clock separately. It cannot verify the recorded mix, normal playback frame pacing or the previous song's hand-off.

[EventHorizonHandoff.edscript](../Assets/Scenes/Tests/EventHorizonHandoff.edscript) starts in the hideout and follows the continuous gig. Its `--show-skip 5` jumps over the middle of each song. Let it run through Contact's entire fall and the return to the basement. The automatic seek on song five also exercises cancelling the hideout preload and staging the hall. The wait limits count rendered frames, so leave plenty for the long tail even on a fast machine. This check uses debug jumps and cannot award a campaign pass. Use a full playthrough to check the pass rule.

For a gameplay build, append these options to the executable. Use a disposable profile for scoring runs.

```sh
--gig s13-event-horizon --story-song 5 --profile .tmp/FinaleReview.json --highway-log
--gig s13-event-horizon --story-song 4 --profile .tmp/FinaleReview.json --highway-autoplay --highway-log
```

To go directly to a composition in a development library, use the local index of the closer with `--scene Assets/Example.lvl --play-track INDEX --story s13-event-horizon --story-song 5 --venue-only --venue-capture-from 53 --venue-capture-highway --no-audio`. Remove `--venue-capture-highway` to watch the unobstructed shot. Keep `--venue` and `--venue-style` off when testing the edit.

For the full reel, use `--venue-capture-from 0`. The first frame includes the start of the lead-in. Positive offsets still select a time in the recording. With `--no-audio` these finale captures follow the preview clock, with no playback, scoring or results screen. The preview stays up until stopped. At `--frame-time 0.033333333` the recording starts at frame 360, counting from zero (288 at 24 fps). Include the intro SFX separately when muxing a silent capture.

For playback checks, omit `--venue-capture-from`. F8 toggles a clock and seek bar at the top of the picture, including the negative time before the song. Scrub back across zero to check the TV sound and the tally lamp. A seek disqualifies the watch for campaign completion. The panel disappears when the signed album holds for Continue.

For a standalone check of **Contact**, use its own index and `--scene Assets/Example.lvl --play-track INDEX --story s13-event-horizon --story-song 4 --venue StoryEventHorizon --seek 354 --no-audio --highway-log`. A normal song preview stages the story flags but still uses the selected room. The explicit venue gives this preview the hall's cameras. Expect the multiverse shot at about 355.8 s, then the picture collapsing at 373.4 s. A gig chooses the room automatically.

- Check both sides of the Contact hand-off. The TV picture should open onto the basement without bringing the meter or lanes back. Check that the lanes reappear when playing the unlocked song from the library. Check the cut in a complete passing run as well as from the debug jump.
- Check an empty keys seat, all four hires plus the player, custom looks, long names, missing spot, missing venue, pause in a fade, retry, quit during a preload and a seek across several rooms. Check that production credits stay legible even when scenery is delayed.
- Look for a neutral pose on the first frame, light leakage from the next room, a camera inside a speaker, highlights clipping the name, and missing faces in the balcony. Let the stadium and Gardens run at full crowd density. Capture frame times before, on and after the cut with F9. Inspect both the warm and cold asset cache.
- Revisit colour and exposure once all venue art is final. Keep the first tape, the commuter's coin, the bucket and the stand lamp visible. Those four details give the beginning and ending something in common even with every title turned off.
