# Backyard Party · Last House Awake

![The band on the back porch, a beach ball above the crowd and fireworks over the roof](Previews/Party/Chorus.jpg)

[Automatic pool cutaway](Previews/Party/SwimUp.jpg) · [Poolside](Previews/Party/Pool.jpg) · [Drummer](Previews/Party/Drums.jpg) · [Cup game](Previews/Party/Pong.jpg) · [Note highway](Previews/Party/Highway.jpg)

Walk under the cassette marquee, past the sofa and towards the pool. The band has taken over the back porch. Someone is filming from the garage roof, a DJ has balanced two turntables on a door and the next game at the folding table already has an audience.

The [playable level](../../../Assets/Venues/Backyard/Backyard.lvl) has five band positions, 204 people in 13 crowd areas, 27 individually staged guests and ten silhouettes dancing behind the windows. On a big musical cue, four friends volley a ball across the crowd. The trampoline jumper, paper toss and fireworks join in. The cameras follow the serve and the return over 16 beats.

## Watch the edit

Start a track with `--venue Backyard` from the beginning to see the entrance. The default Broadcast edit uses 19 regular positions, eight entrance marks, four party cutaways and four cameras for the volley. The automatic director visits the pool, cup game, DJ and rooftop between band shots when the song leaves room. For a guest's view, use `--venue-footage mixed` in live mode to switch to 13 phone and camcorder angles.

For a fixed view, add `--venue-only --no-ui --venue-time 60 --venue-shot spot:sticks`. Other useful tags include `back-gate`, `drum-stool`, `tournament`, `sofa`, `pool-lip` and `cutaway/rail`. See [all camera positions](../../../Tools/Venues/backyard_cameras.py). The stills above come from the Linux editor on software Vulkan. The highway view uses a forced big moment.

## Work in Blender

Open [Backyard.blend](Backyard.blend) in Blender 5.3 and play the timeline in camera view. The rehearsal runs at 30 fps and 120 BPM. In the game, the chart and player performance determine the timing.

[![Blender shot sheet with four arrival frames, four chorus angles and the four party cutaways](Previews/Party/ShotSheet.jpg)](Previews/Party/ShotSheet.jpg)

The first two rows follow the timeline. The third row shows the individual `cutaway/` cameras from the Cameras collection at the indicated frames.

| Frames | Shot |
| --- | --- |
| 0 | Back gate overview |
| 1–289 | Walk past the sofa, turn towards the pool and crash zoom onto the band |
| 290–349 | First serve from the pool rail |
| 350–409 | Pass down the sideline |
| 410–469 | Return over the crowd |
| 470–529 | High wide shot of the catch |

The file contains the level meshes, packed textures, lights, cameras and keyed guest performances. The audience and band are stand-ins. Use the game to judge reactive lighting, live screens, particles and actual player animation.

[PartyProps.blend](PartyProps.blend) contains the editable fan palm, wrapped lights, cassette arch, reels and stars. Keep each collection's origin empty and use the existing palette materials on faces. After changing those models, run the exporter from the repository root.

```sh
blender -b --factory-startup Art/Venues/Backyard/PartyProps.blend --python-exit-code 1 -P Art/Venues/Backyard/export_props.py
```

## Rebuild the set

The level generator uses the exported props, [layout input](layout.json), [model sources](../../../Assets/Venues/Backyard/Models/README.md) and camera positions. Apply placement and timing changes in those sources so they survive regeneration. The Blender assembly script writes to a new file and refuses to overwrite an existing one.

```sh
python3 -B Tools/Venues/make_backyard.py
python3 -B Tools/Venues/check_venue.py Assets/Venues/Backyard
python3 -B Tools/Venues/test_backyard.py
blender -b --factory-startup --python-exit-code 1 -P Art/Venues/Backyard/build_layout.py -- /tmp/Backyard-review.blend
```

The [design studies](DESIGN.md) and [earlier in-game reels](Previews/InGame) document previous layouts. Use the v3 level and generator for current placements and budgets. The existing licences on the project's Town atlas, crowd models and other game assets also apply to the packed Blender scene.
