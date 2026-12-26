# Food Court Farewell Show

The mall clock has stopped at two. The six counters face a drained, octagonal mosaic fountain under the skylight. A second arcade of stores surrounds the mezzanine. Above the food court the skate shop has tied a checkerboard flyer to the railing. Its last guests have come for a final Saturday matinee on three cafeteria tables.

## Staging

| Cue | Shot and action |
|---|---|
| one_signature | Start on the lone name on the kick head. Pull back to the skater on the east rim. |
| guard_drawn | Two boards and another skater arrive. The guard spots the drawing and leaves the security desk. |
| guard_signed | The guard claps beside the skaters. The cap has acquired a moustache. |
| shutters_down | Grilles roll down across the counters in pairs, starting from their own lintels. Crane back to the eight staff on the rim as day turns to dusk. |
| head_on_riser | The lens follows the signed head to the kit. The skater throws both hands up. |

Each cue has its own moving `story/<flag>` camera. The intro glides past the atrium clock, then drops toward the fountain. Automatic cuts can visit the regulars in the basin, front row and balcony. Keep the `food-court-wide`, `head-on-the-riser` and `over-the-kit` marks for the credits.

## People

The skaters, guard, twelve regulars in the fountain and eight staff use the game's skinned performers. The clips put the palms together on the clap and let the others pump fists, sway and jump with the music. The crowd areas leave room for the actors and the east-side camera. Keep-out volumes protect the directory, both escalators and the fountain.

## Rebuilding

From the project root run `python3 Tools/Venues/make_story_food_court.py`. Add `--textures` to repaint the art with ImageMagick. The venue lives in `Mods/Campaign/Assets/Venues/StoryFoodCourt`. The OfficePack props keep their original provenance in `Models/README.md`. The game also supplies the stage gear, road cases, skateboard and the actors' models and clothing.

Run `python3 Tools/Venues/test_story_radio_and_food_court.py` for camera, rig, shutter and cue checks. The legacy preview images in this folder show the earlier version.
