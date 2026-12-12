$input v_texcoord0

// Generated from Assets/ShaderGraphs/Venue/GravityLens.shadergraph by the shader graph compiler: edit the graph, not this file.
// A full-screen pass (with the engine's Post/Fullscreen.vert) on the HDR scene before tonemapping,
// or on the display image after it (the graph's Injection setting).
#define SG_TARGET_POST 1

#include "Common.sh"
#include "ShaderGraph/SGLib.sh"

SAMPLER2D(s_sgSceneColor, 6);
SAMPLER2D(s_sgSceneDepth, 7);
uniform vec4 u_sgPostProjection;   // x P[2][2], y P[3][2], z 1 = orthographic, w 1 = depth range -1..1
uniform vec4 u_sgPostProjection2;  // x P[0][0], y P[1][1], z far distance (sky)
uniform mat4 u_sgPostInvView;      // the camera's view -> world (full-screen views are orthographic)

vec3 sgSceneColor(vec2 _uv)
{
	return texture2DLod(s_sgSceneColor, _uv, 0.0).rgb;
}

// Linear view depth (distance along the view) of the opaque scene under a screen UV.
float sgSceneDepth(vec2 _uv)
{
	float raw = texture2DLod(s_sgSceneDepth, _uv, 0.0).r;
	if (raw >= 0.99999)
	{
		return u_sgPostProjection2.z;
	}
	float ndc = u_sgPostProjection.w > 0.5 ? raw * 2.0 - 1.0 : raw;
	if (u_sgPostProjection.z > 0.5)
	{
		return (ndc - u_sgPostProjection.y) / u_sgPostProjection.x;
	}
	return u_sgPostProjection.y / (ndc - u_sgPostProjection.x);
}

// The view-space position of the scene under a screen UV (top-left origin).
vec3 sgViewPosition(vec2 _uv)
{
	vec2 ndc = vec2(_uv.x * 2.0 - 1.0, 1.0 - _uv.y * 2.0);
	vec2 scale = vec2(1.0 / u_sgPostProjection2.x, 1.0 / u_sgPostProjection2.y);
	float viewZ = sgSceneDepth(_uv);
	return u_sgPostProjection.z > 0.5 ? vec3(ndc * scale, viewZ) : vec3(ndc * scale * viewZ, viewZ);
}

// The scene's view-space normal, from one-pixel depth taps on the flatter side of each axis.
vec3 sgViewNormal(vec2 _uv)
{
	vec3 center = sgViewPosition(_uv);
	vec2 dx = vec2(u_viewTexel.x, 0.0);
	vec2 dy = vec2(0.0, u_viewTexel.y);
	vec3 left = sgViewPosition(_uv - dx);
	vec3 right = sgViewPosition(_uv + dx);
	vec3 up = sgViewPosition(_uv - dy);
	vec3 down = sgViewPosition(_uv + dy);
	vec3 stepX = abs(right.z - center.z) < abs(center.z - left.z) ? right - center : center - left;
	vec3 stepY = abs(down.z - center.z) < abs(center.z - up.z) ? down - center : center - up;
	vec3 normal = sgSafeNormalize(cross(stepX, stepY));
	return dot(normal, center) > 0.0 ? -normal : normal;
}

uniform vec4 u_sgParams[16];
// u_sgParams[0]: Mass (Vector 3)
// u_sgParams[1]: Radius (Float)
// u_sgParams[2]: Ripple (Float)
// u_sgParams[3]: Lens (Vector 3)
// u_sgParams[4]: Seconds (Float)
// u_sgParams[5]: Fall (Vector 3)
// u_sgParams[6]: Near (Vector 3)
// u_sgParams[7]: Pole (Vector 3)
// u_sgParams[8]: Centre (Vector 3)
// u_sgParams[9]: Axis (Vector 3)
// u_sgParams[10]: Disk (Vector 3)
// u_sgParams[11]: Sky (Vector 3)
// u_sgParams[12]: Light (Vector 3)

