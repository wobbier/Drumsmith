# Backyard — light leaking out of every corner

Preparation specification; these fixtures are **not implemented**. Positions are venue-local metres: +x crowd-right, +y up, +z toward the house. Add the runtime venue origin exactly once. The fixture IDs below are stable design IDs, not claims about tomorrow's scene schema. Coordinates agree with `DESIGN.md`.

The yard should look as though somebody brought two too many speakers, borrowed every work light on the street, and plugged the pool into the drum kit. Ink-blue sky; warm faces and dangling bulbs; electric turquoise pool on the right; hot raspberry bounce house on the left; intermittent red/blue slipping around the house from the street. Keep the drummer's face, sticks and cymbal edges readable. Saturated colour belongs in broad, separated patches rather than turning the whole picture purple.

## Night and exposure

| Element | Starting art value | Intent / integration note |
|---|---|---|
| Time / sky | About 00:40; zenith `#070B20`, horizon `#29233B` | Original late-night suburban look; use a manual night sky or equivalent procedural settings. Time is fictional, not a real date. |
| Moon | One directional, cool `#A9BEEB`; rays travel along normalized `(0.28,-0.84,-0.46)` | The **only shadow-casting light**. Low enough that white fencing stays blue-grey. Start near 0.12 of the neutral face-light level. Do not let a default daylight sun coexist. |
| Fog | Blue-grey `#1D2340`; density starting at `0.007`, rising to `0.012` on FogOn; start 1 m | Lighter than the existing arena's documented 0.016 / 0.03. Keep house and fences readable through the full yard. These are tuning proposals for the current density scale. |
| Volumetrics | Existing 8 samples per local light; local anisotropy 0.2 as current starting point | All 32 local lights unshadowed. Keep ordinary fills weak in haze. No new smoke volume or reflection system is assumed. |
| Exposure | Faces below clipping; diffuse white cups below emissive bulbs | Tune from the wide shot, then keep current near-shot exposure compensation. White accents must not erase faces or the note highway. |
| Bloom | Small halos around bulbs, pool rim and lightbar only | Preserve individual bulb spacing and hard POLYGON facets. No full-screen veil. |
| Ambient | Dim cool lift, approximately `#303A59` at low strength | A shadowed cheek, dark shirt and hedge must still separate. Pool/practicals provide colour contrast. |

Colour swatches below are **sRGB art targets**. Convert them through the engine's normal colour handling; do not interpret the hex bytes as measured linear light. Levels are relative artistic ratios, not unverified renderer intensity units: `1.0` is the normal neutral band key before cue/hype scaling. Distances are metres. A cone value is its full outer angle; adapt if the eventual API expects half-angles.

## Fixture schedule — 32 local lights

All fixtures have `castShadows = false`. Reuse the fixtures for accent responses; do not spawn hidden extra lights. A point fixture has no aim. For a spot, normalize `target - position` when constructing its direction.

