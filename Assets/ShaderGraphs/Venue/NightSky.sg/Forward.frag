$input v_worldPos, v_normal, v_tangent, v_bitangent, v_texcoord0, v_viewPos, v_objectPos, v_objectNormal

// Generated from Assets/ShaderGraphs/Venue/NightSky.shadergraph by the shader graph compiler: edit the graph, not this file.

#include "Common.sh"
#include "Lighting.sh"
#include "Fog.sh"
#include "ShaderGraph/SGLib.sh"
#include "Dither.sh"

uniform vec4 u_drawParams; // x screen-door fade (Dither.sh), per draw

uniform vec4 u_sgParams[16];
// u_sgParams[0]: Stars (Float)
// u_sgParams[1]: Milky (Float)

void sgCustom_NightSky_55445(float Stars, float Milky, vec2 UV, float Seconds, out vec3 Color)
{
// The night sky on a dome (Drumsmith's StoryEventHorizon: the Hall's own sky, before Contact's
// tremor swaps it for the traced hole's). It is the sky GravityLens.glsl draws where its light
// escapes, star for star, and has to be kept the same as it: the same stars in the same places and
// the same Milky Way, as bright as that pass has them from far off. The dome's UV is the sky's own
// frame (story_event_horizon_props.night_sky): UV.x the way round the Milky Way's pole from its
// bright centre, UV.y from the pole's far side (0) to the pole (1).
float lon = (UV.x - 0.5) * 6.2831853;
float lat = (UV.y - 0.5) * 3.14159265;
vec3 sky = vec3(cos(lat) * sin(lon), sin(lat), cos(lat) * cos(lon));
// The angle a pixel covers (the stars are never smaller than one).
float pixel = 0.0012;
#if BGFX_SHADER_TYPE_FRAGMENT
pixel = length(dFdy(sky));
#endif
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
Color = stars * (70.0 * Stars) + milky * (0.4 * Milky);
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
	float sg_Time = u_time.y;
	float sg_DeltaTime = u_time.x;

	// NightSky #100
	vec3 n100_Color;
	sgCustom_NightSky_55445(u_sgParams[0].x, u_sgParams[1].x, sg_UV0, sg_Time, n100_Color);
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
