$input v_worldPos, v_normal, v_tangent, v_bitangent, v_texcoord0, v_viewPos, v_objectPos, v_objectNormal

// Generated from Assets/ShaderGraphs/Venue/UniverseBoundary.shadergraph by the shader graph compiler: edit the graph, not this file.

#include "Common.sh"
#include "Lighting.sh"
#include "Fog.sh"
#include "ShaderGraph/SGLib.sh"
#include "Dither.sh"

uniform vec4 u_drawParams; // x screen-door fade (Dither.sh), per draw

uniform vec4 u_sgParams[16];
// u_sgParams[0]: Exposure (Float)
// u_sgParams[1]: Sky (Float)
// u_sgParams[2]: Impact (Vector 3)
// u_sgParams[3]: Flight (Vector 3)

void sgCustom_UniverseBoundary_68165(float Exposure, float Sky, vec3 Impact, vec3 Flight, vec3 Local, vec3 WorldNormal, vec3 WorldPos, vec3 ToCamera, out vec3 Color)
{
// Logarithmic coordinates keep opening up detail around the impact pole.
float radius = length(Local);
vec3 q = Local / max(4.0, radius);
float zoom = log2(max(4.0, radius));
vec3 p = q * 2.7 + vec3(0.33, -0.56, 0.79) * zoom;
if (Sky > 0.5)
    p = q * 3.5 + vec3(5.3, 7.1, -2.4);
vec3 seed = p;
float pixel = 0.0;
#if BGFX_SHADER_TYPE_FRAGMENT
pixel = max(length(dFdx(p)), length(dFdy(p)));
#endif
float footprint = pixel;
float density = 0.0;
float region = 0.0;
float weight = 0.42;
float branch = 1.0;
for (int octave = 0; octave < 9; ++octave)
{
    ivec3 cell = ivec3(floor(p));
    vec3 t = fract(p);
    t = t * t * (vec3_splat(3.0) - 2.0 * t);

    // Hash absolute integer corners. Adjacent cells must sample exactly the same corner
    // values even when a GPU contracts floating-samplePos operations differently.
    uvec4 x = uvec4_splat(uint(cell.x)) + uvec4(0u, 1u, 0u, 1u);
    uvec4 y = uvec4_splat(uint(cell.y)) + uvec4(0u, 0u, 1u, 1u);
    uvec4 columns = (x * 1597334677u) ^ (y * 3812015801u);
    vec2 planes = vec2_splat(0.0);
    for (int plane = 0; plane < 2; ++plane)
    {
        uvec4 h = columns ^ uvec4_splat(uint(cell.z + plane) * 2798796415u);
        h = (h ^ (h >> 16u)) * 2146121005u;
        h = (h ^ (h >> 15u)) * 2221713035u;
        vec4 corners = vec4((h ^ (h >> 16u)) >> 8u) * (1.0 / 16777216.0);
        planes[plane] = mix(mix(corners.x, corners.y, t.x), mix(corners.z, corners.w, t.x), t.y);
    }
    float field = mix(planes.x, planes.y, t.z);
    float ridge = 1.0 - abs(2.0 * field - 1.0);
    float visible = 1.0 - smoothstep(0.24, 0.72, pixel);
    if (octave < 3)
        region += (field - 0.5) * weight * 2.4;
    density += weight * ridge * ridge * branch * visible;
    branch = mix(0.31, 1.0, ridge * ridge);

    p = vec3(dot(p, vec3(0.48, -0.80, 0.36)),
             dot(p, vec3(0.68, 0.60, 0.42)),
             dot(p, vec3(-0.55, 0.04, 0.83))) * 1.93 + vec3(0.71, 1.87, 4.13);
    p += vec3(0.9, -1.3, 0.4) * field;
    pixel *= 1.93;
    weight *= 0.76;
}

// Mirror and invert space in a lattice of spheres. Track the magnification
// to fade subpixel branches before they can shimmer in motion.
vec3 orbit = seed * 0.78 + vec3(0.12, 0.29, 0.76);
float width = footprint * 0.78;
float lace = 0.0;
float core = 0.0;
for (int i = 0; i < 10; ++i)
{
    orbit = 2.0 * fract(0.5 * orbit + 0.5) - 1.0;
    float r2 = dot(orbit, orbit);
    float scale = 1.38 / max(r2, 0.12);
    float d = abs(r2 - 0.69);
    float blur = 0.009 + width;
    float filament = 0.009 / (blur + d * d / blur);
    lace += filament * (1.0 - smoothstep(0.04, 0.36, width));
    core += 0.012 / (0.015 + r2 + width);
    orbit = orbit * scale + vec3(-0.43, 0.91, 0.26);
    width *= scale;
}

vec3 ice = vec3(0.14, 0.68, 1.5);
vec3 fire = vec3(1.9, 0.51, 0.13);
vec3 tint = mix(ice, fire, smoothstep(0.08, 0.34, region));
float cloud = smoothstep(0.21, 0.72, density);
vec3 gas = mix(vec3(0.042, 0.018, 0.14), tint * 0.42, cloud * cloud);
float rim = 1.0 - abs(dot(WorldNormal, ToCamera));

float glow = pow(max(0.0, rim), 3.0);
Color = vec3(0.002, 0.003, 0.012) + gas * (0.07 + cloud * 0.52)
      + tint * (lace * (0.14 + cloud) + core * core * 1.5)
      + (tint + vec3(0.32, 0.29, 0.36)) * glow * (0.32 + 1.3 * cloud + 2.0 * glow);
if (Sky > 0.5)
{
    Color = Color * 0.11 + vec3(0.001, 0.002, 0.006);
    // Two staggered populations of stars anchored to the celestial sphere.
    for (int layer = 0; layer < 2; ++layer)
    {
        vec3 samplePos = q * (layer == 0 ? 54.0 : 147.0);
        vec3 cell = fract(floor(samplePos) * vec3(0.1031, 0.1030, 0.0973));
        cell += vec3_splat(dot(cell, cell.yzx + 33.33));
        vec3 hash = fract((cell.xxy + cell.yxx) * cell.zyx);
        vec3 delta = fract(samplePos) - 0.15 - 0.7 * hash;
        float size = max(0.048, footprint * (layer == 0 ? 11.0 : 30.0));
        float star = exp(-dot(delta, delta) / (size * size));
        Color += mix(ice, vec3(1.4, 1.0, 0.74), hash.y) * star * (0.008 / (size * size));
    }
}
else if (dot(Flight, Flight) > 0.5)
{
    // The destination's local +Y faces back along the flight. Recover the
    // gap to its pole from the moving mesh, including after a song seek.
    float gap = dot(WorldPos - Impact, Flight) + Local.y;
    // Repeat the three budding arms at each scale, down to the pole.
    // The sine stays continuous across the atan seam.
    float radial = max(1.0, length(Local.xz));
    float stepIndex = log(radial / 9400.0) / log(0.64);
    float spiral = 3.0 * (atan2(Local.z, Local.x + 0.001) - 0.47 * stepIndex);
    float arms = 0.5 + 0.5 * cos(spiral);
    float veins = pow(arms, 8.0) + 0.38 * pow(0.5 + 0.5 * cos(3.0 * spiral), 12.0);
    veins *= (1.0 - smoothstep(0.06, 0.24, footprint)) * smoothstep(2.0, 12.0, radial);
    Color += ice * veins * (0.12 + 0.65 * lace + 0.22 * cloud);

    // About five seconds of warning. Keep the hot patch visible as the
    // viewing distance collapses, with the crest spreading across the surface.
    float approach = 1.0 - smoothstep(0.0, 3600.0, gap);
    Color *= 1.0 - 0.77 * approach;
    float pressure = 1.0 - smoothstep(0.0, 6100.0, gap);
    float front = 80.0 + 1350.0 * pressure * pressure;
    float ripple = abs(radius - front + (density - 0.4) * 150.0);
    float crest = exp(-ripple / 32.0) + 0.24 * exp(-ripple / 140.0);
    // Once the lens crosses the pole it sees the opposite wall for a few
    // frames during the CRT collapse. Carry the impact light into the interior.
    float interior = smoothstep(0.0, 12.0, -gap);
    float heat = pressure * mix(exp(-radius / (360.0 + 520.0 * pressure)), 1.0, interior);
    Color += pressure * crest * vec3(1.8, 0.62, 0.11) * (1.0 + lace * 3.0)
           + heat * (fire * (0.26 + 1.25 * lace + 1.05 * veins)
                     + vec3(0.75, 0.18, 0.025) * heat * heat);
}
Color *= Exposure;
}


