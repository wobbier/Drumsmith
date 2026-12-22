# Art proofs

The [Party gallery](Party) shows the v3 venue running in Havana. Open [Backyard.blend](../Backyard.blend) for the current entrance and chorus rehearsal. The [contact sheet](InGame/YardContactSheet.jpg), [opening clip](InGame/Arrival.mp4) and [sofa clip](InGame/Sofa.mp4) in InGame show the previous version. The following files are earlier preproduction studies.

- [SceneStudy.png](SceneStudy.png): elevated composition using the actual prepared meshes and placements. The 236 audience figures, five band figures and kit are deliberately simple scale stand-ins. Colours approximate warm patio / cyan pool / pink castle with a software light model. This is **not a game screenshot**, a preview of final animation, or proof of runtime lighting. [SceneStudy.svg](SceneStudy.svg) adds labels and keeps the PNG as a relative image reference.
- [TopDown.svg](TopDown.svg): vector plan with major footprints, band marks, crowd zones and festoon runs. Open directly in a browser. Numeric data in `../layout.json` and `../DESIGN.md` governs placement; the drawn crowd dots are schematic.
- [Original prop contact sheet](../Models/Original/HeroContactSheet.png): six new meshes under neutral inspection lighting, with dimensions and triangle counts.
- [Imported prop contact sheet](../Models/Imported/CONTACT-SHEET.svg): 19 sourced Town meshes with labels and triangle counts. The adjacent PNG uses the same inventory order.

The scene study intentionally shows no simulated fireworks, haze, searchlight scattering, bloom, live feeds or reflective water. Their art direction, positions and budgets are in LIGHTING/FX. It shows whether the architecture, audience density and three big set-piece silhouettes fit together before engine integration.

Regenerate the scene study with `python3 -B Art/Venues/Backyard/Previews/render_scene.py`; it reads the current `layout.json` and local/referenced OBJ assets. It uses Python standard-library PNG decoding and perspective triangle rasterization with a depth buffer. No game, editor, browser automation or build is involved. Recreate the plan and manifest with `python3 -B Art/Venues/Backyard/prepare_handoff.py`.
