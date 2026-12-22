# Bellwoods · The Last Train Busking Pitch

[Campaign venue](../../../Mods/Campaign/Assets/Venues/StorySubway) · [Blender rehearsal](Bellwoods.blend) · [Train model](Train.blend) · [Shot sheet](Previews/Bellwoods/ShotSheet.jpg)

![Harbour pulls out past the busker, exposing the second train](Previews/Bellwoods/Departure.jpg)

The drummer plays alone at Pitch 4. The fluorescent tubes stay on as the station empties. Warm windows sweep off to the right, then the last blue car clears the skyline mosaic. By the time the board reads SERVICE ENDED, the little audience is still there.

## In the game

| Down from Bellwoods Avenue | At the foot of the stairs |
|---|---|
| ![Looking down the handrail into the station](Previews/Bellwoods/Stairs.jpg) | ![The busker comes into view on the platform](Previews/Bellwoods/Pitch.jpg) |
| **Before the first departure** | **After the last train** |
| ![The clock shows 23:52 above the pitch](Previews/Bellwoods/Platform.jpg) | ![Bellwoods at 00:31 with the full mural exposed](Previews/Bellwoods/ServiceEnded.jpg) |
| **The Night Owl counter** | **The first listener** |
| ![The vendor serves one last coffee](Previews/Bellwoods/NightOwl.jpg) | ![A commuter with a steel mug stops by the pillar](Previews/Bellwoods/Commuter.jpg) |
| **By the stairs** | **Westway pulls away** |
| ![The kids sway by the scooter while Mum watches from the stairs](Previews/Bellwoods/FrontRow.jpg) | ![The tail of the westbound train clears the pitch](Previews/Bellwoods/LastTrain.jpg) |

The camera follows the handrail down from Bellwoods Avenue on a fixed 53° lens. The drummer comes into view as the camera clears the stairs. The director uses 19 station and performance marks, eight entrance marks and 17 keys for the five story moves. The commuter, family and tip inserts become available as their subjects arrive.

Each person on the platform has an individual animation. The vendor works the counter and a traveller checks the board while the music plays. Only a few people take up the rhythm. All 28 station fixtures stay steady. The passing windows, tail lamps and their reflections move with each train.

### Rehearsal timeline

Open [Bellwoods.blend](Bellwoods.blend) in camera view. Frame 0 shows the whole platform. Frames 1–289 rehearse the entrance. The remaining moves play back to back at 30 fps. In the campaign, each runs at its own song's cue.

| Song | Flag | Frames | Action |
|---|---|---:|---|
| 1 | `commuter_at_pillar` | 290–451 | The camera comes down from the board to the mustard scarf and bobbing mug. |
| 2 | `first_train_gone` | 452–646 | Harbour leaves to the right. A rider looks up at the board and pauses to listen. |
| 3 | `family_at_pitch` | 647–802 | One child sways and the other copies the gesture a moment later. Mum watches from the stairs. |
| 4 | `second_train_gone` | 803–1027 | Westway leaves to the left. Mum comes down seven steps to clap beside the kids. |
| 5 | `tip_in_case` | 1028–1165 | Push into the open case for the drilled loonie and the invitation to Café Lune. |

![The handwritten transfer and drilled loonie on the red case lining](Previews/Bellwoods/Transfer.jpg)

The game stills above come from Havana's Game View with the HUD off. The [Blender shot sheet](Previews/Bellwoods/ShotSheet.jpg) shows blocking with a 120 BPM reference drummer and a rigid figure following Mum's path. Use the game to check her footwork, chart performance and show lighting.

## Editing and rebuilding

The [station generator](../../../Tools/Venues/make_story_subway.py) places the set and lights. Edit [camera paths](../../../Tools/Venues/story_subway_cameras.py), [cast](../../../Tools/Venues/story_subway_people.py), [footsteps](../../../Tools/Venues/story_subway_steps.py) or [train assembly](../../../Tools/Venues/story_subway_trains.py) there and regenerate. See the [model notes](../../../Mods/Campaign/Assets/Venues/StorySubway/Models/README.md) for the other sources.

For a change to the train mesh, edit [Train.blend](Train.blend) and export from the repository root. Keep the materials' `train_part` and `town_pixel` properties. Both destination boards export even if one is hidden.

```sh
blender -b --factory-startup Art/Venues/StorySubway/Train.blend --python-exit-code 1 -P Art/Venues/StorySubway/export_train.py
```

Run these steps from the root to regenerate and check the playable venue. If you change the artwork, run `python3 Tools/Venues/story_subway_textures.py` first with ImageMagick 7, Noto Sans and Liberation Mono available. A normal rebuild reuses the existing textures and 40-second ambience loop.

```sh
python3 Tools/Venues/make_story_subway.py
python3 Tools/Venues/check_venue.py Mods/Campaign/Assets/Venues/StorySubway
python3 Tools/Venues/test_story_subway.py
```

The packed Blender scene is a rehearsal of the generated level. To rebuild it in Blender 5.3, choose an unused output path. The script reuses the [Backyard layout importer](../Backyard/build_layout.py) and its seated drummer legs.

```sh
blender -b --factory-startup --python-exit-code 1 -P Art/Venues/StorySubway/build_layout.py -- /tmp/Bellwoods-review.blend
```

See [playback checks](NEEDS.md) for reproducible camera and seek positions. The original PNGs directly under `Previews/` show the previous set.
