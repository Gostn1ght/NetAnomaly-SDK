#include "stdafx.h"
#include "TerrainData.h"
#include "TerrainWeights.h"
#include "../xrECore/Editor/ImageManager.h"

namespace
{
	constexpr u32 TERRAIN_VERSION = 1;

	enum ETerrainChunk : u32
	{
		chVersion = 0x0001,
		chParams = 0x0002,
		chHeights = 0x0003,
		chWeights = 0x0004,
		chLayers = 0x0005,
		chTileTextures = 0x0007,
		chLayerDetails = 0x0008, // optional detail refs; project version stays 1
		chGrass = 0x0006,	// optional for compatibility with existing v1 terrain projects
	};

	IC float lerpf(float a, float b, float t) { return a + (b - a) * t; }

	constexpr size_t MaxRef = 160;
	constexpr u32 MaxDetailSide = 4096;
	constexpr float DefaultHeightMeters = 0.02f;

	bool CanonicalTextureRef(const char* ref, xr_string& result)
	{
		if (!ref || !*ref || strlen(ref) > MaxRef) return false;
		result = ref;
		std::replace(result.begin(), result.end(), '/', '\\');
		if (result.size() >= 4 && _stricmp(result.c_str() + result.size() - 4, ".dds") == 0)
			result.resize(result.size() - 4);
		if (result.empty() || result.front() == '\\' || result.back() == '\\' ||
			result.find("..") != xr_string::npos) return false;
		size_t begin = 0;
		for (size_t i = 0; i <= result.size(); ++i)
		{
			if (i == result.size() || result[i] == '\\')
			{
				if (i == begin || result[begin] == ' ' || result[i - 1] == '.' || result[i - 1] == ' ')
					return false;
				const xr_string component = result.substr(begin, i - begin);
				const auto dot = component.find('.');
				const xr_string stem = component.substr(0, dot);
				if (!_stricmp(stem.c_str(), "con") || !_stricmp(stem.c_str(), "prn") ||
					!_stricmp(stem.c_str(), "aux") || !_stricmp(stem.c_str(), "nul") ||
					(stem.size() == 4 && stem[3] >= '0' && stem[3] <= '9' &&
						(!_strnicmp(stem.c_str(), "com", 3) || !_strnicmp(stem.c_str(), "lpt", 3)))) return false;
				begin = i + 1;
				continue;
			}
			const char c = result[i];
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
				c == '_' || c == '-' || c == '.' || c == ' ')) return false;
		}
		return true;
	}

	bool DetailTextureRef(const char* ref, xr_string& result)
	{
		if (!CanonicalTextureRef(ref, result)) return false;
		// X-Ray's paired _bump/_bump# files require shader-specific channel unpacking.
		return result.size() < 5 || _stricmp(result.c_str() + result.size() - 5, "_bump") != 0;
	}

	u32 ReadLE(const u8* p)
	{
		return u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24);
	}

	struct TerrainRGB
	{
		u32 r = 0, g = 0, b = 0;
		u32 Pack() const { return color_rgba(r, g, b, 255); }
	};

	TerrainRGB Decode565(u16 packed)
	{
		const auto r = (packed >> 11) & 31, g = (packed >> 5) & 63, b = packed & 31;
		return { u32((r << 3) | (r >> 2)), u32((g << 2) | (g >> 4)), u32((b << 3) | (b >> 2)) };
	}

	// Decode only the first mip of conventional 2D RGB/gray DDS. Explicitly
	// bounded: unsupported formats, cubes and short payloads return false
	// before allocating a pixel buffer. BC2/3 alpha is not used.
	bool DecodeDetailDDS(const u8* bytes, size_t count, bool grayscale, U32Vec& pixels, u32& width, u32& height)
	{
		if (count < 128 || ReadLE(bytes) != 0x20534444 || ReadLE(bytes + 4) != 124 ||
			ReadLE(bytes + 76) != 32 || (ReadLE(bytes + 8) & 0x1007) != 0x1007 ||
			ReadLE(bytes + 24) > 1 || ReadLE(bytes + 112) != 0) return false;
		const u32 w = ReadLE(bytes + 16), h = ReadLE(bytes + 12);
		if (!w || !h || w > MaxDetailSide || h > MaxDetailSide) return false;
		const u32 flags = ReadLE(bytes + 80);
		u32 fourcc = ReadLE(bytes + 84), depth = ReadLE(bytes + 88);
		u32 masks[3] = { ReadLE(bytes + 92), ReadLE(bytes + 96), ReadLE(bytes + 100) };
		u32 offset = 128;
		bool rgb = (flags & 0x40) != 0, grey = (flags & 0x20000) != 0;
		if (flags & 4)
		{
			rgb = grey = false;
			if (fourcc == 0x30315844) // DX10 extension, conventional 2D single texture
			{
				if (count < 148 || ReadLE(bytes + 132) != 3 || (ReadLE(bytes + 136) & 4) ||
					ReadLE(bytes + 140) != 1) return false;
				offset = 148;
				fourcc = 0;
				switch (ReadLE(bytes + 128))
				{
				case 28: case 29: // DXGI R8G8B8A8 UNORM / UNORM_SRGB
					rgb = true; depth = 32; masks[0] = 0xff; masks[1] = 0xff00; masks[2] = 0xff0000;
					break;
				case 87: case 91: // DXGI B8G8R8A8 UNORM / UNORM_SRGB
					rgb = true; depth = 32; masks[0] = 0xff0000; masks[1] = 0xff00; masks[2] = 0xff;
					break;
				case 61: grey = true; depth = 8; masks[0] = 0xff; break;
				case 71: case 72: fourcc = 0x31545844; break; // BC1
				case 74: case 75: fourcc = 0x33545844; break; // BC2
				case 77: case 78: fourcc = 0x35545844; break; // BC3
				default: return false;
				}
			}
		}
		else fourcc = 0;

		if (fourcc)
		{
			const bool bc1 = fourcc == 0x31545844;
			if (!bc1 && fourcc != 0x33545844 && fourcc != 0x35545844) return false;
			const u32 bytesPerBlock = bc1 ? 8 : 16;
			const u32 bw = (w + 3) / 4, bh = (h + 3) / 4;
			if (size_t(bw) * bh * bytesPerBlock > count - offset) return false;
			pixels.resize(size_t(w) * h);
			for (u32 by = 0; by < bh; ++by)
			for (u32 bx = 0; bx < bw; ++bx)
			{
				const u8* block = bytes + offset + (size_t(by) * bw + bx) * bytesPerBlock + (bc1 ? 0 : 8);
				const u32 ends = ReadLE(block), ids = ReadLE(block + 4);
				const auto a = Decode565(u16(ends)), b = Decode565(u16(ends >> 16));
				u32 colors[4] = { a.Pack(), b.Pack(), 0, 0 };
				if (bc1 && u16(ends) <= u16(ends >> 16))
				{
					colors[2] = TerrainRGB{ (a.r + b.r) / 2, (a.g + b.g) / 2, (a.b + b.b) / 2 }.Pack();
					colors[3] = color_rgba(0, 0, 0, 255);
				}
				else
				{
					colors[2] = TerrainRGB{ (2*a.r + b.r)/3, (2*a.g + b.g)/3, (2*a.b + b.b)/3 }.Pack();
					colors[3] = TerrainRGB{ (a.r + 2*b.r)/3, (a.g + 2*b.g)/3, (a.b + 2*b.b)/3 }.Pack();
				}
				for (u32 y = 0; y < 4 && by * 4 + y < h; ++y)
				for (u32 x = 0; x < 4 && bx * 4 + x < w; ++x)
					pixels[(size_t(by) * 4 + y) * w + bx * 4 + x] = colors[(ids >> (2 * (y * 4 + x))) & 3];
			}
		}
		else
		{
			// Pillow writes these three repeated legacy masks for L8; the single stored byte
			// still represents luminance. Do not accept packed luminance+alpha formats.
			const bool isL8 = masks[0] == 0xff ||
				(masks[0] == 0xff000000 && masks[1] == masks[0] && masks[2] == masks[0]);
			const bool useGrey = !rgb && grey && grayscale && depth == 8 && !(flags & 1) && isL8;
			if (!useGrey && (!rgb || (depth != 24 && depth != 32))) return false;
			u32 shifts[3] = {};
			if (!useGrey)
			{
				if ((masks[0] & masks[1]) || (masks[0] & masks[2]) || (masks[1] & masks[2])) return false;
				for (u32 ch = 0; ch < 3; ++ch)
				{
					u32 s = 0;
					while (s < depth && masks[ch] != (0xffu << s)) s += 8;
					if (s == depth) return false;
					shifts[ch] = s / 8;
				}
			}
			const u32 bpp = depth / 8, packedPitch = w * bpp;
			const u32 pitch = (ReadLE(bytes + 8) & 8) ? ReadLE(bytes + 20) : packedPitch;
			if (pitch < packedPitch || pitch > packedPitch + 4096 || size_t(pitch) * h > count - offset) return false;
			pixels.resize(size_t(w) * h);
			for (u32 y = 0; y < h; ++y)
			for (u32 x = 0; x < w; ++x)
			{
				const u8* p = bytes + offset + size_t(y) * pitch + x * bpp;
				pixels[size_t(y) * w + x] = useGrey ? color_rgba(p[0], p[0], p[0], 255) :
					color_rgba(p[shifts[0]], p[shifts[1]], p[shifts[2]], 255);
			}
		}
		width = w;
		height = h;
		return true;
	}

	bool SetDetailTexture(const char* ref, bool grayscale, xr_string& name, U32Vec& pixels, u32& width, u32& height)
	{
		if (!ref || !*ref)
		{
			name.clear();
			U32Vec().swap(pixels);
			width = height = 0;
			return true;
		}
		xr_string clean;
		if (!DetailTextureRef(ref, clean)) return false;
		string_path path{};
		FS.update_path(path, "$game_textures$", (clean + ".dds").c_str());
		if (!FS.TryLoad(path)) return false;
		const auto* file = FS.exist(path);
		if (!file || file->size_real < 128 || file->size_real > 112 * 1024 * 1024) return false;
		IReader* source = FS.r_open(path);
		if (!source) return false;
		U32Vec data;
		u32 w = 0, h = 0;
		const auto length = source->length();
		const bool valid = length >= 128 && length <= 112 * 1024 * 1024 &&
			DecodeDetailDDS(static_cast<const u8*>(source->pointer()), size_t(length), grayscale, data, w, h);
		FS.r_close(source);
		if (!valid) return false;
		if (grayscale)
		{
			// A conventional height map is a scalar, not a colour. Keep the CPU
			// sampler and the GPU's .r lookup equivalent even for RGB/BC storage.
			for (u32& pixel : data)
			{
				const u32 y = (54 * color_get_R(pixel) + 183 * color_get_G(pixel) + 19 * color_get_B(pixel) + 128) >> 8;
				pixel = color_rgba(y, y, y, 255);
			}
		}
		pixels.swap(data);
		name = clean;
		width = w;
		height = h;
		return true;
	}

	struct TerrainSample
	{
		u32 a, b, c, d;
		float x, y;
		float Component(u32 shift) const
		{
			const float top = lerpf(float((a >> shift) & 255), float((b >> shift) & 255), x);
			const float bot = lerpf(float((c >> shift) & 255), float((d >> shift) & 255), x);
			return lerpf(top, bot, y);
		}
	};

	TerrainSample TileSample(float x, float z, float tile, const U32Vec& pixels, u32 width, u32 height)
	{
		const float scale = tile >= 0.25f && tile <= 512.f ? tile : 8.f;
		const float u = x / scale, v = -z / scale;
		const float fx = (u - std::floor(u)) * width, fy = (v - std::floor(v)) * height;
		const u32 x0 = std::min(u32(fx), width - 1), y0 = std::min(u32(fy), height - 1);
		const u32 x1 = x0 + 1 == width ? 0 : x0 + 1, y1 = y0 + 1 == height ? 0 : y0 + 1;
		return { pixels[size_t(y0) * width + x0], pixels[size_t(y0) * width + x1],
			pixels[size_t(y1) * width + x0], pixels[size_t(y1) * width + x1], fx - x0, fy - y0 };
	}
}

