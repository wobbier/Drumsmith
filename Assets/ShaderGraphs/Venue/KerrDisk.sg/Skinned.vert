$input a_position, a_normal, a_texcoord0, a_tangent, a_bitangent, i_data0, i_data1, i_data2, i_data3, a_indices, a_weight
$output v_worldPos, v_normal, v_tangent, v_bitangent, v_texcoord0, v_viewPos, v_objectPos, v_objectNormal

// Generated from Assets/ShaderGraphs/Venue/KerrDisk.shadergraph by the shader graph compiler: edit the graph, not this file.
#define SG_TRANSPARENT 1
#define SG_SKINNED 1

#include "Common.sh"
#if SG_SKINNED
#include "Skinning.sh"
#endif
#include "ShaderGraph/SGLib.sh"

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
	// Instanced: the model matrix comes from the instance buffer (and the bone palette when skinned).
	mat4 sg_model = mtxFromCols(i_data0, i_data1, i_data2, i_data3);
#if SG_SKINNED
	sg_model = mul(sg_model, skinMatrix(a_indices, a_weight));
#endif
	mat3 sg_normalMatrix = cofactor(sg_model);


	// Outputs
	vec3 sgOut_PositionOffset = vec3(0.0, 0.0, 0.0);

	vec3 objectPos = a_position;
#if SG_OFFSET_WORLD
	vec3 worldPos = mul(sg_model, vec4(a_position, 1.0)).xyz + sgOut_PositionOffset;
#else
	objectPos += sgOut_PositionOffset;
	vec3 worldPos = mul(sg_model, vec4(objectPos, 1.0)).xyz;
#endif
	gl_Position = mul(u_viewProj, vec4(worldPos, 1.0));

	v_normal = mul(sg_normalMatrix, a_normal);
	v_tangent = mul(sg_model, vec4(a_tangent, 0.0)).xyz;
	v_bitangent = mul(sg_model, vec4(a_bitangent, 0.0)).xyz;
	v_worldPos = worldPos;
	v_viewPos = mul(u_view, vec4(worldPos, 1.0));
	v_texcoord0 = a_texcoord0;
	v_objectPos = objectPos;
	v_objectNormal = a_normal;
}
