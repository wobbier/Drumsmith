# Backyard model handoff

31 new prepared models, all local OBJ/MTL pairs with a local 2048×2048 Town palette atlas. Existing props stay referenced in `../../../../Assets/Models/Venue`; they are not copied here. Full prop quantities, sizes, source paths and triangle counts are in [ASSETS.md](../ASSETS.md).

- [Imported](Imported/README.md): 19 selected owner-owned Synty models, with exact original paths, SHA256 hashes, scale/pivot transforms and geometry omissions. Includes separate pool basin/water.
- [Original](Original/README.md): six original party/pergola/practical meshes, generated from source in that folder.
- [Architecture](Architecture/README.md): six original house/deck/riser/screen/lightbar meshes, generated from source in that folder.

Geometry is in metres, +Y up, bounding-box floor centre at the origin. `PoolWater` is a planar mesh and correctly has zero height. It still has its own horizontal-centre pivot. Place the basin below ground as documented; do not confuse normalization with scene elevation.

**Facing:** the engine's `aiProcess_ConvertToLeftHanded` reflects OBJ Z and converts winding/UVs. Imported Town meshes retain their source orientation; originals are pre-reflected from venue axes so their designed front arrives at runtime -Z. All inventories explicitly describe this. Do not add a second Z reflection to the imported runtime transform. A generic OBJ viewer may show the original meshes from the opposite Z side. Verify the final yaw in the engine tomorrow, especially sofa, car, diving board, banner and screens.

MTLs use diffuse atlas colour, zero specular, no normal maps or PBR sets. Named mesh groups on originals identify bulbs, screen surfaces, window faces and lightbar lenses. Group names alone do not guarantee the engine exposes submesh material overrides; use separately placed emissive overlays if tomorrow's loader flattens them. Preserve the opaque base geometry and avoid coplanar overlays.

The three atlas copies are byte-identical `PolygonTown_01_A.png`, duplicated locally only to make each preparation folder self-contained. This is one palette, not three new art packs. Originals have original geometry, but their supplied atlas remains Synty content. Existing source licence provenance continues to apply; no new licence is asserted for those copies.

Regeneration from the repository root:

```bash
python3 -B Art/Venues/Backyard/Models/Imported/prepare_imports.py
python3 -B Art/Venues/Backyard/Models/Original/generate_original_props.py
python3 -B Art/Venues/Backyard/Models/Architecture/generate_architecture.py
python3 -B Art/Venues/Backyard/prepare_handoff.py
```

The first command requires the owner's original pack. The others use the existing local atlas and sibling mesh utilities. No command builds or runs Drumsmith. Keep `-B` so no Python bytecode caches are written. The optional original-prop PNG contact sheet uses an installed Cairo library; all mesh generation itself is Python standard library only. Inspect [VALIDATION.md](../VALIDATION.md) for the actual checks performed tonight.