bool STerrainLayer::SetTexture(const char* ref)
{
	if (!ref || !*ref)
	{
		Texture.clear();
		Width = Height = 0;
		U32Vec().swap(Pixels);
		return true;
	}
	if (strlen(ref) > 160 || ref[0] == '\\' || ref[0] == '/' || strstr(ref, "..") || strchr(ref, ':'))
		return false;
	u32 w = 0, h = 0;
	U32Vec loaded;
	if (!ImageLib.LoadTextureData(ref, loaded, w, h) || !w || !h || w > 8192 || h > 8192 ||
		loaded.size() != size_t(w) * h) return false;
	Pixels.swap(loaded);
	Width = w;
	Height = h;
	Texture = ref;
	return true;
}

bool STerrainLayer::IsDetailTextureRef(const char* ref)
{
	xr_string clean;
	return DetailTextureRef(ref, clean);
}

bool STerrainLayer::SetNormalTexture(const char* ref)
{
	return SetDetailTexture(ref, false, NormalTexture, NormalPixels, NormalWidth, NormalHeight);
}

bool STerrainLayer::SetHeightTexture(const char* ref)
{
	return SetDetailTexture(ref, true, HeightTexture, HeightPixels, HeightWidth, HeightHeight);
}

Fvector STerrainLayer::SampleNormal(float x, float z) const
{
	Fvector normal;
	const float strength = NormalStrength >= 0.f && NormalStrength <= 2.f ? NormalStrength : 1.f;
	if (!HasNormal() || strength == 0.f) return normal.set(0, 0, 1);
	const auto s = TileSample(x, z, TileMeters, NormalPixels, NormalWidth, NormalHeight);
	const auto unpack = [](float channel) { return (channel - 128.f) / (channel >= 128.f ? 127.f : 128.f); };
	normal.set(unpack(s.Component(16)) * strength, unpack(s.Component(8)) * strength,
		std::max(unpack(s.Component(0)), 0.f));
	const float len2 = normal.square_magnitude();
	if (!(len2 > 0.000001f)) return normal.set(0, 0, 1);
	return normal.mul(1.f / std::sqrt(len2));
}

