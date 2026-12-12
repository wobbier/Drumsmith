$input a_position, a_normal, a_texcoord0, a_tangent, a_bitangent, i_data0, i_data1, i_data2, i_data3, a_indices, a_weight
$output v_worldPos, v_normal, v_tangent, v_bitangent, v_texcoord0, v_viewPos, v_objectPos, v_objectNormal

// Generated from Assets/ShaderGraphs/Venue/NightSky.shadergraph by the shader graph compiler: edit the graph, not this file.
#define SG_SKINNED 1

#include "Common.sh"
#if SG_SKINNED
#include "Skinning.sh"
#endif
#include "ShaderGraph/SGLib.sh"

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
