//@ Graph PostProcess BeforeTonemap
//@ Vec3 Mass 0 0 1
//@ Float Radius 0.2 0 1.5
//@ Float Ripple 0.5 0 2
//@ Vec3 Lens 0.52 1.7778 1
//@ Float Seconds 0 0 600
// The colours parting round a black hole: the pass after GravityLens (Drumsmith's VenueLens
// marker, Docs/Venue-Authoring.md). Blue is bent a little more than red, so everything bright near
// the hole has a fringe, and the fringe breathes: rings of it go out from the hole with the
// lens's ripples. Mass, Radius, Ripple, Seconds: as the lens's. Lens: the tangent of half the
// view's height and its aspect. It moves the picture by a degree at most, so it needs no more
// picture than the view.
vec3 mass = normalize(Mass + vec3(0.0, 0.0, 0.000001));
vec2 ndc = vec2(UV.x * 2.0 - 1.0, 1.0 - UV.y * 2.0);
vec3 ray = normalize(vec3(ndc.x * Lens.x * Lens.y, ndc.y * Lens.x, 1.0));
float cosT = clamp(dot(ray, mass), -1.0, 1.0);
float theta = acos(cosT);
vec3 across = ray - mass * cosT;
across = across / max(length(across), 0.00001);
float e = max(Radius, 0.0001);
float core = 1.5625 * e * e;
// As far as the lens bends here, and its ripples' rings going out.
float bend = e * e * theta / (theta * theta + core);
float pulse = 0.5 + 0.5 * sin(theta * 26.0 - Seconds * 9.0);
float part = step(0.0002, Radius) * (0.07 * bend + Ripple * e * 0.05 * pulse * pulse * exp(-theta * 1.4) * theta * theta / (theta * theta + 2.0 * core));
Color = vec3_splat(0.0);
for (int i = 0; i < 3; i++)
{
    float beta = theta - part * (float(i) - 1.0);
    vec3 bent = mass * cos(beta) + across * sin(beta);
    float ahead = max(bent.z, 0.0001);
    vec2 at = clamp(vec2(0.5 + 0.5 * bent.x / (ahead * Lens.x * Lens.y), 0.5 - 0.5 * bent.y / (ahead * Lens.x)), vec2_splat(0.001), vec2_splat(0.999));
    vec3 tap = sgSceneColor(at);
    if (i == 0) Color.x = tap.x;
    else if (i == 1) Color.y = tap.y;
    else Color.z = tap.z;
}
