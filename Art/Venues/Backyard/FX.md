# Backyard — the party escalates with the song

Preparation design only. Reuse the available flame, CO2, spark, confetti, dry-ice, dust and firework systems; the positions and envelopes below replace concert-stage defaults for this venue. Units and axes match `DESIGN.md`. Effect emitters are venue-root children so room changes remove them with the set. All timed reactions follow the song clock and existing cue/hype semantics.

The yard is already messy when the song starts. Cups and chairs tell that story without animation. The effects add three distinct beats: breath above the deck in a verse, a sharp plume and moving lights on a chorus, and rooftop confetti against fireworks for the peak. Reserve the full combination for the musical climax so the opening still has somewhere to go.

## Emitter map

| IDs / existing effect | Source in the fiction | Exact position(s) | Direction / extent | Trigger and treatment |
|---|---|---|---|---|
| FX01–02 / flames | Two absurdly overenthusiastic barrel/grill party gags outside the band deck | `(-8.4,0.8,1.2)`, `(9.5,0.8,3.1)` | Up `(0,1,0)`; visual column capped at 1.5 m above source | Short 0.35–0.55 s on existing `[bonusfx]` or peak. F01/F02 in `LIGHTING.md` supply the light; no additional per-pot lights. Stage centre stays clear. |
| FX03–04 / CO2 | Borrowed party fog cannons beside the patio, dressed as chunky nozzle boxes with supply cases | `(-6.6,0.55,0.35)`, `(6.6,0.55,0.35)` | Normalize `(-0.18,1,-0.08)` and `(0.18,1,-0.08)`; 3.5 m visible height | Lift 0.45 s, peak 0.8 s; never the old six-jet wall across the singer. Reduce launch speed to suit the small yard; preserve the current lit-alpha look. |
| FX05–06 / sparks | Two small party fountain housings at the deck's outer corners | `(-6.3,0.57,1.7)`, `(6.3,0.57,1.7)` | Up; maximum visual reach 2 m | Peak only, 0.6–0.8 s. Gold arcs frame the band without crossing the drum face. No dynamic spark lights. |
| FX07–08 / confetti | Friends tipping party poppers over the roof edge | `(6.8,6.4,8.4)`, `(10.2,6.4,8.4)` | Normalize `(-0.4,0.35,-1)` and `(-0.65,0.35,-1)` | Peak: 160 paper pieces each, amber/pink and cyan/cream. Lifetime 4–7 s, drift toward the pool-side lawn. Use the existing square confetti texture. |
| FX09 / confetti | One last party popper at the left patio edge | `(-6.8,1.25,0.6)` | Normalize `(0.25,0.8,-0.6)` | Peak: 100 pieces, cream/red; lifetime 3–5 s. Optional on low settings. Keeps the confetti composition from living only on the right. |
| FX10 / dry ice | Cheap fog machine tucked behind the left amp/cooler, fog crawling around the drum pallets | Start volume centre `(-1.6,0.55,4.7)` | Box `5.8 × 0.15 × 3.6 m`; slow horizontal drift; no jet | Mellow/bridge low-fog envelope; 0–6 particles/s, 5–8 s life. Thin enough to see the deck step and foot positions. Intense passages fade it down. |
| FX11 / dust | Foot traffic and warm air catching the worklights | Volume centre `(-1.5,2.3,-4)` | Box `11 × 4 × 13 m`, centred there; lit alpha | 10 particles/s, 6–10 s life. Subtle in the wide, visible only near beams. No full-yard fog blanket. |
| FX12–15 / fireworks | Distant improvised celebration beyond the house and street | Burst anchors `(-13,20,27)`, `(-4,24,31)`, `(7,22,29)`, `(16,26,34)` | Spherical star bursts; art radius about 4–6 m | Lift: first two anchors, staggered 0.0/0.5 s; peak: all four, staggered 0.0/0.35/0.75/1.1 s. Gold, pink, aqua, warm white. These are burst points, not floor launchers. |

The sky bursts sit beyond the house roof and stay visually separate from roof extras. No firework emitter lives under the pergola. A small dark crate can suggest the fireworks beyond the street, but modelling visible launch mechanics is unnecessary.

The four tiki torches at the P01–P04 coordinates in `LIGHTING.md` use a small emissive flame-shaped mesh or a single low-rate flame system each, capped at 0.25 m above the bowl. Their ordinary, slow flicker never triggers a bonus event. Their four existing P lights provide all illumination. The decorative torch flames are separate from FX01/02's short gag bursts.

## Particle and light ceilings

