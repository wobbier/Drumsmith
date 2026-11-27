# Decisions for tomorrow's build

No creative answer is needed to finish tonight's art package. The default is **LAST HOUSE AWAKE**: pool to crowd-right, bounce castle to crowd-left, drums under the pergola, the authored five-member placement, 226 ground spectators, and a ten-person roof pocket when supported.

| Integration question | Recommended default / fallback | Status |
|---|---|---|
| What exact scene schema and asset loader does the new venue framework expose? | Treat `layout.json` as art data; write an explicit adapter after the new framework lands. Do not load it as a guessed runtime format. | Build dependency |
| Can member placements replace `VenueLayout::kMemberSpots` per venue, including support Y? | Use the five spots in DESIGN; hold the compact scene until the API accepts them. An arena-spaced band will not fit this art. | Build dependency |
| Can crowd rectangles specify floor height, facing and exclusions? | Use C1–C5 first; R1 needs y5.5, facing -z and a camera exclusion. Omit R1 if unsupported. | Roof optional |
| Can lights bind existing cue roles while replacing the default rig? | Use the32-light schedule, one shadow moon, zero local shadows. Do not add it to the arena rig. Five spotlight slots require explicit member mapping. | Build dependency |
| Can FX locations/counts be replaced and the existing internal flame lights reused? | Bind the two flame gags to F01/F02. Otherwise start without triggered pyro; keep torches, pool and scenery. | FX optional |
| Can screens share an existing feed with recursion excluded? | Share one drum feed between sheet and TV; diffuse dark/cream placeholders are ready if unsupported. | Live feeds optional |
| Does the director accept authored eyes/targets and a non-Y up vector? | Import C01–C09 first. C10 uses up(0,0,-1); omit it if the API cannot represent the orientation safely. | Top-kit shot optional |
| How should no-flash / lights-off apply to venue-specific FX? | Follow LIGHTING/FX proposals; verify the existing global option affects the patrol bar, flares and additive fireworks too. | Runtime verification |
| Should a proper police sedan and visible helicopter be commissioned? | No for first build. Reuse a distant unbranded car/lightbar silhouette, keep helicopter offscreen. | Optional art polish |

Small mount/support geometry remains explicitly described and budgeted in ASSETS: festoon poles, worklight/screen brackets, pool-corner infill and FX housings. The main set pieces are prepared. Match the pool aperture and corner infill to the actual basin; never cover the water with a full lawn plane.

The existing Synty provenance is preserved for every copied asset. No new licence clearance or redistribution terms are claimed by this package. Publication choices remain the owner's existing asset-licence workflow.

What remains unverified is engine import/facing, runtime materials, camera/highway composition and performance. Tonight intentionally did not build or run the game/editor, edit engine files, write into Assets, or alter git state.