float STerrainLayer::SampleHeight(float x, float z) const
{
	if (!HasHeight()) return 0.5f;
	const auto s = TileSample(x, z, TileMeters, HeightPixels, HeightWidth, HeightHeight);
	return s.Component(16) / 255.f;
}

u32 STerrainLayer::Sample(float x, float z) const
{
	if (Pixels.empty()) return PreviewColor;
	const auto s = TileSample(x, z, TileMeters, Pixels, Width, Height);
	return color_rgba(u32(s.Component(16) + 0.5f), u32(s.Component(8) + 0.5f), u32(s.Component(0) + 0.5f), 255);
}

CTerrainData::CTerrainData()
{
	Layers[0] = { "grass",  0xff4f6b2e };
	Layers[1] = { "earth",  0xff6b5a3e };
	Layers[2] = { "asphalt", 0xff505050 };
	Layers[3] = { "sand",   0xffa08c64 };
}

void CTerrainData::Create(u32 resolution, float size, float height)
{
	Resolution = std::clamp(resolution, MinResolution, MaxResolution);
	Size = std::max(size, 1.f);
	Heights.assign(Resolution * Resolution, height);
	Grass.assign(Resolution * Resolution, 0);
	Weights.assign(Resolution * Resolution * LayerCount, 0);

	for (u32 i = 0; i < Resolution * Resolution; ++i)
		Weights[i * LayerCount] = 255;
}