These are proposed per-venue caps, below the current arena pools; retain the engine's existing blend/simulation choices instead of adding custom compute work.

| Family | Systems | Max live particles / system | Total reserved |
|---|---:|---:|---:|
| Gag flame particles | 2 | 120 | 240 |
| Gag embers | 2 | 60 | 120 |
| CO2 | 2 | 120 | 240 |
| Sparks | 2 | 180 | 360 |
| Confetti | 3 | 360 | 1,080 |
| Dry ice | 1 | 60 | 60 |
| Dust | 1 | 140 | 140 |
| Firework stars | 4 | 240 | 960 |
| Optional torch flame particles | 4 | 20 | 80 |
| **Maximum reserved** | **21 particle systems** | | **3,280 particles** |

The flame core can reuse the existing emissive primitive and is not a particle pool. Most pools are empty outside their events. If torches use geometry, there are 17 particle systems and 3,200 reserved particles. Frame cost must still be measured tomorrow: alpha overdraw and additional feed views matter even with small pools.

At most four sky shells are active. Re-triggering an occupied fireworks slot skips that shell rather than accumulating unbounded bursts. Confetti emission is capped by its pools and the big-moment scheduling below. Sparks/fireworks stay additive and use the current compute path where supported; CO2, confetti, dry ice and dust keep the current CPU alpha path. No new particle lighting; total local light ceiling remains **32 including F01/F02**, plus one moon.

## Musical escalation

| Phase | Response |
|---|---|
| Intro / mellow | Low dust; thin low fog around pallets; steady torches. Pool and practical lighting introduce the yard. No fireworks. |
| Verse / normal | Dry ice fades down slightly; drum-triggered lighting supplies motion. Effects do not fire on every drum note. |
| Lift | FX03/04 plumes, a restrained blinder swell, optional two distant fireworks using the existing outdoor lift semantics. No confetti or flame gag. |
| Peak / finale | Plumes + short outer sparks + roof confetti + two flame gags + four staggered sky bursts. The director favours C02 or C01 for the reveal, then C07 for the drummer. |
| `[bonusfx]` between peaks | Flame gag only, with amber response in F01/F02 and existing show colour coupling. Do not reinterpret RB2 post-processing notes 96–110 as pyro. |
| Miss / reduced hype | Existing rig dimming and crowd response carry it. Do not extinguish the whole yard or fire a comic failure explosion. |

Preserve current lift/peak selection and deduplication: the documented show keeps lifts at least 12 s apart and peaks at least 3 s apart, with separate 45 s throttling for certain player-earned peaks. This package does not invent a second score/streak rule. For the backyard's expensive combined salvo, apply a proposed **12 s confetti/fireworks replay cooldown** after an executed peak; during that interval an additional eligible peak can keep its camera and modest lighting accent, without another full paper/sky load. If the new framework has no per-family cooldown, retain the existing bounded pools and make this an explicit follow-up instead of pretending the feature exists.

## Settings and integration limits

**No strobes or flashes:** ease the F light envelope over at least 0.6 s; lower flame/spark brightness and counts, keep torches steady, omit sudden additive firework bursts. Retain slow confetti, reduced plume and dry-ice movement. The existing setting already softens flames/sparks; disabling firework flashes is a proposed venue-specific extension that must be wired and reviewed. No camera shake spike should be introduced for this mode.

**Stage lights off:** no triggered flames, sparks, fireworks or FX lights; no accent-induced shake. Ambient dust can remain at half rate, with no lit beam to reveal it; torches may retain static emissive geometry. If the eventual game semantics keep effects independent from the lighting setting, resolve that explicitly before scene integration.

**Venue off / Band only / low settings:** venue teardown must remove every emitter and light. For Band only, suppress crowd-area dust and roof-confetti sources if their dressing is absent. First performance reduction is optional torch particles and FX09, then halve confetti and firework stars; do not erase the pool, drummer key or all crowd reactions to save an effect budget.

Current `StageFx::Build` and `Fireworks` use hard-coded arena coordinates, a festival-only gate, and internally generated flame lights. Tomorrow's scene adapter needs per-venue emitter transforms/regions, an outdoor flag, this small-yard count/height budget, and binding to F01/F02. The models and written placements do not implement those capabilities. Neither sparks nor particles should collide with or modify the new scene; these are visual stage effects, with static mess already authored in the set.

**Pending runtime review:** verify plumes stay outside the five musician silhouettes; roof confetti does not obscure C07/C10; the flame gags do not engulf imported furniture; fireworks clear the house; no-flash mode has no abrupt white additive burst; room changes leave zero live emitters. No game/editor/build was run for this preparation pass.
