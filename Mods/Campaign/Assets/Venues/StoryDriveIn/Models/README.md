# Midnight at the FM Drive In

The Starlite's parked vehicles use the campaign's Civic, Caprice, Caravan and C10 pressings from `Art/Vehicles`. The lot needs the lenses dark until the first cue and a single material per car. `Tools/Venues/blender_story_drive_in.py` exports the exterior panels, wheels and fittings before bevels, removes hidden cabin parts and indexes all the finishes into `Palette.png`. The open Civic has a raised hatch, stays, primer door and a lower seat lip. The stage uses the sockets from `Tools/Venues/story_vehicles.json` for both sets of lights.

Run these from the repository root. The first command is only needed when changing the parked vehicles.

```sh
blender -b --python-exit-code 1 -P Tools/Venues/blender_story_drive_in.py
python3 -B Tools/Venues/make_story_drive_in.py --textures
python3 -B Tools/Venues/check_venue.py Mods/Campaign/Assets/Venues/StoryDriveIn
python3 -B Tools/Venues/test_story_drive_in.py
```

The optional `--textures` uses ImageMagick 7, librsvg's `rsvg-convert`, TeX Gyre Heros Cn and TeX Gyre Bonum. The regular generator and tests use the Python standard library.

`story_drive_in_meshes.py` builds the speaker posts, FM mast, projection beam, lattice towers, lot fence, projectors, thermos, folded quilts and the screen silhouettes. The quilts use `Quilt.mtl`. Other props use `Palette.mtl`. Positions are in metres and the exporter reflects Z for Assimp.

The venue references the project's existing Synty-derived gear, street furniture, trees, skinned performers and clothing atlases in place.
