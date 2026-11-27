# Original party props

Original geometry authored for this venue in `generate_original_props.py`; no external model or film imagery was used. All six sample `PolygonTown_01_A.png`, copied unchanged from `Assets/Models/Venue/PolygonTown_01_A.png`. The copied atlas retains the original Synty provenance recorded in that folder. `inventory.json` records exact hashes, palette pixel coordinates/RGB values, dimensions and mesh groups.

| Model | Size X×Y×Z, metres | Triangles | Description |
|---|---|---:|---|
| `BounceHouse.obj` | 5×4.4×5 | 1,074 | Four unequal faceted towers, cyan ribbed floor, yellow lintels, pink uprights, open entry at runtime -Z, geometry mesh-net sides |
| `Pergola.obj` | 7×3.5×3.8 | 300 | Four timber posts, corner braces, seven roof slats; no centre post. Actual post centres x±3.15,z±1.58 |
| `TikiTorch.obj` | .323333×1.8×.323333 | 284 | Bamboo-like shaft, basket, rim and wick; flame supplied by runtime effect |
| `Festoon2m.obj` | 2.004969×.377314×.087 | 344 | Short sagged cable with four chunky bulbs; endpoints near top of model, not at floor pivot |
| `OneMoreSongBanner.obj` | 5.6×1.18×.104 | 262 | Original geometric lettering, dark sagging cloth, four eyelets; reads toward runtime -Z |
| `SearchlightHousing.obj` | .64×.824615×.857362 | 216 | Octagonal lamp, yoke and base; no moving-parts claim, bright lens supplied later |

All OBJ files bind a local same-stem MTL. Each MTL binds the same local Town atlas. All use `s off`, per-face normals and palette-texel UVs. Hero props remain under5,000 triangles; small props under500.

The generator models in venue coordinates, then exports `(x,y,-z)` with reversed triangle winding and recomputed normals. Drumsmith's Assimp conversion restores the intended venue orientation. Floor-centre bounding pivots are applied before export. No uniform scale or centring operation should be repeated on import.

`HeroContactSheet.png` is an offline software depth-buffer render of these actual meshes under neutral light. `HeroContactSheet.svg` is its editable vector companion, using painter sorting (small overlapping-face differences are possible). Neither is an engine capture. Regenerate with `python3 -B Art/Venues/Backyard/Models/Original/generate_original_props.py` from the repo root.
