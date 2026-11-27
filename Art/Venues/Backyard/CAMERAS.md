# Backyard — cameras inside the party

Ten authored starting compositions for tomorrow's venue scene. These are design positions, **not captured game shots**. All values are venue-local metres in the same axes as `DESIGN.md`; apply `kVenueOrigin` only at placement. Eyes are literal lens positions, not floor pivots. FOV is **vertical degrees**, with 16:9 as the initial framing target; verify the scene API's FOV convention before importing. Default up is `(0,1,0)` except C10.

The visual grammar is a friend holding a camera, with occasional impossible crane/roof views to reveal the scale. Use the existing director's gentle sway, focus, lens distortion and exposure compensation where available. Hard cuts on musical structure do most of the work. A giant continuous orbit will intersect the house, pool or inflatable; do not use one here.

| ID / shot | Eye | Target | Vertical FOV | Subject and use |
|---|---|---|---|---|
| C01 — The invitation got out | `(-1,3.3,-21.5)` | `(0,1.75,2.2)` | 58° | Opening/return wide: bounce left, glowing pool right, crowd climbing toward the warm pergola. Rooftop silhouettes and roofline behind the drummer. Eye is above the sofa island and inside the rear fence. |
| C02 — Entire postcode | `(-4,10,-12)` | `(0,1.35,1.5)` | 55° | Crane reveal at a chorus/peak. The pool shape, tiny patio stage and packed lawn explain the geography in one frame. End no higher than y=11 to keep the house party intimate. |
| C03 — You are the drummer | `(0,2.45,7.15)` | `(0,1.35,-5)` | 66° | Behind the drummer, seeing shoulders/cymbals foreground and the crowd beyond. Centre gap between rear pergola posts, below its crossbeams and in front of the house at z=8. |
| C04 — Roof full of witnesses | `(9,7.15,9.2)` | `(0,1.2,-6)` | 58° | From the flat roof terrace, looking diagonally down across band and pool. Reserve a small camera pocket among rooftop extras; lens is 1.65 m above the y=5.5 terrace. |
| C05 — Phone in the crush | `(-2.5,1.72,-6.5)` | `(0,1.85,4.2)` | 64° | Through raised arms toward the drummer. Eye stands in the clear aisle z[-7.2,-5.8]. Existing crowd-eye lens treatment is appropriate; control sway so hands brush frame edges, not the whole lens. |
| C06 — Pool-edge low angle | `(11.5,0.95,-7)` | `(0.3,1.65,4.8)` | 62° | Low beside the pool, water and float ring in the near right corner, band across the diagonal. The camera is outside the coping x≤11 and before the edge crowd at x≥12. A 0.95 m height gives water reflections/emission weight without pretending to film underwater. |
| C07 — Sticks own the frame | `(1.5,1.35,2.6)` | `(-0.1,1.85,5.25)` | 52° | Drum hero from the front-right gap. Kick/cymbal silhouettes lead into the face; pergola bulbs frame the head. Neither singer nor the pergola post occupies the line of sight. Use on busy fills or a drum-focused cut. |
| C08 — Borrowed PA, real band | `(-6.75,1.9,3.2)` | `(0,1.8,4.9)` | 58° | Left patio profile: guitar/keys near frame edges, drummer prominent at the far end. Keep the camera corridor clear of cases and amp stacks. Short stage-side cuts; no circular move. |
| C09 — Everyone knows the chorus | `(4,2,-12.95)` | `(-1,1.4,-8.5)` | 60° | Reaction view along the second cross-aisle, looking toward front crowd with faces visible obliquely. Pool glow rims people on camera-right. Use for intense crowd/singalong cues, then return to drums. |
| C10 — Kit from the rafters | `(0,3.35,4.8)` | `(0,0.95,5.3)` | 68° | Almost overhead on the kit, **below** pergola roof slats at y≥3.67 (headers start at3.39 away from this eye). Up vector `(0,0,-1)` keeps the kick toward screen-bottom. Do not raise through the pergola. Use for hands/tom runs, one measure or less. |

