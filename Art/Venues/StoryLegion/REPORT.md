# StoryLegion: Funeral Afterparty at the Legion (s05-legion)

The band plays the Legion throughout the set. A canopy of amber lights stretches over the parquet, with red velvet, wreaths and candles framing the trio. The service and burial take place on separate sets in the same level. The rose window, casket and red and white flowers link the two flashbacks.

[Legion](Previews/Legion.jpg) · [Church](Previews/Chapel.jpg) · [Churchyard](../../../Mods/Campaign/Assets/Venues/StoryLegion/Preview.jpg) · [Burial](Previews/Committal.jpg) · [Return to the kit](Previews/BackAtTheKit.jpg) · [Gameplay framing](Previews/ChurchyardHighway.jpg)

Wind drives heavy rain across the churchyard through the drifting fog. The drops fade near the camera and stop at umbrella height over the family. Water drips from the rims, splashes off the turf and forms widening rings in the puddles. The hall and church interior stay dry.

## Rebuilding

Run from the project root with Blender and ImageMagick 7 installed. The venue generator runs Blender in the background to export the new geometry. The last command also refreshes the editable Blender file.

```sh
python3 Tools/Venues/make_story_legion.py
python3 Tools/Story/make_story.py
python3 Tools/Venues/check_venue.py Mods/Campaign/Assets/Venues/StoryLegion
blender -b --factory-startup --python-exit-code 1 -P Tools/Venues/blender_story_legion.py -- --save
```

[Remembrance.blend](Remembrance.blend) contains the 27 Blender meshes, linked copies in three collections and three cameras. The game level adds the existing hall furniture, people, band, lighting, fog and motion. Edit the Python sources to keep changes through regeneration.

- `Tools/Venues/blender_story_legion.py` builds the scenery in Blender and exports the meshes with the Legion palette.
- `Tools/Venues/story_legion_service.py` places the models, lights, mist, rain and cameras. The mist uses the campaign's shared puff texture. Translucent banks keep the fog visible when volumetric effects are off. `story_legion_textures.py` generates the ripple texture.
- `Tools/Venues/story_legion_people.py` poses the family and generates the motion clips.
- `Design/Story-Mode-Setlists.json` holds the song cues for `s05-legion`.

## Flags
| Flag | Before | After |
|------|--------|-------|
| `toast_seat_empty` | Uncle standing with his glass raised and the folded toast in hand, under a narrow spot | Wider pool on the daughter and the empty chair; the toast left on the seat; the uncle seated at the same table |
| `dessert_table_moved` | Dessert cart on the parquet | Cart against the east wall under its own light; one lemon square crooked on a plate |
| `shoes_by_chair` | Daughter seated (uncle seated, in a nested group) | Daughter and uncle slow-dance under their own spot (24 s turn and sway); her heels under the empty chair |
| `portrait_on_piano` | Portrait on the easel with a picture light | Portrait on the piano with a picture light, the tie draped on the lid corner, the napkin stack |
| `family_on_floor` | (nothing) | Six cousins bouncing on the parquet; his oxfords beside her heels; a cousin on a chair at the west edge of the floor with a camera |

## Camera cues

Four automatic cutaways cycle through the nave, bell tower, casket flowers and headstones on eligible group shots. The director also has seven timed moves. The church and cemetery shots shift to one side when the drum lanes are up.

| Song | Cue | Shot |
| --- | --- | --- |
| A Place Where You Belong | Start | Push down the aisle toward the altar |
| | 8 seconds | Move in on the roses and casket hardware |
| | Chorus 1 A | Move from the bell tower to the umbrellas at the grave |
| | 7 seconds later | Hold the family in frame while the casket lowers on the song clock |
| | Solo A | Return to the hall behind the drummer |
| Helena | 62% of the song | Pull away from the rose window |
| | 6 seconds later | Pull back through the churchyard |

If the chart lacks these named sections, the churchyard uses the first chorus cue and the return uses 69% of the song. The photo flash in the hall runs from 0.04 to 0.24 seconds after the last note of Helena.

The JPEGs are Vulkan editor captures. The older PNGs document the previous hall.