| ID | Practical / show role | Position | Target / type | Colour | Level / range / outer cone |
|---|---|---|---|---|---|
| S01 | Borrowed central worklight, **spot: drums** | `(0,4.4,-0.6)` | `(0,1.85,5.3)` | warm white `#FFE8CF` | 1.00 / 13 / 32° |
| S02 | Left clamp worklight, **spot: guitar** | `(-6,3.1,-1)` | `(-3.7,1.65,2.4)` | `#FFE8CF` | 0.72 / 10 / 34° |
| S03 | Right clamp worklight, **spot: bass** | `(6,3.1,-1)` | `(3.7,1.65,2.6)` | `#FFE8CF` | 0.72 / 10 / 34° |
| S04 | Patio pole worklight, **spot: vocals** | `(1.8,3,-2)` | `(-0.3,1.65,0.9)` | `#FFF0DC` | 0.80 / 9 / 32° |
| S05 | Left fence worklight, **spot: keys** | `(-7.3,3.2,3)` | `(-5,1.65,5.2)` | `#FFE8CF` | 0.66 / 9 / 36° |
| W01 | Front festoon aggregate, **wash** | `(-2,3.7,-2.2)` | point | amber `#FFBC62` | 0.16 / 7 |
| W02 | Mid-yard festoon aggregate, **wash** | `(-2,4,-8)` | point | amber `#FFBD70` | 0.12 / 7 |
| W03 | Rear festoon aggregate, **wash** | `(-1.8,3.9,-14.2)` | point | pale gold `#FFD396` | 0.09 / 6.5 |
| W04 | Pergola festoon aggregate, **wash** | `(0,3.2,3.5)` | point | amber `#FFD49A` | 0.14 / 5 |
| W05 | Pool submerged lamp A, **wash** | `(6.8,-0.35,-4.1)` | point | turquoise `#25E9D0` | 0.30 / 4.2 |
| W06 | Pool submerged lamp B, **wash** | `(9.5,-0.35,-7.8)` | point | blue `#278BFF` | 0.24 / 4.2 |
| W07 | Left porch sconce, **wash** | `(-5.8,2.8,7.85)` | `(-4,0.35,4.8)` | butter `#FFD7A2` | 0.18 / 7 / 75° |
| W08 | Right porch sconce, **wash** | `(5.8,2.8,7.85)` | `(4,0.35,4.8)` | butter `#FFD7A2` | 0.18 / 7 / 75° |
| W09 | Bounce-house floor uplight A, **wash** | `(-12.7,0.18,-12.1)` | `(-11.8,2.4,-14.6)` | raspberry `#FF287D` | 0.32 / 7 / 62° |
| W10 | Bounce-house floor uplight B, **wash** | `(-8.3,0.18,-12.1)` | `(-9.2,2.4,-14.6)` | lemon `#FFD74F` | 0.22 / 7 / 62° |
| W11 | Left house party-room window, **wash** | `(-8,3,7.82)` | `(-8.5,0.7,3.2)` | pink `#F648A5` | 0.20 / 8 / 68° |
| W12 | Right house party-room window, **wash** | `(8,3,7.82)` | `(8.5,0.7,3.2)` | cyan `#49D2FF` | 0.20 / 8 / 68° |
| B01 | Left roof rail scanner, **beam** | `(-5.2,6.1,8.1)` | `(-5,0.4,-8)` | violet `#8C6AFF` | 0.42 / 24 / 16° |
| B02 | Right roof rail scanner, **beam** | `(5.2,6.1,8.1)` | `(2,0.4,-10)` | cyan `#4DE8EE` | 0.42 / 25 / 16° |
| B03 | Offscreen helicopter searchlight, **beam / occasional follow accent** | `(10,24,2)` | `(-1,0.8,-5)` | cold white `#D8E9FF` | 0.28 / 42 / 12° |
| L01 | Left patio borrowed floodlight, **blinder** | `(-7.6,2.1,-0.4)` | `(-4,0.8,-6)` | `#FFD9AF` | 0.04 idle, 0.48 accent / 12 / 65° |
| L02 | Right patio borrowed floodlight, **blinder** | `(7.6,2.1,-0.4)` | `(1,0.8,-6)` | `#FFD9AF` | 0.04 idle, 0.48 accent / 12 / 65° |
| T01 | Unbranded patrol lightbar, red half, **strobe** | `(15.65,1.55,18)` | `(13.4,0.7,5)` | red `#FF2445` | 0 idle, 0.35 peak / 16 / 48° |
| T02 | Unbranded patrol lightbar, blue half, **strobe** | `(16.35,1.55,18)` | `(13.4,0.7,5)` | blue `#226CFF` | 0 idle, 0.35 peak / 16 / 48° |
| P01 | Snack-corner tiki torch, **wash / steady practical** | `(-8.2,1.75,-1)` | point | orange `#FF9A3D` | 0.07 / 3.2 |
| P02 | Left rear tiki torch, **wash / steady practical** | `(-7.5,1.75,-19)` | point | orange `#FF9A3D` | 0.07 / 3.2 |
| P03 | Pool-side tiki torch, **wash / steady practical** | `(12.2,1.75,-0.9)` | point | orange `#FF9A3D` | 0.06 / 3 |
| P04 | Trampoline-side tiki torch, **wash / steady practical** | `(12.3,1.75,-19)` | point | orange `#FF9A3D` | 0.06 / 3 |
| P05 | Left streetlight beyond roof, **wash / steady context** | `(-16,4.3,20.7)` | `(-16,0,20.7)` | sodium `#FFBA72` | 0.14 / 10 / 80° |
| P06 | Right streetlight beyond side return, **wash / steady context** | `(17.5,4.3,20.7)` | `(17.5,0,20.7)` | sodium `#FFBA72` | 0.14 / 10 / 80° |
| F01 | Left barrel/grill flame gag, **wash / FX-linked** | `(-8.4,1.25,1.2)` | point | fire `#FF963D` | 0 idle, 0.35 burst / 5 |
| F02 | Right barrel/grill flame gag, **wash / FX-linked** | `(9.5,1.25,3.1)` | point | fire `#FF963D` | 0 idle, 0.35 burst / 5 |