void CTerrainData::VertexPos(u32 x, u32 z, Fvector& out) const
{
	const float cell = CellSize();
	out.set(-HalfSize() + x * cell, H(x, z), -HalfSize() + z * cell);
}

bool CTerrainData::WorldToGrid(float wx, float wz, float& gx, float& gz) const
{
	const float cell = CellSize();
	gx = (wx + HalfSize()) / cell;
	gz = (wz + HalfSize()) / cell;
	return gx >= 0.f && gz >= 0.f && gx <= float(Resolution - 1) && gz <= float(Resolution - 1);
}

float CTerrainData::HeightAt(float wx, float wz) const
{
	float gx, gz;
	WorldToGrid(wx, wz, gx, gz);
	gx = std::clamp(gx, 0.f, float(Resolution - 1));
	gz = std::clamp(gz, 0.f, float(Resolution - 1));

	const u32 x0 = std::min(u32(gx), Resolution - 2);
	const u32 z0 = std::min(u32(gz), Resolution - 2);
	const float fx = gx - x0;
	const float fz = gz - z0;

	const float h0 = lerpf(H(x0, z0), H(x0 + 1, z0), fx);
	const float h1 = lerpf(H(x0, z0 + 1), H(x0 + 1, z0 + 1), fx);
	return lerpf(h0, h1, fz);
}

void CTerrainData::Normal(u32 x, u32 z, Fvector& out) const
{
	const u32 xl = x > 0 ? x - 1 : x;
	const u32 xr = x + 1 < Resolution ? x + 1 : x;
	const u32 zd = z > 0 ? z - 1 : z;
	const u32 zu = z + 1 < Resolution ? z + 1 : z;

	const float cell = CellSize();
	const float dx = (H(xr, z) - H(xl, z)) / (float(xr - xl) * cell);
	const float dz = (H(x, zu) - H(x, zd)) / (float(zu - zd) * cell);

	out.set(-dx, 1.f, -dz);
	out.normalize();
}

void CTerrainData::WeightsAt(float gx, float gz, float w[LayerCount]) const
{
	gx = std::clamp(gx, 0.f, float(Resolution - 1));
	gz = std::clamp(gz, 0.f, float(Resolution - 1));

	const u32 x0 = std::min(u32(gx), Resolution - 2);
	const u32 z0 = std::min(u32(gz), Resolution - 2);
	const float fx = gx - x0;
	const float fz = gz - z0;

	const u8* w00 = W(x0, z0);
	const u8* w10 = W(x0 + 1, z0);
	const u8* w01 = W(x0, z0 + 1);
	const u8* w11 = W(x0 + 1, z0 + 1);

	for (u32 l = 0; l < LayerCount; ++l)
		w[l] = lerpf(lerpf(w00[l], w10[l], fx), lerpf(w01[l], w11[l], fx), fz) / 255.f;
	TerrainWeights::Normalize(w);
}

