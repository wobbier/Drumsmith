# Free Bird · Descent through the nine circles

[Watch the silent motion reel](Previews/Inferno.mp4) for a selection of close views from all nine circles. Open [Inferno.blend](Inferno.blend) in Blender 5.2 to edit the low-poly models and their local actions.

Open [Descent.blend](Descent.blend) to review the shots in sequence. The file opens on Limbo’s first crowd shot. Jump to frame **1** for the break through the road and **5957** for the kick drum touching the frozen island. Use the numbered markers to review the crossings and the `in_circle_` markers for the close views.

The band is the fixed point. The rock rises behind it, then the camera travels with a ledge so the people on it hold their place in the picture. During the crossings keep the band on screen right and leave the center clear for the notes.

| 01 · Limbo | 02 · Lust | 03 · Gluttony |
| --- | --- | --- |
| ![Shades at the colonnade](Previews/Limbo.jpg) | ![Swimmers in the gale](Previews/Lust.jpg) | ![Over Cerberus’s shoulder](Previews/Gluttony.jpg) |
| **04 · Greed** | **05 · Wrath** | **06 · Heresy** |
| ![Boulders on the slope](Previews/Greed.jpg) | ![The Styx from the reeds](Previews/Wrath.jpg) | ![The suspended maidens](Previews/Heresy.jpg) |
| **07 · Violence** | **08 · Fraud** | **09 · Treachery** |
| ![The burning bank](Previews/Violence.jpg) | ![The first ditch](Previews/Fraud.jpg) | ![The ice at Caina](Previews/Treachery.jpg) |

The reel and stills are Workbench renders of the game meshes. The scene plays the good-performance crowd, props and Cerberus on the chart’s shot timings. Beat-driven actions use a steady 120 bpm for review. The game samples the chart and adds reactions to hits and misses. Four body proxies and a kick drum mark scale, pitch and landing positions. Leave room for instruments and the band’s drift. The camera includes the 16:9 highway framing. Lighting, weather, the note highway, captions, audio and the arena beyond contact come from the game. A **Director • wide reference** marker means the game can choose its own coverage there.

## Chart and camera sheet

30 fps. Frame 1 is `fell`, 5:04.04 on the project’s Free Bird chart. Each marker is the first frame on or after its cue. The middle columns give the crossing start and the first frame of each interior shot. The last columns give the height of **one repeating unit**, its clip duration and its realized speed after rounding to whole frames.

| Circle | Chart | Entry frame | Interior frames | Repeat | Frames | m/s |
| --- | ---: | ---: | --- | ---: | ---: | ---: |
| 1 Limbo | 5:04.22 | 7 | 271, 589 | 80 m | 53 | 45.28 |
| 2 Lust | 5:31.23 | 817 | 1013, 1120 | 65 m | 38 | 51.32 |
| 3 Gluttony | 5:50.46 | 1394 | 1570, 1676, 1775 | 70 m | 36 | 58.33 |
| 4 Greed | 6:09.67 | 1970 | 2235, 2637 | 70 m | 32 | 65.63 |
| 5 Wrath | 6:41.32 | 2920 | 3154, 3449 | 65 m | 27 | 72.22 |
| 6 Heresy | 7:06.54 | 3676 | 3913, 4212 | 80 m | 30 | 80.00 |
| 7 Violence | 7:32.00 | 4440 | 4702, 4989 | 90 m | 30 | 90.00 |
| 8 Fraud | 7:57.00 | 5190 | 5358, 5445 | 120 m | 37 | 97.30 |
| 9 Treachery | 8:10.00 | 5580 | 5756, 5825 | 96 m | 27 | 106.67 |

- **Entry.** The road breaks 0.18 s before the riff. Keep the dive from the preceding shot. Limbo arrives on `gtr_solo`, circles 2–8 on `gtr_solo_a` through `_g`, and Treachery 13 s into `_g`.
- **Crossings.** The outgoing and incoming walls share a five-second lift. The repeat holds its phase at `rush_0!` and resumes at `rush_100!` after 150 frames. Leave a strip of bare shaft between rims. The light and weather change over three seconds. Each caption starts two seconds in and lasts four seconds.
- **Exit.** The band starts turning upright at frame **5882** while the camera is still on Judecca. At **5899** follow the kit down. Match the lens and kick position at **5957** (8:22.56, `gtr_solo_h`). Cut the shaft and reveal the island on that frame. The nine tiers around the arena echo the nine circles.
- **Other recordings.** The campaign stand-in has no section markers. Its fraction-based cues shorten the last circle, so the exit starts 1.1 s before contact there, compared with 1.95 s on the chart. Keep the landing tied to the cue when changing music.

## Modeling and animation priorities

