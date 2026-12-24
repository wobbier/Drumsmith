# One Night on the Steel Mill Tour

The campaign books `StorySteelMill` for `s10-steel-mill`. [Watch the in-game reel](Previews/SteelMillTour.mp4) or compare the [opening](Previews/wide_song1_start.png), [third act](Previews/wide_song3.png) and [finale](Previews/wide_song5_end.png). The five lamps above the stage count the acts. The sheets on the drum riser carry each act's name, colour and handwritten notes.

## The room

The [arrival](Previews/arrive.png) starts at the rolling door, travels up the aisle to the right of the sound booth and rises over the floor. The crane bridge carries the cab and ladle above the pit. A guarded roller line runs along the right wall. Opposite it, the coil store sits below a gallery with a staircase and railings.

The seven crowd areas request 1,123 people. The [view from the kit](Previews/audience.png) shows the rail, circle pit, rear floor and gallery. A full-detail test placed 110 posed figures at the barrier and 1,009 instanced spectators. Placement leaves room for the pit, the mix platform, the aisle and the two drive motors. The operators at the console are separate from the audience.

The two presses strike on alternate beats. Each stroke holds against the hot billet, lifts and drops again. The chart controls steam, cutting sparks and four apron jets. On a peak, the [ladle](Previews/pour.png) tips through its trunnions and pours sparks from its moving spout, then rights itself over eight beats. The molten surface stays level. The moon casts the room's single shadow map. The show controls 31 lights.

## Changeovers

The drummer keeps the [house kit](Previews/drummer.png). Hired musicians take their usual spots. Each of the five touring trios supplies stand-ins for any open spots on its song and appears in its own clothes in the wing.

| Song | Cue | Shot and action |
| --- | --- | --- |
| 1 | `drums_in` | Start on the first sheet and rise to the drummer. |
| 2 | `Chorus 1` or `first_chorus` | Push into the wing to find the opener's bassist wearing a towel. If the player hired Ness, [Jules](Previews/jules.png) brings the café case. If the player hired Jules, [Ness](Previews/ness.png) joins the tech with a white strap on the case. The guest leaves after this song. |
| 3 | `verse` | Track across the first two bands. The dolly and sign give way to stools and a cooler. A tape roll appears on the wedge. |
| 4 | `solo` | The third act joins the [wing](Previews/wing_song4.png). The crew chief points out a [case under the work lamp](Previews/worklight.png), still facing away. |
| 5 | `last_note` | The same case turns on its casters over 1.3 seconds. Pull back past the [DRUMS stencil and returning singers](Previews/beat.png) to include the fifth singer at the mic and all five sheets. The booking reserves 5.6 seconds before results. |

The 44 camera markers include eight arrival points and 17 story points. The other 19 cover the stage, kit, wings, crowd and machinery. The wing and case cutaways become available with their story props. The first four story moves leave room for the playable highway.

## Rebuild and check

Run these commands from the project root.

```sh
python3 -B Tools/Venues/make_story_steel_mill.py
python3 -B Tools/Venues/check_venue.py Mods/Campaign/Assets/Venues/StorySteelMill
python3 -B -m unittest discover -s Tools/Venues -p 'test_story_steel_mill.py'
```

Use `--textures` with the generator to redraw the paint with ImageMagick 7. The adjacent `story_steel_mill_*.py` modules build the models, cast, motion, camera paths and textures. After changing the campaign manifest, regenerate the story data with `python3 -B Tools/Story/make_story.py`. The venue scene and assets live in `Mods/Campaign/Assets/Venues/StorySteelMill`.

For a booked run, use `--gig s10-steel-mill --story-song 5` from the main menu. For a gameplay preview with a test chart, use `--venue StorySteelMill --story s10-steel-mill --story-song 2 --story-cue-at 14`. Use `--venue-shot spot:peak/01` to inspect the pour.

The installed charts triggered the five story moves at 6.9, 69.6, 53.5, 142.2 and 264.8 seconds respectively. The second cue looks for the capitalized `Chorus 1` prefix in `Chorus 1A`, then falls back to the generic first chorus on other charts.

The silent reel uses fixed-step, 960×540 Vulkan captures at 24 fps with a 120 BPM test chart. The shots are edited together and cue times are shortened for review. A separate autoplay check used the campaign's last-note cue with the recording ending 50 ms after that note.