**Budget:** 5 spots + 12 washes + 3 beams + 2 blinders + 2 strobes + 6 practical fills + 2 FX lights = **32 local lights**, plus **one directional moon**. This includes the flame lights normally created internally by `StageFx`: the eventual adapter must bind F01/F02 rather than silently adding the old four. No light per bulb, cup, phone, confetti particle, spark or firework. With no keys part, remove S05 and its mount or leave the unlit housing; maximum becomes 31.

The patrol is centred at `(16,0,18)`, outside the east side return. Its bar is visible from elevated angles and its colour falls down the open east lane; it does not illuminate the yard through the opaque house. The helicopter body stays offscreen: no missing helicopter model blocks the look. B03 may slowly track a patch of crowd or briefly the drummer, but S01 remains the dependable drum key.

Pool placement is the imported basin's outer coping footprint `x[5,11], z[-10,-2]`; the separate water surface is centred at `(8.145532,-0.088429,-6.008986)`. W05/W06 sit inside its inner octagon. Pair them with low-emission water colour rather than relying on transparency, refraction or caustics. If an opaque water surface prevents the intended contribution, move **these same two** lights to y=0.10 and lower their levels; never add an unseen duplicate pair.

## Practical geometry and emissive budget

Four festoon runs form a compressed tent over the audience, leaving the pool and bounce house exposed to sky. Nominal endpoints: `(-7.8,4.6,-2.2) → (4.2,4.6,-2.2)`, `(-7.8,4.8,-8) → (4.2,4.8,-8)`, `(-6.8,4.6,-14.2) → (3.2,4.6,-14.2)`, and `(-3,3.75,3.5) → (3,3.75,3.5)`. The first three hang from slim garden poles; the last clips to the pergola. Central sag is 0.6/0.7/0.6/0.3 m. Cables never cut through the 4.4 m bounce house. Use approximately 40 m of cable and **at most 80 emissive bulbs**, distributed along those curves; exact module tiling must preserve the sag and endpoint heights. W01–W04 do the actual lighting.

Emissive surfaces: pool water and lamp faces, four porch/window patches, six roof-terrace party phone screens, the two patrol-bar halves, the practical lamp lenses, and the small live-feed TV/projector surface in `DESIGN.md`. All use existing geometry/material handling. Static phone screens are dressing; any animated crowd phones use the existing crowd system. The `ONE MORE SONG` sign is painted/atlas-coloured geometry, lit by spill; it is not another LED wall.

Keep the main pool tone turquoise in every song palette; allow a restrained blue shift at the far end. Hold at least half of the festoon bulbs amber. The stage spots and roof beams may take the song's palette, so Rock Band chart cues still feel native to Drumsmith.

## Show-role contract

