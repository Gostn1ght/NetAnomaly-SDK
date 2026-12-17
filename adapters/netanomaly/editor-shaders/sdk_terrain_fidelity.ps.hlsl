// NetAnomaly SDK: independent DX9 preview of the Lost Zone GAMMA terrain input.
#include "common.hlsli"

sampler2D s_mask;
sampler2D s_dt_r, s_dt_g, s_dt_b, s_dt_a;
sampler2D s_dn_r, s_dn_g, s_dn_b, s_dn_a;
sampler2D s_sdk_hr, s_sdk_hg, s_sdk_hb, s_sdk_ha;
uniform float4 sdk_terrain_preview;

struct LayerRay { float2 uv; float h; };

LayerRay traceLayer(sampler2D map, float2 uv, float2 dx, float2 dy, float2 stride, float stepDepth,
                    float mixWeight, float heightOffset, bool trace)
{
    LayerRay r;
    r.uv = uv;
    r.h = 0.0;
    if (mixWeight <= 0.0) return r;
    r.h = saturate(tex2Dgrad(map, uv, dx, dy).r + heightOffset);
    [branch] if (trace)
    {
        float depth = 0.0;
        float prevHeight = r.h;
        float prevError = 0.5 - r.h * mixWeight;
        float error = prevError;
        float2 prevUv = uv;
        // Explicit bound, with the original plane depth, blend weight and bias.
        [loop] for (int i = 0; i < 12; ++i)
        {
            prevHeight = r.h;
            prevError = error;
            prevUv = r.uv;
            r.uv -= stride;
            depth += stepDepth;
            r.h = saturate(tex2Dlod(map, float4(r.uv, 0.0, 0.0)).r + heightOffset);
            error = 0.5 - r.h * mixWeight - depth;
            if (error <= 0.0 || depth >= 0.5) break;
        }
        float t = saturate((-error) / max(prevError - error, 1e-5));
        r.uv = lerp(r.uv, prevUv, t);
        r.h = lerp(r.h, prevHeight, t);
    }
    return r;
}

void main(p_bumped_new I, out f_editor_gbuffer O)
{
    const float2 baseUv = I.tcdh.xy;
    const float4 base = tex2D(s_base, baseUv);
    const float3 N0 = normalize(I.M1);
    float3 N = N0;
    float gloss = def_gloss;
    float3 color = base.rgb;
    // Compiler only selects this shader when the actual authored scale exists.
    const float2 uv = baseUv * dt_params.xy;
    if (sdk_terrain_preview.x < 0.5)
        color *= 2.0 * tex2D(s_detail, uv).rgb;
    else
    {
        float4 w = tex2D(s_mask, baseUv);
        const float total = dot(w, 1.0);
        w = total > 1e-4 ? w / max(total, 1e-4) : float4(1, 0, 0, 0);
        // Depth range, slope bias, per-layer offsets and sample counts match
        // the active graphics_gamma.ltx preset; do not sharpen the raw splat.
        cotangent_frame(I);
        const float3x3 tangentToEye = float3x3(I.M1, I.M2, I.M3);
        const float3 eye = normalize(mul(-I.position.xyz, tangentToEye));
        const float fade = 1.0 - smoothstep(16.0, 20.0, I.position.z);
        const float depthStep = 0.5 / lerp(12.0, 3.0, saturate(abs(eye.z)));
        const float2 stride = depthStep * eye.xy / (abs(eye.z) + 0.41) * 0.04 * fade;
        const float2 uvDx = ddx(uv), uvDy = ddy(uv);
        const bool trace = sdk_terrain_preview.x > 1.5 && sdk_terrain_preview.y > 0.5 && I.position.z < 20.0 && total > 1e-4;

        LayerRay r = traceLayer(s_sdk_hr, uv, uvDx, uvDy, stride, depthStep, w.r, -0.07, trace);
        LayerRay g = traceLayer(s_sdk_hg, uv, uvDx, uvDy, stride, depthStep, w.g, -0.05, trace);
        LayerRay b = traceLayer(s_sdk_hb, uv, uvDx, uvDy, stride, depthStep, w.b, -0.13, trace);
        LayerRay a = traceLayer(s_sdk_ha, uv, uvDx, uvDy, stride, depthStep, w.a,  0.00, trace);

        const float4 h = float4(r.h, g.h, b.h, a.h);
        const float4 colorWeights = w * (0.875 + 0.125 * h * h);
        const float3 diffuse = tex2Dgrad(s_dt_r, r.uv, uvDx, uvDy).rgb * colorWeights.r +
                               tex2Dgrad(s_dt_g, g.uv, uvDx, uvDy).rgb * colorWeights.g +
                               tex2Dgrad(s_dt_b, b.uv, uvDx, uvDy).rgb * colorWeights.b +
                               tex2Dgrad(s_dt_a, a.uv, uvDx, uvDy).rgb * colorWeights.a;

        const float4 bump = tex2Dgrad(s_dn_r, r.uv, uvDx, uvDy) * w.r +
                            tex2Dgrad(s_dn_g, g.uv, uvDx, uvDy) * w.g +
                            tex2Dgrad(s_dn_b, b.uv, uvDx, uvDy) * w.b +
                            tex2Dgrad(s_dn_a, a.uv, uvDx, uvDy) * w.a;
        N = normalize(mul(tangentToEye, 2.0 * bump.wzy - 1.0));
        color *= diffuse * 2.0;
        gloss = bump.r;

        // Neutral directional light for editor-only views without active weather.
        if (is_lighting_enable.x < 0.5)
        {
            const float3 key = normalize(mul((float3x3)m_V, float3(-0.45, 0.78, -0.35)));
            const float shading = clamp(0.82 + dot(N - 0.70 * N0, key) * 0.38, 0.53, 1.17);
            color *= shading;
        }
    }

    O.Color = float4(saturate(color), base.a);
#ifndef FORWARD_ONLY
    O.Albedo = float4(O.Color.rgb, gloss);
    O.Normal = float4(N, gloss);
    O.PointZ = float4(I.position.xyz, xmaterial);
#endif
    if (is_lighting_enable.x >= 0.5)
    {
        const float3 sky = max(float3(0.2, 0.2, 0.2), L_ambient.rgb + L_hemi_color.rgb * saturate(I.tcdh.z));
        O.Color.rgb *= sky + L_sun_color.rgb * (saturate(dot(N, -L_sun_dir_e.xyz)) * saturate(I.tcdh.w * 2.0));
        O.Color = lerp(O.Color, fog_color, saturate(length(I.position.xyz) * fog_params.w + fog_params.x));
    }
}
