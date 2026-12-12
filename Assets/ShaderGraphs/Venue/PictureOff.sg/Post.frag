$input v_texcoord0

// Generated from Assets/ShaderGraphs/Venue/PictureOff.shadergraph by the shader graph compiler: edit the graph, not this file.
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
// u_sgParams[0]: Seconds (Float)

void sgCustom_PictureOff_62833(float Seconds, vec2 UV, out vec3 Color)
{
// A tube television switched off (Drumsmith's story flag tv_off, Docs/Venue-Authoring.md): the
// picture is squeezed to a bright line across the middle of the screen, the line draws in to a
// dot, and the dot dies away. Seconds: since the switch.
float t = max(Seconds, 0.0);
float aspect = u_viewTexel.y / max(u_viewTexel.x, 0.000001);
vec2 p = UV - vec2_splat(0.5);
float squash = smoothstep(0.0, 0.2, t);
float pinch = smoothstep(0.16, 0.5, t);
float high = 0.003 + 0.997 * pow(1.0 - squash, 2.6);
float wide = 0.006 + 0.994 * pow(1.0 - pinch, 2.2);
vec2 source = vec2(p.x / wide, p.y / high) + vec2_splat(0.5);
float inside = step(abs(p.x), 0.5 * wide) * step(abs(p.y), 0.5 * high);
vec3 picture = sgSceneColor(clamp(source, vec2_splat(0.0), vec2_splat(1.0)));
// Squeezed, all of its light is in the line: it burns out to white.
float luma = dot(picture, vec3(0.299, 0.587, 0.114));
vec3 burnt = vec3_splat(0.2 + 1.5 * luma);
picture = picture + (burnt - picture) * vec3_splat(squash);
picture = picture * vec3_splat(1.0 + 1.5 * squash);
// The phosphor's afterglow: along the line while there is one, then round the dot.
float gone = smoothstep(0.5, 1.7, t);
float along = smoothstep(0.5 * wide + 0.06, 0.5 * wide, abs(p.x));
float streak = squash * (1.0 - pinch) * along * exp(-abs(p.y) * 260.0);
float d = length(vec2(p.x * aspect, p.y));
float dot_ = pinch * (1.0 - gone) * (exp(-d * d / 0.00012) + 0.22 * exp(-d * 26.0));
vec3 glow = vec3(0.82, 0.9, 1.0) * vec3_splat(0.7 * streak + 1.6 * dot_);
Color = picture * vec3_splat(inside * (1.0 - smoothstep(0.42, 0.5, t))) + glow;
}


void main()
{
	vec4 sg_fragCoord = gl_FragCoord;
	vec2 sg_UV0 = v_texcoord0;

	// PictureOff #100
	vec3 n100_Color;
	sgCustom_PictureOff_62833(u_sgParams[0].x, sg_UV0, n100_Color);
	// Outputs
	vec3 sgOut_Color = n100_Color;

	gl_FragColor = vec4(sgOut_Color, 1.0);
}