| Existing cue family / event | Backyard response |
|---|---|
| `manual_cool`, `verse`, `loop_cool` | Pool dominates the right; roof beams cyan/violet; warm bulbs stay low. Chase W01–W04 gently, one group per beat. All five faces retain a key. |
| `manual_warm`, `chorus`, `loop_warm` | Porch, worklights and festoons swell; bounce house brightens. Pool keeps its contrasting turquoise. Roof beams sweep alternating yard pockets. |
| `harmony`, `dischord` | Warm/cool split across the yard for harmony; pink/cyan opposition for dischord. Keep band keys neutral. |
| `silhouettes`, `silhouettes_spot` | Reduce S01–S05 and porch fills; roof and pool create edges. Restore the selected member's S light for `_spot`. The drum-riser silhouette must remain legible under the pergola. |
| `searchlights`, `sweep` | B01/B02 trace bounded ground targets; B03 makes one slow overhead sweep. Do not aim an unshadowed lamp through the house or into a camera. |
| `frenzy`, `bre` | Faster roof sweeps, brighter bounce house, blinders on structural accents. Hold helicopter motion broad and slow so it reads as a different scale. No lasers are required. |
| `strobe_slow`, `strobe_fast` | T01/T02 and their emissive bar faces carry the authored strobe; a small pool/festoon dip makes the bar readable. Never full-screen alternating colour. |
| `blackout_slow`, `blackout_fast`, `blackout_spot` | Song-driven sources dim as the cue asks. Keep the moon, a small pool floor and dim warm bulbs as location anchors. `_spot` leaves only the selected band key prominent. |
| `flare_slow`, `flare_fast`, cymbal / accent | Reuse worklight blinders and lens emission; a short cream swell with headroom, then return to the previous look. |
| Kick / snare / toms | Kick expands pool/riser wash modestly; snare punches roof beams; high/floor toms bias left/right. No loose lights attached to individual drums. |
| `[bonusfx]` / peak | F01/F02 track their flame envelope; worklights respond amber before fading. Fireworks emit particles only. |
| Unknown cues / chart with no lighting | Preserve the current warm default and section-driven fallback, routed through these roles. Never guess new event names. |

The five spotlight slots in imported VENUE data are **keys, vocals, guitar, drums, bass**, while member placements are **drums, guitar, bass, vocals, keys**. Bind explicitly: slot 0→S05, 1→S04, 2→S02, 3→S01, 4→S03.

The current `StageLights` code builds a concert rig with shadowed local lights and hard-coded positions. This art package does not alter it. Tomorrow's adapter must replace that rig for this venue, retain cue/hype semantics, use local coordinates and turn all local shadows off; do not layer these 32 lights onto the existing 43-light rig.

## Modes and review targets

**No strobes or flashes:** T01/T02 become dim, steady alternating-colour bar halves; flares/blinders use an eased 0.6–1.2 s swell, never a pulse train. Bulb chases blend rather than snap. B03 stays slow; soften flames/sparks and disable sudden firework bursts per `FX.md`. Respect the existing global setting rather than creating a second option.

**Stage lights off:** disable S/B/L/T and song modulation. Keep only low fixed environmental W/P values, moon, water and bulbs so the backyard still reads as night. F01/F02 stay off. Exact separation of environmental lighting from the eventual role adapter is an integration item.

**Without volumetrics:** retain coloured floor pools, rim colours, lit housing lenses and emissive water. The helicopter can be omitted if its beam cannot be seen; do not fake a giant solid cone through the scene.

Tomorrow's visual review should confirm the drummer is visible through the highway margins, crowd faces do not clip white, torch fills do not orange-tint entire crowd rectangles, the porch does not flatten into daylight, and a peak still shows the house/pool/bounce silhouette. Aim roof beams at ground patches with pitch at least 20° below horizontal when near audience camera axes; the higher searchlight remains more than 45° down. Clamp target paths away from active camera lenses. Final intensity and exposure balancing remain unverified until runtime review.