void CTerrainData::BlendedColorAt(float gx, float gz, float rgb[3]) const
{
	float w[LayerCount];
	WeightsAt(gx, gz, w);

	float total = 0.f;
	rgb[0] = rgb[1] = rgb[2] = 0.f;
	for (u32 l = 0; l < LayerCount; ++l)
	{
		if (w[l] <= 0.f) continue;
		const u32 c = Layers[l].Sample(gx * CellSize(), gz * CellSize());
		rgb[0] += w[l] * color_get_R(c);
		rgb[1] += w[l] * color_get_G(c);
		rgb[2] += w[l] * color_get_B(c);
		total += w[l];
	}

	if (total > EPS)
	{
		rgb[0] /= total;
		rgb[1] /= total;
		rgb[2] /= total;
	}
}

u32 CTerrainData::BlendedColor(u32 x, u32 z) const
{
	float rgb[3];
	BlendedColorAt(float(x), float(z), rgb);
	return color_rgba(u32(rgb[0]), u32(rgb[1]), u32(rgb[2]), 255);
}

bool CTerrainData::RayPick(const Fvector& start, const Fvector& dir, float max_dist, Fvector& hit) const
{
	if (!IsValid())
		return false;

	// March in half-cell steps, then refine the crossing by bisection
	const float step = CellSize() * 0.5f;
	Fvector prev = start;
	float prev_diff = start.y - HeightAt(start.x, start.z);

	for (float t = step; t <= max_dist; t += step)
	{
		Fvector p;
		p.mad(start, dir, t);

		float gx, gz;
		const bool inside = WorldToGrid(p.x, p.z, gx, gz);
		const float diff = p.y - HeightAt(p.x, p.z);

		if (inside && prev_diff > 0.f && diff <= 0.f)
		{
			float lo = t - step, hi = t;
			for (u32 i = 0; i < 16; ++i)
			{
				const float mid = (lo + hi) * 0.5f;
				Fvector m;
				m.mad(start, dir, mid);
				if (m.y - HeightAt(m.x, m.z) > 0.f)
					lo = mid;
				else
					hi = mid;
			}

			hit.mad(start, dir, hi);
			hit.y = HeightAt(hit.x, hit.z);
			return true;
		}

		prev = p;
		prev_diff = diff;
	}

	return false;
}

void CTerrainData::GetBox(Fbox& box) const
{
	box.invalidate();
	if (!IsValid())
		return;

	auto mm = std::minmax_element(Heights.begin(), Heights.end());
	box.set(-HalfSize(), *mm.first, -HalfSize(), HalfSize(), *mm.second, HalfSize());
}

bool CTerrainData::Save(const char* path) const
{
	IWriter* F = FS.w_open(path);
	if (!F)
		return false;

	F->open_chunk(chVersion);
	F->w_u32(TERRAIN_VERSION);
	F->close_chunk();

	F->open_chunk(chParams);
	F->w_stringZ(Name.c_str());
	F->w_u32(Resolution);
	F->w_float(Size);
	F->w_stringZ(Shader.c_str());
	F->w_stringZ(GameMtl.c_str());
	F->w_stringZ(ThmTemplate.c_str());
	F->close_chunk();

	F->open_chunk(chHeights);
	F->w(Heights.data(), Heights.size() * sizeof(float));
	F->close_chunk();

	F->open_chunk(chWeights);
	F->w(Weights.data(), Weights.size());
	F->close_chunk();

	if (Grass.size() == size_t(Resolution) * Resolution)
	{
		F->open_chunk(chGrass);
		F->w_u32(Resolution);
		F->w_float(Size);
		F->w(Grass.data(), u32(Grass.size()));
		F->close_chunk();
	}

	F->open_chunk(chTileTextures);
	for (const STerrainLayer& layer : Layers)
	{
		F->w_stringZ(layer.Texture.c_str());
		F->w_float(layer.TileMeters);
	}
	F->close_chunk();

	// Optional, additive metadata so v1 projects remain readable by older tools.
	F->open_chunk(chLayerDetails);
	F->w_u32(1);
	F->w_u32(LayerCount);
	for (const auto& layer : Layers)
	{
		F->w_stringZ(layer.NormalTexture.c_str());
		F->w_float(layer.NormalStrength);
		F->w_stringZ(layer.HeightTexture.c_str());
		F->w_float(layer.HeightMeters);
	}
	F->close_chunk();

	F->open_chunk(chLayers);
	for (const STerrainLayer& L : Layers)
	{
		F->w_stringZ(L.Name.c_str());
		F->w_u32(L.PreviewColor);
	}
	F->close_chunk();

	FS.w_close(F);
	return true;
}

