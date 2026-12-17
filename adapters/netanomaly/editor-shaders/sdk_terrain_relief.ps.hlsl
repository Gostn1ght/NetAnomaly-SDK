// NetAnomaly SDK, DX9 preview of the installed map's material inputs.
#include "common.hlsli"

sampler2D s_mask;
sampler2D s_dt_r, s_dt_g, s_dt_b, s_dt_a;
sampler2D s_dn_r, s_dn_g, s_dn_b, s_dn_a;
sampler2D s_sdk_hr, s_sdk_hg, s_sdk_hb, s_sdk_ha;
uniform float4 sdk_terrain_preview;

float nearHeight(float layer, float2 uv)
{
    const float4 coord = float4(uv, 0, 0);
    if (layer < 0.5) return tex2Dlod(s_sdk_hr, coord).r;
    if (layer < 1.5) return tex2Dlod(s_sdk_hg, coord).r;
    if (layer < 2.5) return tex2Dlod(s_sdk_hb, coord).r;
    return tex2Dlod(s_sdk_ha, coord).r;
}

// Bounded relief: one dominant layer for the short POM ray, all four for
// blending. Fade out at the layer boundary, grazing limit and view distance.
float2 relief(float layer, float2 uv, float2 direction)
{
    const float invSteps = 1.0 / 6.0;
    float2 prevUv = uv;
    float depth = 0.0;
    float prior = 0.0;
    float error = nearHeight(layer, uv) - 1.0;
    [loop] for (int step = 0; step < 6; ++step)
    {
        if (error >= 0.0) break;
        prior = error;
        prevUv = uv;
        uv -= direction * invSteps;
        depth += invSteps;
        error = nearHeight(layer, uv) + depth - 1.0;
    }
    const float crossWeight = saturate(error / max(error - prior, 1e-5));
    return lerp(uv, prevUv, crossWeight);
}

void main(p_bumped_new I, out f_editor_gbuffer O)
{
    const float2 baseUv = I.tcdh.xy;
    const float4 base = tex2D(s_base, baseUv);
    const float2 uv = baseUv * max(abs(dt_params.xy), float2(1.0, 1.0));
    const float3 geomN = normalize(I.M1);
    float3 normal = geomN;
    float gloss = def_gloss;
    float3 color = base.rgb;
    if (sdk_terrain_preview.x < 0.5)
    {
        color *= 2.0 * tex2D(s_detail, uv).rgb;
    }
    else
    {
        const float4 splat = tex2D(s_mask, baseUv);
        const float sum = dot(splat, 1.0);
        const float4 original = sum > 1e-4 ? splat / max(sum, 1e-4) : float4(1, 0, 0, 0);

        // Derivatives must be evaluated before the variable-control-flow ray.
        cotangent_frame(I);
        const float3x3 tbn = float3x3(I.M1, I.M2, I.M3);
        const float3 eyeTangent = mul(-normalize(I.position.xyz), tbn);
        const float maxRG = max(original.r, original.g);
        const float maxBA = max(original.b, original.a);
        const float layer = maxRG >= maxBA ? (original.r >= original.g ? 0.0 : 1.0)
                                          : (original.b >= original.a ? 2.0 : 3.0);
        const float parallaxFade = saturate((20.0 - length(I.position.xyz)) * 0.125);
        const float dominance = saturate((max(maxRG, maxBA) - 0.55) * 2.5);
        const float2 derivativeX = ddx(uv);
        const float2 derivativeY = ddy(uv);
        float2 sampleUv = uv;
        const bool reliefOn = sdk_terrain_preview.x > 1.5 && sdk_terrain_preview.y > 0.5;
        [branch] if (reliefOn && parallaxFade > 0.0 && dominance > 0.0 && eyeTangent.z > 0.08 && sum > 1e-4)
        {
            const float2 shift = clamp(eyeTangent.xy / max(eyeTangent.z, 0.23) * 0.024, -0.07, 0.07)
                               * parallaxFade * dominance;
            sampleUv = relief(layer, uv, shift);
        }

        float4 w = original;
        float4 height = 1.0;
        [branch] if (reliefOn && parallaxFade > 0.0)
        {
            height = float4(tex2Dgrad(s_sdk_hr, sampleUv, derivativeX, derivativeY).r,
                            tex2Dgrad(s_sdk_hg, sampleUv, derivativeX, derivativeY).r,
                            tex2Dgrad(s_sdk_hb, sampleUv, derivativeX, derivativeY).r,
                            tex2Dgrad(s_sdk_ha, sampleUv, derivativeX, derivativeY).r);
            const float4 ranked = height + original;
            const float top = max(max(ranked.r, ranked.g), max(ranked.b, ranked.a));
            w = original * max(ranked - (top - 0.44), 0);
            w /= max(dot(w, 1.0), 1e-4);
        }
        const float3 detail = tex2Dgrad(s_dt_r, sampleUv, derivativeX, derivativeY).rgb * w.r +
                              tex2Dgrad(s_dt_g, sampleUv, derivativeX, derivativeY).rgb * w.g +
                              tex2Dgrad(s_dt_b, sampleUv, derivativeX, derivativeY).rgb * w.b +
                              tex2Dgrad(s_dt_a, sampleUv, derivativeX, derivativeY).rgb * w.a;
        const float4 bump = tex2Dgrad(s_dn_r, sampleUv, derivativeX, derivativeY) * w.r +
                            tex2Dgrad(s_dn_g, sampleUv, derivativeX, derivativeY) * w.g +
                            tex2Dgrad(s_dn_b, sampleUv, derivativeX, derivativeY) * w.b +
                            tex2Dgrad(s_dn_a, sampleUv, derivativeX, derivativeY) * w.a;
        float3 bumpTangent = 2.0 * bump.wzy - 1.0;
        bumpTangent.z = max(0.24, bumpTangent.z);
        normal = normalize(mul(tbn, bumpTangent));
        // A readable neutral-light preview when no game weather is active.
        const float3 keyLight = normalize(mul((float3x3)m_V, float3(-0.45, 0.78, -0.35)));
        const float reliefLighting = clamp(0.82 + dot(normal - 0.7 * geomN, keyLight) * 0.38, 0.53, 1.17);
        const float localAO = lerp(1.0, 0.90 + 0.1 * saturate(dot(height, w)), parallaxFade);
        color *= 2.0 * detail * (is_lighting_enable.x < 0.5 ? reliefLighting : 1.0) * localAO;
        gloss = saturate(bump.r) * 0.45;
    }

    O.Color = float4(saturate(color), base.a);
#ifndef FORWARD_ONLY
    O.Albedo = float4(O.Color.rgb, gloss);
    O.Normal = float4(normal, gloss);
    O.PointZ = float4(I.position.xyz, xmaterial);
#endif
    if (is_lighting_enable.x >= 0.5)
    {
        const float NdotL = saturate(dot(normal, -L_sun_dir_e));
        const float3 diffuse = max(float3(0.20, 0.20, 0.20), L_ambient + L_hemi_color * saturate(I.tcdh.z));
        O.Color.rgb *= diffuse + L_sun_color * (NdotL * saturate(I.tcdh.w * 2.0));
        O.Color = lerp(O.Color, fog_color, saturate(length(I.position.xyz) * fog_params.w + fog_params.x));
    }
}
