# Original backyard architecture

Original geometry authored in `generate_architecture.py`, using the adjacent `Original/generate_original_props.py` mesh/palette utilities. Atlas source: `Assets/Models/Venue/PolygonTown_01_A.png`, copied unchanged locally through the Original folder. The atlas remains subject to its existing Synty provenance. No film or external architecture models were used.

| Model | Target dimensions X×Y×Z | Purpose |
|---|---|---|
| `PartyHouse.obj` | 24×7.5×9 m | Rear facade with coarse siding, trimmed windows, sliding door, garage wing and pitched roof. Flat wing support y=5.5; terrace rail at runtime x6..11,z=-4.05 relative to centre. No playable interior. |
| `PatioDeck.obj` | 14×.35×7.8 m | Chunky timber planks over a low domestic patio base |
| `DrumRiser.obj` | 3.8×.45×3.2 m | Open pallet-style runners and cross-planks; place pivot on patio y=.35 |
| `ProjectionSheet.obj` | 2.6×1.5×.061 m | White frame and plain surface; add stand/hanging posts in integration |
| `PatioTV.obj` | 1.1×.65×.061 m | Dark casing and plain screen; live-feed material supplied later |
| `PatrolLightbar.obj` | 1.2×.23×.24 m | Original unbranded two-colour bar, for a distant curb silhouette |

Exact measured dimensions and triangle counts are in `inventory.json`. Each model has a local same-stem MTL and `map_Kd PolygonTown_01_A.png`. All vertices are real metres and all models have floor-centre pivots. Flat triangles, explicit normals, no normal maps. As with Original, geometry is exported Z-reflected with winding reversed so runtime front is -Z after Assimp conversion.

Window/screen/lens groups currently use diffuse palette texels. Emission and live feeds are intentionally runtime tasks. A housing model's floor pivot is not necessarily its lamp origin: align the lens to the positions in `LIGHTING.md` when mounting/aiming it. `PartyHouse` is scenery, not collision geometry or a traversable floor plan.

Regenerate with `python3 -B Art/Venues/Backyard/Models/Architecture/generate_architecture.py`. The sibling Original generator and atlas must be present. This writes only to this directory and does not invoke an editor or the game.
