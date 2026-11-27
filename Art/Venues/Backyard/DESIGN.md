# LAST HOUSE AWAKE

An ordinary suburban backyard has become the loudest place in the neighbourhood. The drummer owns the frame: a kit on a pallet-height riser, framed by the open timber pergola and warm upstairs windows. A dense, uneven crowd reaches almost to the patio step. To their right an electric turquoise swimming pool reflects the house; to their left a candy-coloured bounce castle looms over a car abandoned on the lawn. Furniture has migrated outside, red cups collect along every horizontal edge, and the party has climbed onto the garage roof. Crooked festoons stitch these islands together. A distant searchlight and a glimpse of red/blue at the side street make the world feel bigger than the fence. The mood is ecstatic, improvised and slightly ridiculous: original suburban party imagery, with no film names, characters, logos, likenesses or music in the scene.

**Preparation package, not an implemented venue.** Everything here stays under `Art/Venues/Backyard/`. The scene framework is being developed separately. All coordinates below are proposed venue-local metres, without the engine's world-origin offset. `layout.json` is an art handoff, not a promised engine schema. [Previews](Previews/README.md) provide a readable plan and an offline composition study.

## The visual rules

- Read three large shapes first: warm house/drum frame, turquoise pool, pink/yellow/cyan bounce castle. Lawn, fence and roofs stay dark enough to separate them.
- Flat planes, chunky silhouettes, Town palette UVs, no normal maps or new PBR textures. Props sit against the existing ~1.8 m characters. Light creates the night look; do not bake neon highlights into diffuse atlases.
- Build party pressure through density and displacement: a sofa on the lawn, a convertible beside the crowd, one chair turned away from its table, bins overflowing with the same cup meshes. Avoid evenly spaced decorative rows.
- Keep the central drummer silhouette clear. No pergola centre post, banner across their face, arena truss, giant LED wall or overhead roof over the entire audience.
- The pool and bounce castle frame the crowd on opposite sides. They do not sit between the main crowd and the band. The first wide shot must communicate this geography immediately.
- Freeze memorable micro-stories in geometry: two cups balanced on a speaker; an inflatable ring marooned beside the pool; a roof cooler beside a pile of cups; a single lawn chair facing the bounce house. These are set dressing, not new simulation requirements.

## Coordinates and levels

`+x` = the crowd's right; `+y` = up; `+z` = toward the band/house. The band faces `-z`, main crowd faces `+z`. Bounds are `[min,max]`. Model placement uses floor-centre pivots; footprint tables describe occupied space, not necessarily a model's pivot. Yaw is a proposed engine rotation around +Y; verify the imported model's front before placing it.

| Element | X bounds / centre | Z bounds / centre | Height or placement | Design and clearance |
|---|---|---|---|---|
| Yard | [-14,14] | [-22,8] | lawn y=0 | 28×30 m, enclosed on sides and rear |
| Main house | [-12,12] | [8,17] | floor 0, eaves 5.5, ridge 7.5 | Original 24×9 m rear facade; main gable left, flat garage wing right |
| Roof party terrace | [6,11] | [8.5,12] | support surface y=5.5 | Ten secondary spectators; no crowd on the sloped roof |
| Patio band deck | [-7,7] | [0,7.8] | top .35 | One low domestic step; clear 1.3 m strip before first audience centres |
| Drum riser | [-1.9,1.9] | [3.7,6.9] | bottom .35, top .80 | 3.8×3.2 m platform; kit envelope approx. 2.5×2 m |
| Pergola | [-3.5,3.5] | [3.5,7.3] | floor .35, top 3.85 | Open slats; four corner posts only; kit remains below open centre |
| Patio steps | [-1.5,1.5] | [-.60,0] | top .175 | One broad intermediate tread; no front barricade |
| Pool outer basin/coping | [5,11] | [-10,-2] | basin pivot (8,-.726110,-6), coping .08 | Imported Town pool, 6×8 m octagonal outline; not a filled rectangular box |
| Pool water | centre x=8.145532 | centre z=-6.008986 | y=-.088429 | Separate octagon ~4.850886×6.750036 m; use source polygon in imported manifest |
| Pool paving envelope | [4.4,11.6] | [-10.6,-1.4] | top .04 | Four outer strips only; lawn and paving MUST leave basin aperture open |
| Pool east passage | [11.6,14] | [-11,-1] | y=0 | Crowd centres limited to x[12,13.1]; no swimmers required |
| Bounce castle | [-13,-8] | [-17.5,-12.5] | floor 0, top about 4.4 | Door faces -z; bright four-tower silhouette, four unequal tower caps |
| Lawn convertible | centre -10.5 | centre -7.8 | floor 0; long axis along x | 4.6 m body length; yaw chosen from imported facing notes, approximately 90° |
| Snack/BBQ island | [-12.5,-9] | [-4.8,-1] | y=0 | Umbrella table, BBQ, kegs, coolers; maintain gap to patio left edge |
| Sofa hangout | [-4.5,1.5] | [-21,-18.8] | y=0 | Sofa centre(-2,0,-20.1), chairs/cooler beside it; no main crowd through furniture |
| Trampoline | [7,11] | [-19.5,-15.5] | floor centre(9,0,-17.5) | Imported ~4 m diameter; no physics or bouncing characters required |
| West privacy fence | x=-14 | [-22,8] | base0, top1.8 | Panels clipped/overlapped at corners, no stretched pickets |
| East privacy fence | x=14 | [-22,8] | base0, top1.8 | Gaps z[-1,1] and [5,8] for circulation/side-alley reveal |
| Rear privacy fence | [-14,14] | z=-22 | base0, top1.8 | Entry gap x[-1.5,1.5]; hanging banner off-centre x=-5.0 |
| Side return / visible curb | [14,19] | [8,24] | y=0 | Open east service path gives red/blue light a believable route into scene |
| Street behind house | [-28,28] | [19,25] | y=-.02 | Mainly seen from crane/roof; not a second crowd venue |
| Patrol lightbar vehicle | centre16 | centre18 | floor0, bar around1.5 | Generic unbranded car silhouette + separate bar; house must not transmit its light |
| Neighbour houses | centres -21 / 21 | centres12 /13 | floor0 | Two low-detail imported Town houses; dim windows, no extra indoor scene |
| Searchlight source | x=10 | z=2 | y=24 | Offscreen source; helicopter body optional and not required for delivery |
| Trees | (-16,-17), (16,-14), (-17,3), (17,5) in x/z | — | floor0 | Four imported trees frame outer fence; never over drum camera |

