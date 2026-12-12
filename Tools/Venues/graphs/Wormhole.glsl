//@ Float Pulse 0 0 4
//@ Color Flash 0.75 0.8 1.0
//@ Vec3 Arc 0 0 0
//@ Color Mist 0 0 0
//@ Float Veil 0 0 8
//@ Float Back 0 0 1000
// The stuff a wormhole is rolled out of (Drumsmith's StoryEventHorizon, Tools/Venues/
// story_event_horizon_beyond.py): dark indigo smoke that catches the light on each roll's lip.
// UV.x runs round a roll (whole numbers meet), UV.y from where it tucks under the roll before
// (0) to its lip (1). Far > 0: brighter the further along Axis from Origin, toward the far end,
// and lost in the far end's light by the time it gets there: it turns to Mist, the colour the
// far end's own glow has at its rim, so the tunnel has no end to see, only a light it goes into.
// Veil > 0 (the far end's glow): Mist where UV.y is 0, the cloud's own colour where it is 1.
// Back > 0: darker the further behind Origin, to black over Back metres (the way they came).
// Pulse, Flash and Arc: below.
float around = UV.x * 6.2831853;
vec2 ring = vec2(cos(around), sin(around));
float drift = Seconds * Swirl;
vec2 q = vec2(ring.x * 2.6 + UV.y * 2.3 + drift * 0.07, ring.y * 2.6 - UV.y * 1.9 - drift * 0.11);
float eddy = sgGradientNoise(q, 1.0);
vec2 s = vec2(ring.x * 5.6 + UV.y * 5.2 + eddy * 2.6 + drift * 0.13, ring.y * 5.6 - UV.y * 4.4 + eddy * 1.7);
float wisps = sgGradientNoise(s, 1.0);
float fine = sgValueNoise(s * vec2(2.3, 3.1) + vec2(wisps, eddy), 1.0);
float smoke = clamp(0.62 * wisps + 0.38 * fine + 0.5 * eddy - 0.28, 0.0, 1.0);
float lip = smoothstep(0.15, 1.0, UV.y);
float tone = clamp((0.05 + 0.95 * lip * lip) * (0.18 + 1.7 * smoke * smoke + 0.35 * smoke), 0.0, 1.0);
float along = dot(World - Origin, Axis) / max(Far, 0.001);
float ahead = step(0.0001, Far) * smoothstep(-0.25, 1.0, along);
vec3 hue = Deep + (Lip - Deep) * vec3_splat(tone);
Color = hue * vec3_splat(Glow * (0.25 + 0.75 * tone) * (1.0 + 2.4 * ahead * ahead));
// A stretch of the wall lit from inside (a VenueBeat drives Pulse: 0 at rest, 1 on the beat). Arc: the
// middle of the stretch round the roll and half its width, in turns of UV.x (no width: all the way round).
float apart = abs(fract(UV.x - Arc.x + 0.5) - 0.5);
float stretch = Arc.y > 0.0001 ? 1.0 - smoothstep(0.5 * Arc.y, Arc.y, apart) : 1.0;
// (Squared: bright on its beat and gone by the next, whatever is left of the move.)
Color = Color + Flash * vec3_splat(Pulse * abs(Pulse) * stretch * (0.04 + 1.5 * smoke * smoke + 0.9 * lip * lip * (0.3 + smoke)));
// Into the far end's light, and out of the dark behind.
float lost = step(0.0001, Far) * smoothstep(0.12, 0.95, along);
float veiled = step(0.0001, Veil) * pow(clamp(1.0 - UV.y, 0.0, 1.0), max(Veil, 0.0001));
Color = mix(Color, Mist * vec3_splat(1.0 + 0.25 * smoke), vec3_splat(max(lost * sqrt(lost), veiled)));
float gone = step(0.0001, Back) * clamp(-dot(World - Origin, Axis) / max(Back, 0.001), 0.0, 1.0);
Color = Color * vec3_splat((1.0 - gone) * (1.0 - gone));