void sgCustom_GravityLens_16056(vec3 Mass, float Radius, float Ripple, vec3 Lens, float Seconds, vec3 Fall, vec3 Near, vec3 Pole, vec3 Centre, vec3 Axis, vec3 Disk, vec3 Sky, vec3 Light, vec2 UV, out vec3 Color)
{
// Gravity round a black hole (Drumsmith's VenueLens marker and the lens_ and cross_ story flags,
// Docs/Venue-Authoring.md). Two things in one pass over the picture.
//
// 1. The scene, bent. Mass: where the hole is from the camera (x right, y up, z ahead). Radius:
// how strongly the picture bends round it, in radians (the angle off the mass at which it is
// turned the most). Each pixel shows what the scene's picture has nearer the mass, so what stands
// beside the hole is drawn out into arcs; Ripple sends waves out from it. Lens: the tangent of
// half the view's height, its aspect, and how much wider than the view the scene's picture was
// taken (the camera's overscan: the bend has picture to draw on past the edges of the view; past
// the picture's own edge it is folded back on itself).
//
// 2. The hole itself, traced (Fall.y 1). Behind everything the scene draws there is a
// Schwarzschild black hole, its accretion disk and the night sky, worked out for each pixel by
// following its light back round the hole: nothing of it is a picture, so it has no edges and it
// is right from any distance. Lengths are in horizon radii. Fall.x: how far from the hole's
// centre the camera hangs (1: on the horizon). The camera is a hovering one: as it comes down the
// hole's black grows to half the sky at 1.5, and past that the sky is a circle behind it that
// closes to a point at the horizon, everything outside drawn into it. Fall.z: how far the light
// from outside is shifted to the red (0 none, 1 nearly gone). Axis: the disk's axis; Disk: its
// inner and outer edge and its heat; Light: its tint. Pole, Centre: the night sky's frame, the
// Milky Way round Pole and brightest toward Centre; Sky: how bright its stars and its Milky Way
// are. Near.x: metres; what is nearer the camera than this is left unbent by as much as Near.y.
vec3 mass = normalize(Mass + vec3(0.0, 0.0, 0.000001));
float tanHalf = Lens.x;
float aspect = Lens.y;
float zoom = max(Lens.z, 1.0);
vec2 ndc = vec2(UV.x * 2.0 - 1.0, 1.0 - UV.y * 2.0);
vec3 ray = normalize(vec3(ndc.x * tanHalf * aspect, ndc.y * tanHalf, 1.0));
// The angle a pixel covers (the stars are never smaller than one).
float pixel = 0.0012;
#if BGFX_SHADER_TYPE_FRAGMENT
pixel = length(dFdy(ray));
#endif
#ifdef SHADER_GRAPH_PREVIEW_SH
float farAway = 1000.0;
#else
float farAway = u_sgPostProjection2.z;
#endif
float cosT = clamp(dot(ray, mass), -1.0, 1.0);
float theta = acos(cosT);
vec3 across = ray - mass * cosT;
across = across / max(length(across), 0.00001);
vec3 around = cross(mass, across);
float e = max(Radius, 0.0001);
float core = 1.5625 * e * e;
float bends = step(0.0002, Radius);
// The nearer the mass, the further round it the light is carried.
float twist = bends * Ripple * 0.4 * e * e / (theta * theta + e * e);
vec3 toward = across * cos(twist) + around * sin(twist);
// Ripples going out from it. (None at the mass itself.)
float wave = bends * Ripple * e * 0.16 * sin(theta * 26.0 - Seconds * 9.0) * exp(-theta * 1.4) * theta * theta / (theta * theta + 2.0 * core);
float lensed = theta - bends * e * e * theta / (theta * theta + core) + wave;
vec3 bent = mass * cos(lensed) + toward * sin(lensed);
float ahead = max(bent.z, 0.0001);
vec2 p = vec2(bent.x / (ahead * tanHalf * aspect * zoom), bent.y / (ahead * tanHalf * zoom));
// Past the picture's edge: the picture folded back on itself (once).
vec2 folded = clamp(vec2_splat(1.0) - abs(vec2_splat(1.0) - abs(p)), vec2_splat(0.0), vec2_splat(1.0)) * sign(p);
vec2 at = clamp(vec2(folded.x * 0.5 + 0.5, 0.5 - folded.y * 0.5), vec2_splat(0.001), vec2_splat(0.999));
float depth = sgSceneDepth(at);
vec3 scene = sgSceneColor(at);
// What stands near the camera falls with it: it is not bent, and the bend shows nothing of it.
vec2 straight = vec2(0.5 + 0.5 * ndc.x / zoom, 0.5 - 0.5 * ndc.y / zoom);
float kept = step(0.001, Near.x) * clamp(Near.y, 0.0, 1.0);
float nearHere = kept * (1.0 - smoothstep(Near.x, Near.x * 1.3, sgSceneDepth(straight)));
float nearThere = kept * (1.0 - smoothstep(Near.x, Near.x * 1.3, depth));
// Where the scene has something standing (not its empty sky, nor what is behind the lens).
float solid = step(0.02, bent.z) * (1.0 - step(farAway * 0.97, depth)) * (1.0 - nearThere);
scene = scene * (1.0 - nearThere);
vec3 back = vec3_splat(0.0);
if (Fall.y > 0.5 && solid * (1.0 - nearHere) < 0.999 && nearHere < 0.999)
{
    float dist = max(Fall.x, 1.0004);
    // The ripples go through the sky as well.
    vec3 look = mass * cos(theta + wave) + across * sin(theta + wave);
    vec3 away = -mass;
    // A hovering camera's directions, in the hole's own: everything but straight out leans over
    // toward the horizon's own plane as the camera comes down to it.
    float lapse = sqrt(1.0 - 1.0 / dist);
    float radial = dot(look, away);
    vec3 v = normalize(away * (radial * lapse) + (look - away * radial));
    vec3 x = away * dist;
    vec3 spin = normalize(Axis + vec3(0.0, 0.00001, 0.0));
    vec3 turn = cross(x, v);
    float h2 = dot(turn, turn);
    float inner = Disk.x;
    float outer = Disk.y;
    float leave = max(max(dist * 1.25, outer * 1.1), 9.0);
    // A frame in the disk's plane to turn its gas in.
    vec3 planeA = normalize(cross(spin, away) + spin.yzx * 0.0001);
    vec3 planeB = cross(spin, planeA);
    // Seen from close by, the light from outside piles up (a little of it: the rest is the story's).
    float nearer = min(1.0 / max(lapse, 0.3), 1.2) * (1.0 - 0.55 * clamp(Fall.z, 0.0, 1.0));
    // From far off it is the picture of a hole: one side white hot. Close to, that side is most
    // of the sky, and is held back to what the eye can read.
    float close = 1.0 - smoothstep(4.0, 8.0, dist);
    float fate = 0.0;
    float grain = sgHash21(UV * 937.0 + vec2_splat(fract(Seconds * 7.3) * 11.0));
    float through = 1.0;
    float gone = 0.0;
    for (int k = 0; k < 150; k++)
    {
        float r2 = dot(x, x);
        float r = sqrt(r2);
        if (r < 1.0)
        {
            fate = 2.0;
            break;
        }
        float dl = r * (mix(0.05, 0.12, smoothstep(1.6, 4.0, r)) + 0.05 * smoothstep(5.0, 9.0, r));
        // (Shorter steps where the gas is, and each pixel's a little out of step with the next: grain, not bands.)
        float height = abs(dot(x, spin));
        float gassy = step(height, 0.12 + 0.08 * r) * step(inner * 0.8, r) * step(r, outer * 1.1);
        dl = dl * mix(1.0, 0.3, gassy);
        // (Kick, drift, kick: the edge of the black lands where it should.)
        vec3 vh = v + x * (-0.75 * h2 / (r2 * r2 * r) * dl);
        vec3 x2 = x + vh * dl;
        float n2 = dot(x2, x2);
        vec3 v2 = vh + x2 * (-0.75 * h2 / (n2 * n2 * sqrt(n2)) * dl);
        // The disk. Its body is a sheet in its plane, drawn where the light crosses it; over
        // and under that, thin gas in streams with clear space between them.
        float y0 = dot(x, spin);
        float y1 = dot(x2, spin);
        float crosses = step(y0 * y1, 0.0);
        float t = crosses > 0.5 ? y0 / (y0 - y1 + 0.0000001) : 0.5;
        vec3 s = x + (x2 - x) * t;
        float lift = dot(s, spin);
        vec3 level = s - spin * lift;
        float rho = length(level);
        float thick = 0.03 + 0.02 * rho;
        float off = abs(lift) / thick;
        gone += dl;
        if (through > 0.004 && rho > inner && rho < outer && (crosses > 0.5 || off < 3.5))
        {
            float phi = atan2(dot(level, planeB), dot(level, planeA));
            float omega = 0.353 / (rho * sqrt(rho) + 0.25);
            float logR = log(rho * 2.0);
            float rim = 1.0 - smoothstep(0.6 * outer, outer, rho);
            // The gas goes round at a good part of the speed of light: what comes toward the
            // camera is brighter and whiter, what goes away dimmer and redder; and all of it
            // redder the deeper it sits.
            vec3 going = normalize(cross(level, spin));
            vec3 way = normalize(v2);
            float beta = min(sqrt(0.5 / max(rho - 1.0, 0.08)), 0.9);
            // (Less of that than there would be: at full strength the near side is one white glare.)
            float shift = pow(sqrt(1.0 - beta * beta) / (1.0 + beta * dot(going, way)), mix(1.0, 0.55, close)) * sqrt(1.0 - 1.0 / rho) * nearer;
            float flux = pow(2.5 / rho, 3.0) * max(0.0, 1.0 - sqrt(inner / rho));
            float warmth = pow(flux, 0.25) * shift;
            vec3 hue = mix(vec3(0.88, 0.10, 0.022), vec3(1.0, 0.45, 0.16), smoothstep(0.18, 0.59, warmth));
            hue = mix(hue, vec3(1.0, 0.88, 0.67), smoothstep(0.48, 0.87, warmth));
            float density = 0.0;
            float shown = 0.0;
            if (crosses > 0.5)
            {
                // How much of the sheet a pixel covers where the light meets it: grain finer than that is left out.
                float covers = pixel * gone / max(abs(dot(way, spin)), 0.03);
                float fine = 1.0 / (1.0 + covers * covers * 220.0);
                float finer = 1.0 / (1.0 + covers * covers * 1400.0);
                // Two patterns, each fading in and out as the other takes over, so the gas turning
                // faster further in never winds its filaments up into noise.
                for (int layer = 0; layer < 2; layer++)
                {
                    float age = fract(Seconds / 18.0 + 0.5 * float(layer));
                    float where = phi + 18.0 * omega * (age - 0.5) * 18.0 + float(layer) * 2.7;
                    vec2 orbit = vec2(cos(where), sin(where));
                    vec2 flow = vec2(rho * 1.7 + 1.7 * orbit.y, 4.1 * orbit.x + 2.6 * orbit.y + logR);
                    float eddy = sgGradientNoise(flow, 1.0);
                    vec2 stream = vec2(rho * 4.2 + 1.8 * eddy + 0.45 * orbit.x, 3.0 * orbit.y - orbit.x + logR);
                    float body = sgGradientNoise(stream, 1.0);
                    float filament = mix(0.5, sgValueNoise(stream * vec2(2.0, 1.3) + vec2(body, eddy), 1.0), fine);
                    float grit = mix(0.5, sgValueNoise(stream * vec2(4.1, 5.3) + vec2_splat(filament), 1.0), finer);
                    float strands = mix(0.5, 0.5 + 0.5 * sin(12.4 * rho + 5.0 * eddy + 3.0 * body), fine);
                    float knot = 0.84 + 0.52 * pow(max(0.0, cos(3.0 * where + logR * 2.3 + 1.8 * eddy)), 3.0);
                    density += (0.5 - 0.5 * cos(6.2831853 * age)) * knot * (0.12 + 0.48 * body + 0.34 * filament + 0.32 * strands * strands
                        + 1.5 * pow(max(0.0, filament * (0.6 + grit)), 3.0));
                }
                // (It thins out to nothing at its outer edge: the far side shows through there.)
                shown = rim * clamp(0.5 + 0.7 * density, 0.0, 1.0);
            }
            else
            {
                // The streams over it: carried round with the gas below, slower to change.
                float where = phi + 4.0 * omega * Seconds;
                vec2 orbit = vec2(cos(where), sin(where));
                float wisps = sgGradientNoise(vec2(rho * 2.6 + 1.4 * orbit.y + 0.5 * lift / thick, 3.3 * orbit.x + 2.1 * orbit.y + logR), 1.0);
                float curl = sgGradientNoise(vec2(rho * 6.5 + 2.0 * wisps + orbit.x, 5.0 * orbit.y - 2.0 * orbit.x + 0.9 * lift / thick), 1.0);
                density = smoothstep(0.52, 0.82, 0.6 * wisps + 0.55 * curl);
                // (They stand a good deal higher near the hole than out at the rim: from far off the disk is a blade.)
                shown = 1.0 - exp(-0.5 * rim * rim * density * exp(-0.7 * off * off) * length(x2 - x) / thick);
                density = 0.2 + 0.5 * density;
            }
            // (Its brightest is held back: the side coming at the camera would be nothing but white.)
            float burn = 17.0 * flux * shift * shift * shift * max(density, 0.08);
            burn = burn * mix(2.6, 1.0, close) / (1.0 + mix(0.03, 0.12, close) * burn);
            back += hue * Light * (through * shown * Disk.z * burn);
            through *= 1.0 - shown;
        }
        x = x2;
        v = v2;
        if (r > leave && dot(x, v) > 0.0)
        {
            fate = 1.0;
            break;
        }
    }
    if (fate > 0.5 && fate < 1.5 && through > 0.004)
    {
        // The night sky where the light came from: stars, and the Milky Way round its pole.
        vec3 from = normalize(v);
        vec3 pole = normalize(Pole + vec3(0.0, 0.00001, 0.0));
        vec3 centre = normalize(Centre - pole * dot(Centre, pole) + pole.zxy * 0.00001);
        vec3 sky = vec3(dot(from, cross(pole, centre)), dot(from, pole), dot(from, centre));
        const float cells = 110.0;
        // (A star is far smaller than a cell: only the cells on this side of each wall can hold one that shows here.)
        vec3 cell = floor(sky * cells - vec3_splat(0.5));
        float size = max(0.9 * pixel, 0.0008);
        vec3 stars = vec3_splat(0.0);
        for (int cz = 0; cz <= 1; cz++)
        {
            for (int cy = 0; cy <= 1; cy++)
            {
                for (int cx = 0; cx <= 1; cx++)
                {
                    vec3 c = cell + vec3(float(cx), float(cy), float(cz));
                    vec3 h = fract((c + vec3_splat(11.0)) * vec3(0.1031, 0.1030, 0.0973));
                    h += vec3_splat(dot(h, h.yxz + vec3_splat(33.33)));
                    h = fract((h.xxy + h.yxx) * h.zyx);
                    if (h.z < 0.95) continue;
                    vec3 g = fract((c * 1.37 + vec3_splat(7.0)) * vec3(0.1031, 0.1030, 0.0973));
                    g += vec3_splat(dot(g, g.yxz + vec3_splat(33.33)));
                    g = fract((g.xxy + g.yxx) * g.zyx);
                    vec3 star = c + vec3_splat(0.1) + g * 0.8;
                    float reach = length(star);
                    if (abs(reach - cells) > 0.5) continue;
                    vec3 off = star / reach - sky;
                    float shape = exp(-0.5 * dot(off, off) / (size * size));
                    float power = min(0.012 * pow(max((1.0 - h.z) / 0.05, 0.00001), -0.65), 1.2);
                    float kind = fract(h.x * 13.7 + h.y * 7.3);
                    vec3 tint = mix(vec3(0.62, 0.74, 1.0), vec3(1.0, 0.97, 0.94), smoothstep(0.0, 0.25, kind));
                    tint = mix(tint, vec3(1.0, 0.86, 0.66), smoothstep(0.55, 0.8, kind));
                    tint = mix(tint, vec3(1.0, 0.66, 0.45), smoothstep(0.88, 1.0, kind));
                    stars += tint * (power * shape * (1.0 + 0.12 * sin(Seconds * (2.0 + 5.0 * h.x) + h.y * 40.0)));
                }
            }
        }
        float band = exp(-sky.y * sky.y * 16.0);
        float bulge = pow(clamp(sky.z * 0.5 + 0.5, 0.0, 1.0), 5.0);
        vec2 along = vec2(sky.x, sky.z);
        float clouds = sgGradientNoise(along * 3.1 + vec2(sky.y * 4.0, 0.7), 1.0);
        float knots = sgGradientNoise(along * 9.0 + vec2(1.3 + clouds * 1.5, sky.y * 14.0), 1.0);
        float lanes = sgGradientNoise(along * 6.0 + vec2(sky.y * 30.0 + clouds * 2.0, 4.1), 1.0);
        float dust = exp(-sky.y * sky.y * 150.0) * smoothstep(0.42, 0.68, lanes);
        vec3 milky = mix(vec3(0.78, 0.84, 1.0), vec3(1.0, 0.9, 0.75), bulge)
            * (band * (0.3 + 2.2 * bulge) * (0.2 + 1.3 * clouds * (0.5 + knots)) * (1.0 - 0.85 * dust));
        // (Close to the horizon the whole sky is in a small circle, and as bright as that makes it.)
        float piled = min(1.0 / max(lapse * lapse, 0.0001), 14.0);
        // (The Milky Way is there to see from far off too, as the Hall's own sky has it: NightSky.glsl,
        // which is this sky on a dome and has to be kept the same as it.)
        back += (stars * (70.0 * Sky.x * piled) + milky * (0.1 * Sky.y * max(piled, 4.0))) * (through * (1.0 - 0.55 * clamp(Fall.z, 0.0, 1.0)));
    }
    // The light from outside, shifted to the red as the camera falls away from it.
    float red = clamp(Fall.z, 0.0, 1.0);
    float shine = dot(back, vec3(0.2126, 0.7152, 0.0722));
    // (Through amber first, with its colours still in it; then all of it one deep red.)
    back = back * mix(vec3_splat(1.0), vec3(1.25, 0.6, 0.28), smoothstep(0.0, 0.5, red));
    back = mix(back, vec3(1.25, 0.2, 0.035) * shine, 0.92 * smoothstep(0.35, 1.0, red)) * (1.0 - 0.6 * red * red);
}
Color = scene + back * (1.0 - solid);
Color = mix(Color, sgSceneColor(straight), nearHere);
}


void main()
{
	vec4 sg_fragCoord = gl_FragCoord;
	vec2 sg_UV0 = v_texcoord0;

	// GravityLens #100
	vec3 n100_Color;
	sgCustom_GravityLens_16056(u_sgParams[0].xyz, u_sgParams[1].x, u_sgParams[2].x, u_sgParams[3].xyz, u_sgParams[4].x, u_sgParams[5].xyz, u_sgParams[6].xyz, u_sgParams[7].xyz, u_sgParams[8].xyz, u_sgParams[9].xyz, u_sgParams[10].xyz, u_sgParams[11].xyz, u_sgParams[12].xyz, sg_UV0, n100_Color);
	// Outputs
	vec3 sgOut_Color = n100_Color;

	gl_FragColor = vec4(sgOut_Color, 1.0);
}