bool CTerrainData::Load(const char* path)
{
	IReader* F = FS.r_open(path);
	if (!F)
		return false;

	bool ok = false;
	IReader* C = F->open_chunk(chVersion);
	if (C && C->r_u32() == TERRAIN_VERSION)
	{
		C->close();

		shared_str str;
		C = F->open_chunk(chParams);
		C->r_stringZ(str); Name = str.c_str();
		Resolution = C->r_u32();
		Size = C->r_float();
		C->r_stringZ(str); Shader = str.c_str();
		C->r_stringZ(str); GameMtl = str.c_str();
		C->r_stringZ(str); ThmTemplate = str.c_str();
		C->close();

		if (Resolution < 2 || Resolution > MaxResolution || !(Size >= 1.f && Size <= 8192.f))
		{
			FS.r_close(F);
			return false;
		}
		const u32 count = Resolution * Resolution;
		Grass.assign(count, 0);
		if (IReader* density = F->open_chunk(chGrass))
		{
			if (density->length() == count + 8 && density->r_u32() == Resolution && density->r_float() == Size)
				density->r(Grass.data(), count);
			density->close();
		}
		Heights.resize(count);
		Weights.resize(count * LayerCount);

		C = F->open_chunk(chHeights);
		C->r(Heights.data(), count * sizeof(float));
		C->close();

		C = F->open_chunk(chWeights);
		C->r(Weights.data(), count * LayerCount);
		C->close();

		C = F->open_chunk(chLayers);
		for (STerrainLayer& L : Layers)
		{
			C->r_stringZ(str);
			L.Name = str.c_str();
			L.PreviewColor = C->r_u32();
		}
		C->close();
		if (IReader* tiles = F->open_chunk(chTileTextures))
		{
			for (auto& layer : Layers)
			{
				tiles->r_stringZ(str);
				const float repeat = tiles->r_float();
				if (repeat >= 0.25f && repeat <= 512.f) layer.TileMeters = repeat;
				if (str.size() && !layer.SetTexture(*str))
				{
					layer.Texture = *str;
					Msg("! Terrain: missing DDS %s; using preview colour", *str);
				}
			}
			tiles->close();
		}
		for (auto& layer : Layers)
		{
			layer.SetNormalTexture("");
			layer.SetHeightTexture("");
			layer.NormalStrength = 1.f;
			layer.HeightMeters = DefaultHeightMeters;
		}
		if (IReader* details = F->open_chunk(chLayerDetails))
		{
			struct DetailRef { xr_string normal, height; float strength = 1.f, metres = DefaultHeightMeters; };
			DetailRef refs[LayerCount];
			auto readRef = [&](xr_string& name, float& value, float limit)
			{
				const auto available = details->elapsed();
				if (available < 5) return false;
				const char* start = static_cast<const char*>(details->pointer());
				const auto* end = static_cast<const char*>(memchr(start, 0, std::min<size_t>(MaxRef + 1, available - 4)));
				if (!end) return false;
				if (end != start && !DetailTextureRef(start, name)) return false;
				details->advance(end - start + 1);
				const float f = details->r_float();
				if (f >= 0.f && f <= limit) value = f;
				return true;
			};
			bool valid = details->elapsed() >= 8 && details->r_u32() == 1 && details->r_u32() == LayerCount;
			for (auto& ref : refs)
				if (valid) valid = readRef(ref.normal, ref.strength, 2.f) && readRef(ref.height, ref.metres, 0.1f);
			if (valid && details->eof())
			{
				for (u32 i = 0; i < LayerCount; ++i)
				{
					auto& layer = Layers[i];
					const auto& ref = refs[i];
					layer.NormalStrength = ref.strength;
					layer.HeightMeters = ref.metres;
					// Keep valid refs when a texture is temporarily absent.
					if (!layer.SetNormalTexture(ref.normal.c_str())) layer.NormalTexture = ref.normal;
					if (!layer.SetHeightTexture(ref.height.c_str())) layer.HeightTexture = ref.height;
				}
			}
			else Msg("! Terrain: invalid layer detail section ignored");
			details->close();
		}
		ok = true;
	}
	else if (C)
	{
		C->close();
	}

	FS.r_close(F);
	return ok;
}

