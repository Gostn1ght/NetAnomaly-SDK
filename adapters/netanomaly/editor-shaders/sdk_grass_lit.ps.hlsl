// Static map editor only. Keep the original detail atlas and alpha cutoff.
#include "common.hlsli"

void main(p_bumped_new I, out f_editor_gbuffer O)
{
    const float4 base = tex2D(s_base, I.tcdh.xy);
    clip(base.a - def_aref);
    const float3 N = normalize(I.M1);
    // Neutral daylight in the editor; actual mapped weather when enabled.
    const float3 studio = normalize(mul((float3x3)m_V, float3(-0.45, 0.78, -0.35)));
    const float wrap = saturate(dot(N, studio) * .55 + .45);
    float3 lit = base.rgb * (.77 + .24 * wrap);
    if (is_lighting_enable.x >= 0.5)
    {
        const float3 outdoor = max(float3(.29, .29, .29), L_ambient.rgb +
            L_hemi_color.rgb * .58 + L_sun_color.rgb * saturate(dot(N, -L_sun_dir_e.xyz) * .58 + .28));
        lit = lerp(saturate(base.rgb * outdoor), fog_color.rgb,
            saturate(length(I.position.xyz) * fog_params.w + fog_params.x));
    }
    O.Color = float4(lit, base.a);
#ifndef FORWARD_ONLY
    O.Albedo = float4(base.rgb, def_gloss);
    O.Normal = float4(N, def_gloss);
    O.PointZ = float4(I.position.xyz, xmaterial);
#endif
}
