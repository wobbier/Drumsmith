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
- `WormWall_*.obj` (the tunnel's wall, twelve stretches), `WormEndDisc.obj`, `WormEndRing.obj`, `WormEndHalo.obj`, `WormEndWall.obj` (the
  black that spreads round the ring as the end comes up the tunnel), `WormBack.obj`, `WormEye.obj` (a wormhole's mouth, its throat lit at the
  bottom), `VoidFloor.obj`, `VoidFloorB.obj` to `VoidFloorF.obj` (the multiverse's floor, in six by how far out): Contact's ending (`Tools/Venues/story_event_horizon_beyond.py`): the event horizon, the wormhole and
  the multiverse. They are drawn with the `Wormhole` shader graph, so their UVs are the roll's way round and its root to lip.
- `MusicStand.obj`, `RehearsalLamp.obj`, `LampShade.obj`, `ConductorPodium.obj`, `Conductor_*.obj`,
  `KitLeads.obj`, `HatLoonie.obj`: stage props and the house conductor.
- `Plaque*.obj`, `Frieze*.obj` with `../Textures/*.png`: engraved plates drawn with ffmpeg drawtext
  (DejaVu Serif Bold); every inductee name is invented.

The Hall backline has dedicated guitar and bass cabinets, amplifier heads, wedges and a compass-patterned drum rug. The sconces and oculus downlights have separate hardware and emissive glass. `DiskSurface`, `PulseBeam` and `PulseCore` carry the existing shader and light overrides.