bool CTerrainData::ExportObject(const char* path, const char* object_name, const char* texture, u32 step) const
{
	if (!IsValid())
		return false;

	step = std::max<u32>(step, 1);
	const u32 n = (Resolution - 1) / step + 1;

	xr_vector<Fvector> vertices(n * n);
	for (u32 z = 0; z < n; ++z)
		for (u32 x = 0; x < n; ++x)
			VertexPos(std::min(x * step, Resolution - 1), std::min(z * step, Resolution - 1), vertices[z * n + x]);

	xr_vector<st_Face> faces;
	faces.reserve((n - 1) * (n - 1) * 2);
	for (u32 z = 0; z + 1 < n; ++z)
	{
		for (u32 x = 0; x + 1 < n; ++x)
		{
			const u32 v0 = z * n + x;
			const u32 v1 = v0 + 1;
			const u32 v2 = v0 + n;
			const u32 v3 = v2 + 1;

			st_Face f0, f1;
			f0.pv[0].pindex = v0; f0.pv[1].pindex = v2; f0.pv[2].pindex = v1;
			f1.pv[0].pindex = v1; f1.pv[1].pindex = v2; f1.pv[2].pindex = v3;
			faces.push_back(f0);
			faces.push_back(f1);
		}
	}

	CEditableObject* object = new CEditableObject(object_name);
	CEditableMesh* mesh = new CEditableMesh(object);
	object->AppendMesh(mesh);
	mesh->SetName("terrainShape");
	mesh->Create(faces.data(), u32(faces.size()), vertices.data(), u32(vertices.size()), nullptr, 0);

	st_VMap* uv = new st_VMap("Texture", vmtUV, false);
	for (u32 z = 0; z < n; ++z)
		for (u32 x = 0; x < n; ++x)
		{
			uv->appendUV(float(x) / float(n - 1), 1.f - float(z) / float(n - 1));
			uv->appendVI(z * n + x);
		}
	mesh->m_VMaps.push_back(uv);

	mesh->m_VMRefs.resize(vertices.size());
	for (u32 i = 0; i < vertices.size(); ++i)
	{
		st_VMapPtLst& ref = mesh->m_VMRefs[i];
		ref.count = 1;
		ref.pts = xr_alloc<st_VMapPt>(1);
		ref.pts[0].vmap_index = 0;
		ref.pts[0].index = i;
	}

	st_Face* mesh_faces = mesh->Faces();
	for (u32 f = 0; f < faces.size(); ++f)
		for (u32 j = 0; j < 3; ++j)
			mesh_faces[f].pv[j].vmref = mesh_faces[f].pv[j].pindex;

	CSurface* surface = mesh->GetSurfaceByFaceID(0);
	surface->SetName("terrain");
	surface->SetShader(Shader.c_str());
	surface->SetShaderXRLC("default");
	surface->SetGameMtl(GameMtl.c_str());
	surface->SetTexture(texture);
	surface->SetVMap("Texture");
	surface->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);

	mesh->GenerateFNormals();
	mesh->GenerateVNormals(nullptr, true);
	object->UpdateBox();

	const bool ok = object->Save(path);
	xr_delete(object);
	return ok;
}

namespace
{
	xr_string TextureLeaf(const char* path)
	{
		xr_string name = path;
		const size_t split = name.find_last_of("\\/");
		return split == xr_string::npos ? name : name.substr(split + 1);
	}

	bool WriteLayerManifest(const char* baseDDS, const char* maskDDS, const STerrainLayer* layers, float size)
	{
		const auto base = TextureLeaf(baseDDS), mask = TextureLeaf(maskDDS);
		xr_string safeBase, safeMask;
		if (!CanonicalTextureRef(base.c_str(), safeBase) || !CanonicalTextureRef(mask.c_str(), safeMask)) return false;
		xr_string destination = EFS.ChangeFileExt(baseDDS, ".layers.ltx");
		IWriter* writer = FS.w_open(destination.c_str());
		if (!writer) return false;
		auto write = [writer](const char* text) { writer->w(text, u32(strlen(text))); };
		write("; TerrainEditor authoring metadata. No runtime shader binding is implied.\r\n"
			"; Base and mask DDS names are relative to this file; source texture refs are relative to gamedata\\textures.\r\n"
			"; The base DDS is baked ALBEDO only. Normal and height remain separate data, not baked lighting.\r\n"
			"; Heights store linear luminance; 0.5 is neutral. Normal uses tangent-space RGB, green points up.\r\n\r\n"
			"[terrain_layers]\r\nversion = 1\r\nlayer_count = 4\r\nmask_channels = r,g,b,a\r\n");
		char line[512];
		xr_sprintf(line, "baked_albedo = %s.dds\r\nsplat_mask = %s.dds\r\nterrain_size_m = %.6f\r\n",
			safeBase.c_str(), safeMask.c_str(), size);
		write(line);
		for (u32 i = 0; i < CTerrainData::LayerCount; ++i)
		{
			const auto& layer = layers[i];
			xr_sprintf(line, "\r\n[layer_%u]\r\nchannel = %c\r\ntile_meters = %.6f\r\n"
				"fallback_rgb = %u,%u,%u\r\nnormal_strength = %.6f\r\nheight_meters = %.6f\r\n", i,
				"rgba"[i], layer.TileMeters, color_get_R(layer.PreviewColor), color_get_G(layer.PreviewColor),
				color_get_B(layer.PreviewColor), layer.NormalStrength, layer.HeightMeters);
			write(line);
			auto texture = [&](const char* key, const xr_string& ref)
			{
				xr_string safe;
				if (!CanonicalTextureRef(ref.c_str(), safe)) return;
				xr_sprintf(line, "%s = %s.dds\r\n", key, safe.c_str());
				write(line);
			};
			texture("albedo", layer.Texture);
			texture("normal", layer.NormalTexture);
			texture("height", layer.HeightTexture);
		}
		FS.w_close(writer);
		return true;
	}
}

