# Preparation validation

Static inspection completed with `python3 -B Art/Venues/Backyard/validate_package.py`.

- 31 new OBJ files: finite coordinates, valid position/UV/normal indices, floor-centred pivots, exact triangle counts and matching manifest SHA256 hashes.
- Every local MTL resolves its material and local 2048×2048 atlas; UVs stay inside the palette.
- All new models under 5,000 triangles; all new small props under 500 (house, pool, car, bounce castle and pergola are set pieces).
- 53 referenced asset kinds, 312 explicit prop placements, 83,864 placed static triangles plus a 1,480-triangle finishing reserve; below 150,000.
- 226 ground spectators plus10 optional roof spectators. Ground crowd rectangles, expanded by .30m shoulders, clear pool, bounce castle, car, trampoline and patio footprints.
- 32 unique local fixture IDs; one moon specified separately. Ten camera compositions supplied.
- Imported and original contact-sheet PNGs visually inspected. Original models use explicit flat normals. Source fan triangulation has 7 degenerate triangles and 2 triangles opposing averaged source normals, recorded individually in `validation.json`; no unrecorded source repairs were made.

The projection/camera/facing choices, actual light/shadow behaviour, feed screens, crowd animation and performance need tomorrow's engine review. Geometry and static checks cannot establish those outcomes. No builds, game/editor runs, state-changing git commands, runtime asset imports or edits outside this art directory were performed for this preparation package.
