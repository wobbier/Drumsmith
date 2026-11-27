$input v_worldPos, v_normal, v_tangent, v_bitangent, v_texcoord0, v_viewPos, v_objectPos, v_objectNormal

// Generated from Assets/ShaderGraphs/Venue/KerrDisk.shadergraph by the shader graph compiler: edit the graph, not this file.
#define SG_TRANSPARENT 1

#include "Common.sh"
#include "Lighting.sh"
#include "Fog.sh"
#include "ShaderGraph/SGLib.sh"
#include "Dither.sh"

uniform vec4 u_drawParams; // x screen-door fade (Dither.sh), per draw

uniform vec4 u_sgParams[16];

void sgCustom_ObserverScreen_35908(vec2 UV, vec3 View, out vec2 Screen, out float CosI, out float EyePhi)
{
vec2 plane = UV * 2.0 - 1.0;
// On a planar surface the ray slope varies linearly across each image axis.
// Recover the slope at its centre, including the current story scale.
vec3 eye = vec3(0.0, 0.0, 1.0);
#if BGFX_SHADER_TYPE_FRAGMENT
vec2 slope = View.xy / max(View.z, 0.001);
vec2 dx = dFdx(plane);
vec2 dy = dFdy(plane);
vec2 slopePerAxis = (dx * dFdx(slope) + dy * dFdy(slope)) / max(dx*dx + dy*dy, vec2_splat(1e-12));
eye = normalize(vec3(slope - plane * slopePerAxis, 1.0));
#endif
vec3 pole = normalize(vec3(-0.095, 1.0, 0.098));
vec3 east = normalize(cross(pole, eye));
vec3 north = cross(eye, east);
vec3 impact = vec3(plane * vec2(23.0, 13.0), 0.0);
Screen = vec2(dot(impact, east), dot(impact, north));
CosI = dot(eye, pole);
vec3 meridian = normalize(cross(vec3(1.0, 0.0, 0.0), pole));
EyePhi = atan2(dot(eye, cross(pole, meridian)), dot(eye, meridian));
}

void sgCustom_TraceThinDisk_57492(vec2 Screen, float CosI, float EyePhi, out vec4 Hit, out vec4 Behind, out float Coverage)
{
// Distant-observer Kerr screen in units of GM/c^2. Hit carries emission radius,
// azimuth and observed/emitted frequency. Escaping rays leave the venue stars visible.
const float spin = 0.72;
const float spin2 = spin * spin;
float sinI = sqrt(max(0.0, 1.0 - CosI * CosI));
float lambda = -Screen.x * sinI;
float carter = Screen.y * Screen.y + (Screen.x * Screen.x - spin2) * CosI * CosI;
float k = (lambda - spin) * (lambda - spin) + carter;
float c = spin2 - lambda * lambda - carter;
float impact = length(Screen);
Hit = vec4_splat(0.0);
Behind = vec4_splat(0.0);
Coverage = 0.0;
if (impact > 22.0) return;

// Position Verlet on the separated Mino-time equations, u=1/r and mu=cos(theta).
// The second-order form passes radial and polar turning points without sign tests.
float stepSize = 0.14 / max(impact, 2.5);
float h2 = stepSize * stepSize;
vec2 pos = vec2(0.0, CosI);
vec2 prev = pos - stepSize * vec2(1.0, Screen.y * sinI)
           + 0.5 * h2 * vec2(0.0, CosI * (c - 2.0 * spin2 * CosI * CosI));
float drag = 0.0;
for (int i = 0; i < 72; ++i)
{
    float u = pos.x;
    float mu = pos.y;
    vec2 accel = vec2(u * (c + u * (3.0 * k - 2.0 * spin2 * carter * u)),
                      mu * (c - 2.0 * spin2 * mu * mu));
    vec2 nextPos = 2.0 * pos - prev + h2 * accel;
    float delta = 1.0 - 2.0 * u + spin2 * u * u;
    float twist = stepSize * spin * u * (2.0 - lambda * u) / max(delta, 0.025);
    if ((mu >= 0.0) != (nextPos.y >= 0.0))
    {
        float t = mu / (mu - nextPos.y);
        float r = 1.0 / max(mix(u, nextPos.x, t), 0.0001);
        if (r > 3.30 && r < 20.0)
        {
            float r32 = r * sqrt(r);
            float shift = sqrt(max(0.0, r*r*r - 3.0*r*r + 2.0*spin*r32)) / (r32 + spin - lambda);
            // Meridian of the crossing, with the accumulated frame-dragging twist.
            float phase = (float(i) + t) * stepSize * impact;
            float across = sin(phase) * Screen.x / max(impact, 0.001);
            float along = sinI * cos(phase) - CosI * Screen.y * sin(phase) / max(impact, 0.001);
            // The outer rim becomes optically thin. Trace through it to the
            // next disk image, so the underside emerges continuously below the belt.
            float opacity = 1.0 - smoothstep(12.0, 20.0, r);
            vec4 sampleHit = vec4(r, EyePhi + atan2(across, along) - drag - t * twist, shift, opacity);
            Coverage += (1.0 - Coverage) * opacity;
            if (Hit.x > 0.0) { Behind = sampleHit; return; }
            Hit = sampleHit;
            if (opacity > 0.999) return;
        }
    }
    // Captured rays are opaque black. Include the horizon before the radial singularity.
    if (nextPos.x >= 1.0 / (1.0 + sqrt(1.0 - spin2))) { Coverage = 1.0; return; }
    if (nextPos.x <= 0.0) return;
    drag += twist;
    prev = pos;
    pos = nextPos;
}
// Sub-pixel, higher-order images accumulate along the critical curve.
Coverage = 1.0;
}