The lawn is assembled around the pool opening, not placed as a single opaque plane through it. Pool bottom is below zero; its ladder projects above the coping. Do not move the entire pool upward to make its floor pivot zero in the scene.

## Five band spots

| Member | Foot/support position (x,y,z) | Facing | Notes |
|---|---|---|---|
| Drums | (0,.80,5.30) | -z | The spot is the platform floor, not the seated head or throne seat; kit arrives as one unit |
| Guitar | (-3.70,.35,2.40) | -z | Leave space to the left PA and front-left pergola post |
| Bass | (3.70,.35,2.60) | -z | Slightly staggered back from guitar |
| Vocals | (-.30,.35,.90) | -z | Offset left to avoid covering the kick/drummer in central shots |
| Keys | (-5.00,.35,5.20) | -z | Left of pergola; omit performer and keyboard when chart has no keys |

These tighter marks replace the arena's 18×10 m spacing only when tomorrow's scene supports per-venue spots. Do not silently place these around the old hard-coded band layout. The drum rug is limited to the riser footprint; use its existing documented 90° yaw.

## Crowd rectangles

Rectangles contain **person centres**, with about .30 m body margin outside each bound; honour the small pole/camera/roof-prop exclusions in `layout.json`; place rows with deterministic jitter and at least .65 m centre separation. All main rectangles face +z. Leave the aisles and prop envelopes empty rather than scattering first and deleting people visually later. Proposed count is **226 lawn/pool spectators + 10 on the roof = 236**; the five performers are separate.

| ID | X centres | Z centres | Floor y | Heads | Purpose |
|---|---|---|---|---:|---|
| C1 | [-6.8,3.3] | [-5.8,-1.3] | 0 | 68 | Tight front audience with three raised-arm clusters |
| C2 | [-7.6,3.3] | [-12.4,-7.2] | 0 | 76 | Main lawn pressure, offset rows rather than an exact grid |
| C3 | [-6.8,3.4] | [-18,-13.8] | 0 | 46 | Looser rear crowd in front of sofa pocket |
| C4 | [5,10.5] | [-13,-11.3] | 0 | 20 | Pool's rear edge, facing up toward the band |
| C5 | [12,13.1] | [-9.4,-2.4] | 0 | 16 | Thin shoulder-to-shoulder strip beside pool |
| R1 | [6.5,10.5] | [9,11.5] | 5.5 | 10 | Secondary roof spectators face -z into yard; separate elevated group |

The two cross aisles are z[-7.2,-5.8] and [-13.8,-12.4], with centre bounds giving additional shoulder clearance. There is also an uninterrupted passage between main crowd x≤3.3 and pool paving x≥4.4. No crowd rectangle intersects the car, bounce castle, trampoline, patio or pool. R1 depends on elevated/support-height and facing control; if unavailable, omit it for the first playable pass and retain the roof cooler/cups as evidence of the party. Do not put the ten people on the ground under the house.

## Dressing anchors

