#pragma once
// Four channels share one unit of coverage. Never truncate independently:
// doing so loses coverage in low-opacity strokes and every smaller mip.
namespace TerrainWeights
{
	inline void Normalize(float w[4])
	{
		float sum = 0.f;
		for (int k = 0; k < 4; ++k)
		{
			if (!(w[k] > 0.f)) w[k] = 0.f;
			sum += w[k];
		}
		if (!(sum > 1e-10f))
		{
			w[0] = 1.f;
			w[1] = w[2] = w[3] = 0.f;
			return;
		}
		for (int k = 0; k < 4; ++k) w[k] /= sum;
	}

	inline void Pack(const float input[4], u8 result[4])
	{
		float v[4] = {input[0],input[1],input[2],input[3]};
		Normalize(v);
		int left = 255;
		for (int k = 0; k < 4; ++k)
		{
			const float scaled = std::clamp(v[k] * 255.f, 0.f, 255.f);
			result[k] = u8(std::min(int(scaled), left));
			left -= result[k];
			v[k] = scaled - result[k];
		}
		while (left-- > 0)
		{
			int best = 0;
			for (int k = 1; k < 4; ++k)
				if (v[k] > v[best]) best = k;
			++result[best];
			v[best] = -1.f;
		}
	}

	inline u32 Color(const float input[4])
	{
		u8 q[4];
		Pack(input, q);
		return color_rgba(q[0], q[1], q[2], q[3]);
	}

	inline float Tip(float d, float softness)
	{
		if (d > 1.f) return 0.f;
		const float soft = std::clamp(softness, 0.f, 1.f);
		const float core = 1.f - soft;
		if (d <= core) return 1.f;
		const float t = std::clamp((1.f - d) / std::max(soft, 1e-6f), 0.f, 1.f);
		return t * t * (3.f - 2.f * t);
	}
}
