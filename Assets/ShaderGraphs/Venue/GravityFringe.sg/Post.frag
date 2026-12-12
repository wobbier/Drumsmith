$input v_texcoord0

// Generated from Assets/ShaderGraphs/Venue/GravityFringe.shadergraph by the shader graph compiler: edit the graph, not this file.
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

void sgCustom_GravityFringe_74501(vec3 Mass, float Radius, float Ripple, vec3 Lens, float Seconds, vec2 UV, out vec3 Color)
{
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
}


void main()
{
	vec4 sg_fragCoord = gl_FragCoord;
	vec2 sg_UV0 = v_texcoord0;

	// GravityFringe #100
	vec3 n100_Color;
	sgCustom_GravityFringe_74501(u_sgParams[0].xyz, u_sgParams[1].x, u_sgParams[2].x, u_sgParams[3].xyz, u_sgParams[4].x, sg_UV0, n100_Color);
	// Outputs
	vec3 sgOut_Color = n100_Color;

	gl_FragColor = vec4(sgOut_Color, 1.0);
}
