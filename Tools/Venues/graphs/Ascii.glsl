//@ Graph PostProcess AfterTonemap
//@ Float Mix 1 0 1
//@ Float Rows 80 20 200
//@ Float Gain 1 0.2 4
//@ Float EdgeStep 0.2 0 1
//@ Float Backdrop 0.04 0 1
//@ Float Mono 0 0 1
//@ Color Tint 0.3 1 0.45
//@ Float Shuffle 0 0 100000
// The picture as text on a terminal: a venue whose VenueInfo.Picture is Ascii (Drumsmith,
// Docs/Venue-Authoring.md). The screen is a grid of character cells. Each cell shows one glyph of
// a 5x7 font, the denser the brighter the scene is under it, in the scene's colour there; a cell
// just outside something's silhouette (a step in depth) shows a line along the silhouette instead:
// | - / \.
// Mix: how much of the picture is text (0 the plain picture). Rows: about how many rows of text
// down the screen (a font pixel is a whole number of screen pixels, so it is the nearest that
// fits). Gain: the scene's brightness before a glyph is picked. EdgeStep: how big a step in depth
// draws an outline (0: none). Backdrop: how much of the plain picture is left behind the text.
// Mono / Tint: how far the text is all one colour, and the colour. Shuffle: a number that picks
// between each brightness's two glyphs anew whenever it changes (a few times a second: the text
// crawls).
vec2 texel = u_viewTexel.xy;
float px = max(1.0, floor(1.0 / (max(Rows, 1.0) * 8.0 * texel.y) + 0.5));
vec2 cell = vec2(6.0, 8.0) * px;
vec2 at = floor(UV / texel);
vec2 slot = floor(at / cell);
vec2 inside = at - slot * cell;
vec2 size = cell * texel;
vec2 centre = (slot + vec2_splat(0.5)) * size;
// The cell's light: its middle and its four quarters.
vec3 light = sgSceneColor(centre) * 0.4;
light += sgSceneColor(centre + size * vec2(-0.25, -0.25)) * 0.15;
light += sgSceneColor(centre + size * vec2(0.25, -0.25)) * 0.15;
light += sgSceneColor(centre + size * vec2(-0.25, 0.25)) * 0.15;
light += sgSceneColor(centre + size * vec2(0.25, 0.25)) * 0.15;
float luma = dot(light, vec3(0.299, 0.587, 0.114));
float level = clamp(floor(pow(clamp(luma * Gain, 0.0, 1.0), 0.8) * 10.0), 0.0, 9.0);
float pick = step(0.5, fract(sin(dot(slot, vec2(12.9898, 78.233)) + floor(Shuffle) * 1.37) * 43758.5453));
float code = level * 2.0 + pick;
// The outline: inverse depth is flat across a plane, so where it bends upward the cell is behind
// something beside it. The line runs across the way the depth falls.
float wC = 1.0 / max(sgSceneDepth(centre), 0.01);
float wL = 1.0 / max(sgSceneDepth(centre - vec2(size.x, 0.0)), 0.01);
float wR = 1.0 / max(sgSceneDepth(centre + vec2(size.x, 0.0)), 0.01);
float wU = 1.0 / max(sgSceneDepth(centre - vec2(0.0, size.y)), 0.01);
float wD = 1.0 / max(sgSceneDepth(centre + vec2(0.0, size.y)), 0.01);
float nearest = max(max(wL, wR), max(wU, wD));
float bend = max(max(wL + wR - 2.0 * wC, wU + wD - 2.0 * wC), 0.0) / nearest;
float outline = step(0.0001, EdgeStep) * step(max(EdgeStep, 0.0001), bend);
if (outline > 0.5)
{
    vec2 fall = vec2(abs(wR - wL), abs(wD - wU));
    if (fall.x > 2.4 * fall.y) code = 20.0;
    else if (fall.y > 2.4 * fall.x) code = 21.0;
    else code = (wR - wL) * (wD - wU) > 0.0 ? 22.0 : 23.0;
}
// The glyph's 35 dots: its top four rows in one number and its bottom three in another, five bits
// a row, the left column the high bit (written by Tools/Venues/ascii_glyphs.py).
float hi = 0.0;
float lo = 0.0;
// <glyphs>
if (code > 1.5 && code < 2.5) { hi = 0.0; lo = 4.0; }
else if (code > 2.5 && code < 3.5) { hi = 135168.0; lo = 0.0; }
else if (code > 3.5 && code < 4.5) { hi = 128.0; lo = 128.0; }
else if (code > 4.5 && code < 5.5) { hi = 14.0; lo = 0.0; }
else if (code > 5.5 && code < 6.5) { hi = 448.0; lo = 14336.0; }
else if (code > 6.5 && code < 7.5) { hi = 4255.0; lo = 4224.0; }
else if (code > 7.5 && code < 8.5) { hi = 464.0; lo = 16910.0; }
else if (code > 8.5 && code < 9.5) { hi = 69896.0; lo = 8322.0; }
else if (code > 9.5 && code < 10.5) { hi = 465.0; lo = 17966.0; }
else if (code > 10.5 && code < 11.5) { hi = 496.0; lo = 14398.0; }
else if (code > 11.5 && code < 12.5) { hi = 4782.0; lo = 21632.0; }
else if (code > 12.5 && code < 13.5) { hi = 984110.0; lo = 1086.0; }
else if (code > 13.5 && code < 14.5) { hi = 508430.0; lo = 1086.0; }
else if (code > 14.5 && code < 15.5) { hi = 1033153.0; lo = 1582.0; }
else if (code > 15.5 && code < 16.5) { hi = 476718.0; lo = 17966.0; }
else if (code > 16.5 && code < 17.5) { hi = 845892.0; lo = 8563.0; }
else if (code > 17.5 && code < 18.5) { hi = 338922.0; lo = 32074.0; }
else if (code > 18.5 && code < 19.5) { hi = 476917.0; lo = 24079.0; }
else if (code > 19.5 && code < 20.5) { hi = 135300.0; lo = 4228.0; }
else if (code > 20.5 && code < 21.5) { hi = 31.0; lo = 0.0; }
else if (code > 21.5 && code < 22.5) { hi = 33860.0; lo = 8720.0; }
else if (code > 22.5 && code < 23.5) { hi = 540932.0; lo = 2081.0; }
// </glyphs>
vec2 dot5 = floor(inside / px);
float on = 0.0;
if (dot5.x < 4.5 && dot5.y < 6.5)
{
    float bits = dot5.y < 3.5 ? hi : lo;
    float row = dot5.y < 3.5 ? 3.0 - dot5.y : 6.0 - dot5.y;
    on = mod(floor(bits / exp2(row * 5.0 + 4.0 - dot5.x)), 2.0);
}
float peak = max(max(light.x, light.y), max(light.z, 0.0001));
vec3 ink = mix(light / peak, Tint, Mono) * (0.35 + 0.65 * clamp(peak * Gain, 0.0, 1.0));
if (outline > 0.5) ink = mix(vec3_splat(0.85), Tint, Mono);
vec3 text = light * Backdrop + ink * on;
Color = mix(sgSceneColor(UV), text, clamp(Mix, 0.0, 1.0));