void main()
{
	if (ditherDrops(u_drawParams.x, gl_FragCoord.xy))
	{
		discard;
	}
	vec4 sg_fragCoord = gl_FragCoord;
	bool sg_frontFacing = gl_FrontFacing;
	vec3 sg_PositionObject = v_objectPos;
	vec3 sg_PositionWorld = v_worldPos;
	vec3 sg_NormalWorld = sgSafeNormalize(v_normal);
	vec3 sg_CameraPosition = mul(u_invView, vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 sg_ViewDirectionWorld = sgSafeNormalize(sg_CameraPosition - v_worldPos);

	// UniverseBoundary #100
	vec3 n100_Color;
	sgCustom_UniverseBoundary_68165(u_sgParams[0].x, u_sgParams[1].x, u_sgParams[2].xyz, u_sgParams[3].xyz, sg_PositionObject, sg_NormalWorld, sg_PositionWorld, sg_ViewDirectionWorld, n100_Color);
	// Outputs
	vec3 sgOut_Color = n100_Color;
	float sgOut_Alpha = 1.0;
	float sgOut_AlphaClipThreshold = 0.5;

#if SG_ALPHA_CLIP
	if (sgOut_Alpha < sgOut_AlphaClipThreshold)
	{
		discard;
	}
#endif

	vec3 color = sgOut_Color;
#if SG_FOG
	// Opaque surfaces are fogged by the fog pass; transparent ones (drawn after it) fog themselves.
	vec3 cameraPos = mul(u_invView, vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 sunColor = u_lightParams.x > 0.5 ? directionalRadiance(0, v_worldPos) : vec3_splat(0.0);
	vec4 fog = fogForward(cameraPos, v_worldPos, sunColor, u_dirLightDirection[0].xyz);
	color = color * fog.a + fog.rgb;
#endif
	gl_FragColor = vec4(color, sgOut_Alpha);
}
