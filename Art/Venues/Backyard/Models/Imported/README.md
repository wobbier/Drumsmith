# Backyard Synty preparation copies

Selected from the owner’s Synty assets in MitchGame; these remain subject to the original Synty license. All source geometry and atlas files are local, and nothing in this folder depends on MitchGame at runtime. These art files do not acquire the game code’s GPL license.

Exact source root: `/home/mitch/Projects/C++/MitchGame/Assets/Models/Synty/`. All meshes below come from `Town/Unsupported/OBJ/`; the shared atlas is copied without modification from `Town/Textures/PolygonTown_01_A.png` (2048 × 2048).

## Prepared files

- `NeighbourHouse.obj`: `Town/Unsupported/OBJ/SM_Bld_House_Preset_02.obj`, with `PolygonTown_01_A.png`; **5.7000 × 4.1459 × 5.7051m (X × Y × Z)**, **763 triangles**. Background context only, not the main rear facade. No geometry omitted.
- `PoolBasin.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_Inground_01.obj`, with `PolygonTown_01_A.png`; **6.0000 × 1.4340 × 8.0000m (X × Y × Z)**, **566 triangles**. Octagonal basin with stone border and built-in ladder; terrain must have a pool opening. Separated the original eight-sided water face into PoolWater.obj; basin retains coping, bowl and built-in ladder.
- `PoolWater.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_Inground_01.obj`, with `PolygonTown_01_A.png`; **4.8509 × 0.0000 × 6.7500m (X × Y × Z)**, **6 triangles**. A separate palette-coloured flat polygon; tomorrow override its material with restrained cyan emission. No normal map or physical water shader required. Only the original eight-sided water face; separate floor-centred pivot for emissive material override. Uniform scale follows full basin 6m width, not water width.
- `Trampoline.obj`: `Town/Unsupported/OBJ/SM_Prop_Trampoline_01.obj`, with `PolygonTown_01_A.png`; **4.0000 × 0.8000 × 4.0000m (X × Y × Z)**, **432 triangles**. Octagonal mat and tubular legs. Floor pivot; mat is near the upper .80m plane. No geometry omitted.
- `PartyConvertible.obj`: `Town/Unsupported/OBJ/SM_Veh_Convertable_01.obj`, with `PolygonTown_01_A.png`; **2.1778 × 1.3163 × 4.6000m (X × Y × Z)**, **4,936 triangles**. Exterior intact; source front points +OBJ Z, therefore -runtime Z after engine import. Removed 20 separate wheel lug nuts, four internal brake parts, and eight underbody drivetrain/axle/exhaust components. Exterior body, four tyres and wheel spokes, seats, steering, mirrors, lights retained. 5756 -> 4936 triangles.
- `Sofa.obj`: `Town/Unsupported/OBJ/SM_Prop_Couch_04.obj`, with `PolygonTown_01_A.png`; **2.1000 × 1.2005 × 0.8917m (X × Y × Z)**, **274 triangles**. A displaced living-room sofa: oversized at 2.1m wide for readable party dressing. No geometry omitted.
- `PatioChair.obj`: `Town/Unsupported/OBJ/SM_Prop_Chair_02.obj`, with `PolygonTown_01_A.png`; **0.5400 × 0.9200 × 0.5430m (X × Y × Z)**, **168 triangles**. Simple four-legged chair silhouette; not a folding/stacking mechanism. No geometry omitted.
- `Barbecue.obj`: `Town/Unsupported/OBJ/SM_Prop_Barbeque_01.obj`, with `PolygonTown_01_A.png`; **1.5500 × 1.4485 × 0.8734m (X × Y × Z)**, **438 triangles**. Lid is open, so height includes it. Cooking surface around .84m. Removed the separate dial/ignition details and lid badge. Open lid, handle, firebox/body, grates and all four feet retained. 624 -> 438 triangles.
- `PrivacyFence.obj`: `Town/Unsupported/OBJ/SM_Env_Fence_Wood_Straight_01.obj`, with `PolygonTown_01_A.png`; **2.1397 × 1.8000 × 0.0897m (X × Y × Z)**, **476 triangles**. Boards only: separate FencePost props at joins; do not face exposed back to hero cameras. Retained all shaped vertical wood boards; removed four separate rear support strips. Thin decorative panel, add posts at joints. 626 -> 476 triangles.
- `FencePost.obj`: `Town/Unsupported/OBJ/SM_Env_Fence_Wood_Post_01.obj`, with `PolygonTown_01_A.png`; **0.1349 × 1.9000 × 0.1310m (X × Y × Z)**, **40 triangles**. Post extends .1m above the 1.8m fence boards. No geometry omitted.
- `FloatRing.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_Float_Ring_01.obj`, with `PolygonTown_01_A.png`; **1.1000 × 0.3293 × 1.1000m (X × Y × Z)**, **192 triangles**. Regular pool ring; sink a few centimetres below water so it does not hover. No geometry omitted.
- `NoveltyFloat.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_Float_Ring_04.obj`, with `PolygonTown_01_A.png`; **1.0985 × 0.8441 × 1.5000m (X × Y × Z)**, **450 triangles**. Original pack animal-shaped float, not a film design. No geometry omitted.
- `FloatBed.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_Float_Bed_01.obj`, with `PolygonTown_01_A.png`; **0.7565 × 0.1445 × 1.9000m (X × Y × Z)**, **154 triangles**. Inflatable lounging mattress. No geometry omitted.
- `DivingBoard.obj`: `Town/Unsupported/OBJ/SM_Prop_Pool_DivingBoard_01.obj`, with `PolygonTown_01_A.png`; **0.4308 × 0.4126 × 2.8000m (X × Y × Z)**, **144 triangles**. Floor-centred pivot includes the cantilever; place stand on the coping and board over water. No geometry omitted.
- `StreetLamp.obj`: `Town/Unsupported/OBJ/SM_Prop_Streetlamp_01.obj`, with `PolygonTown_01_A.png`; **0.4184 × 4.5000 × 1.7700m (X × Y × Z)**, **202 triangles**. Single street arm, extends 1.77m across local Z; rotate to place lamp over street. No geometry omitted.
- `GardenLantern.obj`: `Town/Unsupported/OBJ/SM_Prop_Outdoor_Light_01.obj`, with `PolygonTown_01_A.png`; **0.1132 × 0.3000 × 0.1132m (X × Y × Z)**, **96 triangles**. Small garden path/bollard light; keep as emissive decoration, not one dynamic light per marker. No geometry omitted.
- `PatioTable.obj`: `Town/Unsupported/OBJ/SM_Prop_Outdoor_Table_02.obj`, with `PolygonTown_01_A.png`; **0.9789 × 0.7500 × 0.9848m (X × Y × Z)**, **236 triangles**. Small square garden table; no umbrella (existing UmbrellaTable provides that). No geometry omitted.
- `PottedPlant.obj`: `Town/Unsupported/OBJ/SM_Prop_PotPlant_02.obj`, with `PolygonTown_01_A.png`; **0.6543 × 0.6000 × 0.6392m (X × Y × Z)**, **366 triangles**. Small pot and broad leaves for steps/windows. No geometry omitted.
- `GardenTree.obj`: `Town/Unsupported/OBJ/SM_Env_Tree_01.obj`, with `PolygonTown_01_A.png`; **2.5467 × 5.2000 × 2.5076m (X × Y × Z)**, **300 triangles**. Angular garden tree suitable for roofline silhouettes; source proportions preserved. No geometry omitted.