bool CTerrainData::ExportTextures(const char* base_dds, const char* mask_dds, u32 tex_size) const
{
	if (!IsValid())
		return false;

	xr_vector<u32> base(tex_size * tex_size);
	xr_vector<u32> mask(tex_size * tex_size);
	const float scale = float(Resolution - 1) / float(tex_size - 1);

	for (u32 ty = 0; ty < tex_size; ++ty)
	{
		// texture v runs opposite to grid z (see the exported UVs)
		const float gz = float(tex_size - 1 - ty) * scale;
		for (u32 tx = 0; tx < tex_size; ++tx)
		{
			const float gx = float(tx) * scale;

			float rgb[3];
			BlendedColorAt(gx, gz, rgb);
			base[ty * tex_size + tx] = color_rgba(u32(rgb[0]), u32(rgb[1]), u32(rgb[2]), 255);

			float w[LayerCount];
			WeightsAt(gx, gz, w);
			mask[ty * tex_size + tx] = TerrainWeights::Color(w);
		}
	}

	return WriteDDS_A8R8G8B8(base_dds, tex_size, base) && WriteDDS_A8R8G8B8(mask_dds, tex_size, mask, true) &&
		WriteLayerManifest(base_dds, mask_dds, Layers, Size);
}

bool WriteDDS_A8R8G8B8(const char* path, u32 size, const xr_vector<u32>& argb, bool isMask)
{
	IWriter* F = FS.w_open(path);
	if (!F)
		return false;

	u32 mip_count = 1;
	for (u32 s = size; s > 1; s >>= 1)
		++mip_count;

	// DDS_HEADER for an uncompressed A8R8G8B8 texture with a full mip chain
	F->w_u32(0x20534444);						// "DDS "
	F->w_u32(124);
	F->w_u32(0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x20000);
	F->w_u32(size);								// height
	F->w_u32(size);								// width
	F->w_u32(size * 4);							// pitch
	F->w_u32(0);
	F->w_u32(mip_count);
	for (u32 i = 0; i < 11; ++i)
		F->w_u32(0);
	F->w_u32(32);								// DDS_PIXELFORMAT
	F->w_u32(0x41);								// RGB | ALPHAPIXELS
	F->w_u32(0);
	F->w_u32(32);
	F->w_u32(0x00ff0000);
	F->w_u32(0x0000ff00);
	F->w_u32(0x000000ff);
	F->w_u32(0xff000000);
	F->w_u32(0x1000 | 0x8 | 0x400000);			// TEXTURE | COMPLEX | MIPMAP
	F->w_u32(0);
	F->w_u32(0);
	F->w_u32(0);
	F->w_u32(0);

	xr_vector<u32> level = argb;
	u32 level_size = size;
	for (u32 m = 0; m < mip_count; ++m)
	{
		F->w(level.data(), level.size() * sizeof(u32));
		if (level_size == 1)
			break;

		const u32 next = std::max<u32>(level_size / 2, 1);
		xr_vector<u32> down(next * next);
		for (u32 y = 0; y < next; ++y)
		{
			for (u32 x = 0; x < next; ++x)
			{
				u32 sum[4] = {};
				for (u32 dy = 0; dy < 2; ++dy)
				{
					for (u32 dx = 0; dx < 2; ++dx)
					{
						const u32 c = level[std::min(y * 2 + dy, level_size - 1) * level_size + std::min(x * 2 + dx, level_size - 1)];
						sum[0] += color_get_A(c);
						sum[1] += color_get_R(c);
						sum[2] += color_get_G(c);
						sum[3] += color_get_B(c);
					}
				}
				if (isMask)
				{
					const float channels[4] = { float(sum[1]), float(sum[2]), float(sum[3]), float(sum[0]) };
					down[y * next + x] = TerrainWeights::Color(channels);
				}
				else down[y * next + x] = color_rgba(sum[1] / 4, sum[2] / 4, sum[3] / 4, sum[0] / 4);
			}
		}
		level.swap(down);
		level_size = next;
	}

	FS.w_close(F);
	return true;
}