void sgCustom_DiskRadiance_40763(vec4 Hit, vec4 Behind, float Seconds, out vec3 Light)
{
Light = vec3_splat(0.0);
float transmission = 1.0;
for (int imageIndex = 0; imageIndex < 2; ++imageIndex)
{
    vec4 gas = imageIndex == 0 ? Hit : Behind;
    float r = gas.x;
    if (r <= 0.0) break;
    float omega = 1.0 / (r * sqrt(r) + 0.72);
    float logR = log(r);
    float density = 0.0;
    // Overlap two finite-lived turbulent patterns so differential rotation cannot
    // wind the filaments into subpixel noise over the length of a song.
    for (int layer = 0; layer < 2; ++layer)
    {
        float age = fract(Seconds / 18.0 + 0.5 * float(layer));
        float phi = gas.y - 12.0 * omega * (age - 0.5) * 18.0 + float(layer) * 2.7;
        vec2 orbit = vec2(cos(phi), sin(phi));
        // Sample along the orbit and across narrow radial bands. Domain warping
        // breaks the bands into braided filaments and intermittent bright knots.
        vec2 flow = vec2(r * 0.85 + 1.7 * orbit.y, 4.1 * orbit.x + 2.6 * orbit.y + logR);
        float eddy = sgGradientNoise(flow, 1.0);
        vec2 stream = vec2(r * 2.1 + 1.8 * eddy + 0.45 * orbit.x, 3.0 * orbit.y - orbit.x + logR);
        float body = sgGradientNoise(stream, 1.0);
        float filament = sgValueNoise(stream * vec2(2.0, 1.3) + vec2(body, eddy), 1.0);
        float grain = sgValueNoise(stream * vec2(4.1, 5.3) + filament, 1.0);
        float strands = 0.5 + 0.5 * sin(6.2 * r + 5.0 * eddy + 3.0 * body);
        float knot = 0.84 + 0.52 * pow(max(0.0, cos(3.0 * phi + logR * 2.3 + 1.8 * eddy)), 3.0);
        float weight = (0.5 - 0.5 * cos(6.2831853 * age)) * knot;
        density += weight * (0.12 + 0.48 * body + 0.34 * filament + 0.32 * strands * strands
                            + 1.5 * pow(max(0.0, filament * (0.6 + grain)), 3.0));
    }
    // Thin-disk dissipation with a stress-free inner edge. g^3 transports specific
    // intensity; observed temperature sets the cinematic visible-light palette.
    float flux = pow(5.0 / r, 3.0) * max(0.0, 1.0 - sqrt(3.30 / r));
    float temperature = pow(flux, 0.25) * gas.z;
    vec3 hue = mix(vec3(0.88, 0.10, 0.022), vec3(1.0, 0.45, 0.16), smoothstep(0.18, 0.59, temperature));
    hue = mix(hue, vec3(1.0, 0.88, 0.67), smoothstep(0.48, 0.87, temperature));
    Light += transmission * gas.w * hue * (17.0 * flux * gas.z * gas.z * gas.z * max(density, 0.08));
    transmission *= 1.0 - gas.w;
}
}


void main()
{
	if (ditherDrops(u_drawParams.x, gl_FragCoord.xy))
	{
		discard;
	}
	vec4 sg_fragCoord = gl_FragCoord;
	bool sg_frontFacing = gl_FrontFacing;
	vec2 sg_UV0 = v_texcoord0;
	vec3 sg_NormalWorld = sgSafeNormalize(v_normal);
	vec3 sg_TangentWorld = sgSafeNormalize(v_tangent);
	vec3 sg_BitangentWorld = sgSafeNormalize(v_bitangent);
	vec3 sg_CameraPosition = mul(u_invView, vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 sg_ViewDirectionWorld = sgSafeNormalize(sg_CameraPosition - v_worldPos);
	float sg_Time = u_time.y;
	float sg_DeltaTime = u_time.x;

	// ObserverScreen #4
	vec2 n4_Screen;
	float n4_CosI;
	float n4_EyePhi;
	sgCustom_ObserverScreen_35908(sg_UV0, sgWorldToTangent(sg_ViewDirectionWorld, sg_TangentWorld, sg_BitangentWorld, sg_NormalWorld), n4_Screen, n4_CosI, n4_EyePhi);
	// TraceThinDisk #5
	vec4 n5_Hit;
	vec4 n5_Behind;
	float n5_Coverage;
	sgCustom_TraceThinDisk_57492(n4_Screen, n4_CosI, n4_EyePhi, n5_Hit, n5_Behind, n5_Coverage);
	// DiskRadiance #6
	vec3 n6_Light;
	sgCustom_DiskRadiance_40763(n5_Hit, n5_Behind, sg_Time, n6_Light);
	// Outputs
	vec3 sgOut_Color = n6_Light;
	float sgOut_Alpha = n5_Coverage;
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