## Framing and path boundaries

C01 is the default establishing view. Keep the drummer close to the central architectural axis in group shots, but preserve the existing director's lead-room behaviour for single-member cuts: the highway occupies the central screen band. The art target for C07 is the face and active stick arc in one outer third, with enough space on the opposite side for the other cymbal. Targets above are subject anchors; the director may apply its normal lateral composition offset. Do not offset the whole kit in world space to solve a camera framing problem.

At 16:9, assess gameplay with the actual note-highway overlay and at least 8% title-safe margin. A face is not considered readable just because it is visible with the HUD hidden. Test the existing ultrawide layout separately; no letterboxing or crop is assumed. C01/C02 should retain both bounce-house silhouette and pool rim even when the highway hides the centre lawn.

Allowed local motion envelopes:

- C01: x ±0.35 m, y ±0.15 m, z ±0.20 m; slow breathing push. Keep z greater than -21.8.
- C02: interpolate eye from `(-4,6.8,-13)` to `(-4,10,-12)` over four beats, never through ground props. Roofline remains visible; clamp before an overhead top-down map view.
- C03: x ±0.12 m, y ±0.08 m, z ±0.10 m. The lens stays z<7.4 and y<2.7, so it cannot hit the back wall or pergola beams.
- C04: x ±0.20 m, z ±0.25 m on the terrace pocket. No orbit behind the pitched roof. Exclude roof extras within 0.6 m of the eye projection `(9,5.5,9.2)`.
- C05: x ±0.18 m, y ±0.06 m, z ±0.12 m inside the cross-aisle. Roll under 1°. Do not advance into the front crowd rectangle.
- C06: z ±0.4 m only; x fixed at 11.5, y 0.9–1.1. This is a low pool-edge slider, not a walk through water or the right-hand audience.
- C07: x ±0.12 m, y ±0.08 m, z ±0.15 m; no pass through drum hardware. Focus on the live drummer head or hands using the existing rig targets.
- C08: z ±0.25 m, x fixed at -6.75; reserve the strip x[-7,-6.5], z[2.8,3.6] free of prop bases.
- C09: x ±0.12 m, z ±0.12 m; reserve a 0.5 m radius camera pocket at its eye projection. Do not use the current arena pit-running route unchanged.
- C10: no travel. Allow only a mild focus/FOV change between 64° and 68°. Ceiling clearance is the controlling constraint.

Keep loose cups, chairs, cables, pools of dry ice and FX spawns out of these camera pockets. Animated hands may intrude deliberately in C05/C09; static geometry must not clip the lens. B01–B03 beam targets in `LIGHTING.md` should avoid the active camera's forward axis to prevent white haze washout.

## Cutting and live feed

Suggested fallback section pattern: intro C01→C03; verse C05→C07→C08; chorus C02→C07→C09→C06; quiet bridge C04→C03; finale C02→C07→C01. These are priorities, not a fixed timeline. Retain chart-authored member focus and `no_close` / `only_far` / `no_behind` constraints. C03 is a behind shot, C07/C10 are close, C01/C02/C04 are far, C05/C09 are crowd. In particular, a `no_behind` cue must exclude C03.

Use C07's composition as the small TV/projector's drum-focused starting feed, with less sway and normal readable exposure. Reuse an existing render-texture feed if the new framework permits; do not add a camera per screen. C01's wide may become the program feed. A feed never renders its own screen, preserving the current recursion protection. The authored positions do not assume the current fixed arena `Director::SetRoom` constraints can express this irregular yard; clamp/adapt tomorrow before enabling moves.

**First runtime review:** C01 recognizably suburban; C03 clear of all pergola members; C04 on the flat terrace; C06 outside coping and crowd; C07 drum face/sticks outside the highway's opaque area; C10 below beams. These checks remain pending because the brief forbids running the game or editor tonight.