## Import convention and changes

Vertices are uniformly scaled to metres and shifted to the centre of the used X/Z bounds with the lowest used vertex at Y=0. Every model has a local `.mtl` referencing the supplied atlas. Source UVs and authored vertex normals are retained; no texture baking, PBR materials, normal maps or smoothing pass was applied. `s off` records the intended faceted presentation.

These are right-handed OBJ files preserving the source orientation, matching the existing Venue prop imports. `Engine/Modules/Moonlight/Source/Graphics/ModelResource.cpp` uses `aiProcess_ConvertToLeftHanded`: runtime local Z is the negative of OBJ Z. Do not apply a second manual reflection on import. Rotations in the venue plan refer to runtime axes. Camera composition/orientation still needs an engine preview tomorrow.

`PartyConvertible`, `Barbecue`, and `PrivacyFence` omit explicit disconnected detail components to meet the requested budgets. No random decimation was used. Component IDs, the exact uniform transform, source/output SHA-256 hashes, bounds, and triangle counts are recorded in `inventory.json`. Small meshes are all below 500 triangles; the car, house and pool basin are environment/hero meshes below 5,000.

## Pool placement

The original pool water face is separated from the basin so a colour wash/emissive material can be applied without recolouring the stone coping. Its floor-centred pivot is different from the basin pivot; use the exact relative offset below. The source includes a pool ladder already. There is no need to add another ladder.

- Basin floor pivot: `(8, -0.7261095, -6)`; main coping top at world `y=.08m`.
- Water floor pivot: `(8.1455321, -0.0884292, -6.0089869)`.
- Runtime water offset from basin: `(0.1455321, 0.6376803, -0.0089869)`.
- Water polygon in its own runtime local `(x,z)` coordinates, retaining perimeter order:

```text
(-0.9701779, 3.3750170)
(-2.4254426, 2.0250102)
(-2.4254426, -1.7993596)
(-1.1557482, -3.3750175)
(1.2895316, -3.3750175)
(2.4254426, -2.0547172)
(2.4254416, 2.0496950)
(0.9775971, 3.3750175)
```

Terrain must be absent beneath the basin opening: split the lawn/deck into patches around the outer pool footprint rather than drawing one solid ground plane through it. Water is .1684m below the coping top. Floating props should use water Y plus their visible draft offset; do not place them at lawn Y.

## Reproduce and validate

Run `python3 Art/Venues/Backyard/Models/Imported/prepare_imports.py` from the repository root. It reads the exact local source pack and writes only beside itself. It is an art conversion, not a game build. It creates 19 OBJ/MTL pairs, the shared atlas, and `inventory.json`.

Preparation checks: local MTL/atlas references resolve; OBJ indices are valid; bounds are finite and floor-centred; small/hero triangle caps pass. The 19 unique meshes total 10,239 triangles before scene instancing. This is not the final whole-scene triangle budget. No game, editor, engine build, source asset metadata generation or runtime import was run.

## Offline mesh proof

Open [CONTACT-SHEET.svg](CONTACT-SHEET.svg) for the labelled palette-coloured contact sheet, or [CONTACT-SHEET.png](CONTACT-SHEET.png) for its raster companion (same order as the model list, left to right then top to bottom). Models are fitted individually to their cells, so this sheet does not compare their real-world sizes. `preview_imports.py` draws these directly from the OBJ/atlas with the Python standard library; it does not launch the game, editor or renderer. This verifies silhouettes and palette bindings only, not engine lighting or final scene composition.
