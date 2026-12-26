# The Pledge Drive Night Shift

The campus station records in its LP archive. In the live room a row of copper lamps lights the oak floor and the hanging sound baffles. The control room keeps its green-blue fluorescents. A tungsten desk lamp picks out each volunteer against that cooler wall. The record bins, dub decks and studio monitors carry around the room so the reverse angle also has a set.

## The call board

| Cue | Shot and action |
|---|---|
| first_phone_lit | At the end desk, a volunteer picks up. One card lands beside the overnight host. |
| second_phone_lit | The reverse angle catches the volunteer on the opposite line. A string of slips runs between them. |
| pledges_cover_glass | A move across the studio window reveals two volunteers dancing behind the growing wall of slips. |
| all_phones_lit | A push toward the guest sees the remaining lines fill. The gap next to the singer stays clear. |
| rent_paid | Start on the note in the gap and pull back to the banner and the jumping crew. |

Each move has a `story/<flag>` start and end. The director can cut to the faders, producer or waiting voices during automatic group shots. The credits use `phone-bank` and `rent-o-meter`. The intro glides past the listening corner to the band.

## Cast and assets

The nine regulars include the engineer, producer, two guests in the live room and five off-duty volunteers. Five more arrive as their phones ring. All are skinned `VenueFigure` actors with explicit clothing atlases. The seated poses reach toward the phone or desk. Dancing and cheering sample a `Sequence` on the song's beat. A story flag ends each previous pose before the next begins.

Run `python3 Tools/Venues/make_story_radio_station.py` from the project root. Add `--textures` to redraw the signs and surfaces with ImageMagick or `--sound` to regenerate the room tone with FFmpeg. The generator writes to `Mods/Campaign/Assets/Venues/StoryRadioStation`. The original OfficePack provenance is in `Models/README.md`.

Run `python3 Tools/Venues/test_story_radio_and_food_court.py` for camera, rig and cue checks. The legacy preview images in this folder show the earlier version.