| Anchor | Position(s) | Contents / intent |
|---|---|---|
| Borrowed PA | (-6.35,.35,.65), (6.35,.35,.65) | One large speaker each; smaller domestic speakers on cases at(-6.3,.35,6.7),(6.3,.35,6.7) |
| Band backline | (-3.0,.35,6.8),(3.0,.35,6.8) | Two cabinets/heads; low, with no backline wall |
| Drinks station | (-10.5,0,-2.8) | Umbrella table, two kegs, cooler, six visible cups on tabletop |
| BBQ | (-12,0,-3.7) | Original-context use of Town BBQ; turned toward house, warm local colour |
| Cooling failures | (-8.5,0,-3), (11.8,0,-12),(-.1,0,-20.1),(9.8,5.5,11.4) | Four additional coolers in distinct story pockets |
| Tiki torches | (-8.2,0,-1), (12.2,0,-.9),(-7.5,0,-19),(12.3,0,-19) | Warm edge markers; do not substitute every string bulb with a light |
| Pool floats | (7.2,-.06,-4.7),(9.0,-.06,-7.7),(11.9,0,-10.8) | Two floating inflatables; one abandoned on paving/lawn |
| Patio chairs | (12.2,0,-11),(6.0,0,-14.2) | Two isolated turned chairs; keep second out of C4's .3m margin |
| Kegs | (-10.9,0,-1.6),(-10.2,0,-1.6),(7.8,0,4.5),(8.6,0,4.5) | Four total, including unoccupied right patio party pocket |
| Wheelie bins | (-12.5,0,-20),(12.7,0,6.8) | Cup clusters; lids/contents stay static |
| Roof ladder | (12.9,0,7.1) | Decorative access cue; existing2.4m ladder is too short to reach5.5m roof, so lean it only against low return/fence, not claim roof access |
| Household screens | (-9,1.4,5.5), (10.4,1.6,4.6) | A 2.6×1.5m projector sheet hung on west garden frame, one1.1×.65m TV on a crate right; live feed on both optional |
| Banner | (-5,.35,-21.85) | Original ONE MORE SONG block lettering; face into yard(+z), yaw180 from a -z-facing original |
| Cup scatter | Side pockets, coping, roof terrace, sofa and drink table | 80 cups total, about18 deliberately on their side; cluster in3–7s, keep central play/camera paths legible |
| Bottle scatter | Same pockets, excluding water | 18 bottles; static, no new breakage system |

Festoons use four draped runs, each described by endpoints and sag in `LIGHTING.md`. Anchors may be house hooks, fence poles or pergola corners. Bulbs are visible emissive geometry, while four broad proxy lights supply the actual lawn illumination. No strings cross the drummer's head.

## ASCII plan

```text
                     +z / HOUSE / BAND BACK
       neighbour      STREET z19..25       neighbour
                 +----------------------+
                 | main gabled HOUSE    |     curb / red-blue
                 | x-12..12 z8..17 |ROOF |      car (16,18)
                 +----------------------+
          TV      | keys [PERGOLA]  |     side alley
                  |       D        |  kegs
     BBQ/table    |   G       B    |       TV
   +--------------|      V        |---------------+
   |              +---PATIO-------+               | z0
   |                   C1           +---------+   |
   | drinks           crowd         |         |C5 |
   |                                |  POOL   |   |
   | CAR         ---- cross aisle --|         |   |
   |                 C2             |         |   |
   |                 crowd          +---------+   |
   |                                   C4         |
   | BOUNCE      ---- cross aisle ----             |
   | CASTLE          C3                   TRAMP   |
   |                 crowd                        |
   | bin          SOFA/CHAIRS                     |
   +----ONE MORE SONG-----   ENTRY ----------------+ z-22
  x-14                         -z                 x+14

 D drums; G guitar; B bass; V vocals; C1..C5 audience centres.
 Not to scale: use numeric tables/layout.json for placement.
```

## Handoff order and quality gates

1. Place the house, ground with pool aperture, basin/water, patio, pergola and five member spots. Check the drum camera and hero wide before scattering anything.
2. Place crowd zones, carve the two aisles and the pool passage, then silhouette props (bounce castle, car, trampoline, trees, fences).
3. Add the 32-light plan and no-flash/off variants. Validate from cameras with the note highway composited; the drummer must remain legible in the upper central image.
4. Add repeat props with deterministic seeds, then effects and optional roof spectators/feed screens. Keep references to existing venue assets; do not duplicate those into runtime folders without tomorrow's integration.
5. Use `ASSETS.md` and model inventories for static triangle accounting. Target under150,000 placed static triangles; crowd, band and particles are separate costs. Repeated cups/fence panels count once per visible instance for geometry, even if batched for draw calls.

Tonight's validation is file/geometry/layout validation only. Runtime scale/facing, shadow response, scene loading, camera clipping and visual performance remain tomorrow's engine checks.
