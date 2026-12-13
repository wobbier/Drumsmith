# StoryEventHorizon models

Edit the venue pieces in `Art/Venues/StoryEventHorizon/StoryEventHorizon.blend`.
The assembly uses metres and includes five rigged game characters on the band marks for scale.
Alternate story states and space effects have their own toggleable collections. Linked copies
share the same mesh. Edit geometry in Edit Mode to keep its gameplay pivot.

From the repository root, export the meshes individually with

```sh
blender -b Art/Venues/StoryEventHorizon/StoryEventHorizon.blend --python-exit-code 1 -P Art/Venues/StoryEventHorizon/export_models.py
```

The exporter writes one local-space OBJ per object carrying an `export_name`, with its existing
material library and part name. The level generator owns placements, clips and surface maps.
The game applies the story lighting and shader graphs at runtime.

- `EH_Palette.png` / `EH.mtl`: a drawn 16 x 16 swatch palette; the meshes pick a texel per face.
- `HallPiece_*.obj` (the rotunda's shell in the 36 pieces Contact tears it into: `_0_`, `_1_`, `_2_` its gallery wall, columns and dome by
  30-degree sector), `HallTile_*.obj` (its floor in 48 tiles: the ring, then the tile round it), `Stage*.obj` (the stage dais and drum riser
  in the 140 pieces they come apart into, layer under layer: `StageRim_`, `StageDeck_<ring>_`, `StageJoist_`, `StageBeam_`, `StageHub`,
  `StageStore_` (what is stored under the stage), `StageFooting_<tier>_`, `StageRiserTop_`, `StageRiserRim_`, `StageRiserFrame`:
  `story_event_horizon_props.stage`), `RingPylons.obj`, `Ring1-5.obj` (each ring whole, as it hangs adrift), `RingArc1-5.obj` and `RingArcGlow1-5.obj` (one bolted piece
  of each ring and its lit strip: the ring in line is 12, 10, 8, 8 or 6 of them, which Contact's gyroscope breaks off one at a time),
  `RingNodes1-5.obj`, `RingClamps.obj`, `ClampLamps.obj`: the rotunda and the five brass drive rings (glow parts are overridden with
  emissive materials in the scene).
- `Stars*.obj` and `LensedStars.obj` supply the star field and the paired stellar images for the second ring cue. `NightSky.obj` is the
  dome behind them: the night sky and its Milky Way, drawn by the `NightSky` shader graph from the dome's UV.
  The disk and its shadow use the `KerrDisk` shader graph on a plane outside the window. (From Contact's tremor the hole, its disk
  and the sky are traced by the `GravityLens` post-process graph instead, and these are hidden: the `VenueLens` marker.)
- `WormWall_*.obj`, `WormEndDisc.obj`, `WormEndRing.obj`, `WormEndHalo.obj`, `WormEndWall.obj`,
  and `WormBack.obj` supply the wormhole. `WormExitThroat.obj` is the continuous bore and lip that
  passes the band and recedes after the exit.
- `Tools/Venues/contact_fractal_mesh.py` builds three meshes for the end of Contact.
  `ContactSurface.obj` carries three spirals of smaller universes toward the impact pole.
  `DistantUniverses.obj` batches the far clusters. `BetweenStars.obj` encloses the flight.
  All three use `UniverseBoundary`. Only the destination receives the flight axis and impact
  position that drive the expanding wave.
- `WormEye.obj`, `VoidFloor*.obj`, `VoidFold*.obj`, and `UniverseDust*.obj` are alternate models from
  earlier multiverse layouts.
- `MusicStand.obj`, `RehearsalLamp.obj`, `LampShade.obj`, `ConductorPodium.obj`, `Conductor_*.obj`,
  `KitLeads.obj`, `HatLoonie.obj`: stage props and the house conductor.
- `Plaque*.obj`, `Frieze*.obj` with `../Textures/*.png`: engraved plates drawn with ffmpeg drawtext
  (DejaVu Serif Bold); every inductee name is invented.

The Hall backline has dedicated guitar and bass cabinets, amplifier heads, wedges and a compass-patterned drum rug. The sconces and oculus downlights have separate hardware and emissive glass. `DiskSurface`, `PulseBeam` and `PulseCore` carry the existing shader and light overrides.