| Circle | What the camera must read | Preserve for animation |
| --- | --- | --- |
| Limbo | Low along the front rank, then above the colonnade. | Two rows at the lip and space behind the pillars. Separate the dancers’ heads and arms from the quieter group at the back. |
| Lust | Swimmers fighting the wind, then one turn and a little more with the outer ring. | Keep both rotating crowds independent of the rock. The outer lap takes seven seconds, the inner five. Leave the faster, scattered response to misses free to move. |
| Gluttony | Mire, then the band passing the three heads, then the dive. | Preserve a common paw origin through the cut at 1775. Give each head and ear a separate control. Turn into the dive over 0.7 s, catch the band in 1.7 s and keep the gallop independent of the chase path. Allow 6 m of upward lag on misses. |
| Greed | One team pushing, then the column above them. | Match palms and shoulders to the boulder. Separate its roll from the heave on kicks and crashes. Leave space for the team to slip back. |
| Wrath | A shoulder-level shove, then a wider look over reeds. | Keep bodies intersecting the Styx at the waist. Give the rings and ball their own buoyant motion so they can settle as the pit quiets. |
| Heresy | A face through the iron maiden’s window, then the tombs below. | Hang each chain at the gibbet. Keep the face, hands and heated shell together as it swings. Reserve the vertical space below for flames on misses. |
| Violence | Through twisting trees and harpies to the blood, then across the burning bank. | Preserve the depth order from wall to lip. Pivot the branches clear of the birds’ escape path. Allow both standing and fallen skeletons on the sand. |
| Fraud | The whip in ditch 1, then the hook over pitch in ditch 5. | Keep ten ditches 12 m apart. Their nominal heights run from 114 m to 6 m. Separate whip and hook controls from crowd movement so demons can keep time when the crowd stops. |
| Treachery | Chained giants above the well, then Caina down to Judecca. | Shelves at 62, 44, 26 and 8 m progressively bury chest, shoulders, chin and face. Preserve the oversized final faces and hands. Give the horns and clawing poses the same wrist origin. |

In `Inferno.blend`, Cerberus watches on frames **0–99**, launches on **99–120** and gallops on **120–144**. Frame 99 is shared across the cut at frame **1775** of the descent. Only the final stride repeats. Keep its first and last poses identical, including the ears, jaws and tail. Both shots use the same meshes at 1.27 scale. His seated paws are 14.4 m from the axis. The running body travels at a radius of 7.4 m, inside the ledges.

## Working in the scene

- One Blender unit is one metre. Game coordinates `(x, y, z)` become Blender `(x, z, y)`. The shaft runs vertically through Blender **X 0, Y 3**. The audience is on the negative Y side.
- Keep the wall outside a radius of **16.2 m**. Some riding cameras reach 15.6 m. The house cameras use the arc from −128° to −34° measured from +X toward +Y. Keep that path bare. The other 266° carry the dressed ledge, dropping 14 m. Odd and even circles wind opposite ways.
- Work on one repeat in local space. Match the upper and lower boundaries at the repeat height, then check both sides of the loop in camera view. The generator stacks the copies and the parent supplies translation. Keep the lift, streaming motion, beat offsets and local character actions on separate controls.
- Imported objects retain `venue_guid` and, where applicable, `venue_model`, `venue_clip`, `venue_cue`, `VenueBeat` and `VenueMood` under Custom Properties. Repeated pieces may share mesh data. Duplicate the mesh data first for a unique hero piece.
- Edit the source pieces in `Inferno.blend`. Each action lives under an empty with a `duration` in frames. The exporter samples child transforms in local space. Keep the part names unique within each action. The generator uses `steel`, `marble_shade` and `brass` as the replaceable cloth, skin and trim colours on shades.
- The heave, skeleton dance and weapon actions use `VenueBeat.SyncSequence`. Set the length in beats with `Every` and delay individual performers with `Phase`. Put an impact on frame zero and animate the wind-up at the end of the loop. Keep reactive motion on a parent so it can move a whole rig without disturbing its keyed pose.

## Rebuild and checks

The [circle generator](../../../Tools/Venues/story_afterlife_circles.py) owns the shot times and [lower circles](../../../Tools/Venues/story_afterlife_lower_circles.py) owns the last four environments. After changing a period, speed, cue or framing, regenerate the manifest, venue and campaign. The full afterlife generator also rebuilds Highway and Heaven. Check the campaign diff before keeping a full rebuild. The design manifest predates the shipped Free Bird intro and Contact edits. This pass takes only the generated range from `circle_1` through `landed` in Free Bird.

To update the game after editing the models or actions, run these commands from the project root. The first exports the mesh and animation data to `Inferno.json`. The second rebuilds StoryHell, including the arena.

```sh
blender -b Art/Venues/StoryHell/Inferno.blend --python-exit-code 1 -P Art/Venues/StoryHell/export_inferno.py
PYTHONPATH=Tools/Venues python3 -B -c 'import make_story_afterlife as venue; venue.hell()'
```

Check the current campaign and bake a fresh reference to an unused path.

```sh
python3 -B Tools/Venues/test_story_afterlife.py
python3 -B Tools/Venues/check_venue.py Mods/Campaign/Assets/Venues/StoryHell
blender -b --factory-startup --python-exit-code 1 -P Art/Venues/StoryHell/build_layout.py -- /tmp/Descent.blend --previews
```

The remaining playback check is a full run with music and live drum input. Watch the crowd changes on misses, the band’s line past the three heads and the snow contact under the highway.
