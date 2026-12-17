#include "stdafx.h"
#include "UI_TerrainTools.h"
#include "TerrainWeights.h"
#include "../xrECore/Editor/EThumbnail.h"
#include <ctime>

CTerrainTool* TTools = nullptr;

namespace
{
	bool ValidTerrainName(const char* name)
	{
		if (!name || !*name || strlen(name) > 63) return false;
		for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name); *p; ++p)
		{
			if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
				(*p >= '0' && *p <= '9') || *p == '-' || *p == '_') continue;
			return false;
		}
		for (const auto* word : { "con", "prn", "aux", "nul" })
			if (_stricmp(name, word) == 0) return false;
		if (strlen(name) == 4 && name[3] >= '0' && name[3] <= '9' &&
			(!_strnicmp(name, "com", 3) || !_strnicmp(name, "lpt", 3))) return false;
		return true;
	}

	IC float Smooth01(float t)
	{
		t = std::clamp(t, 0.f, 1.f);
		return t * t * (3.f - 2.f * t);
	}

	IC float Hash01(u32 x, u32 z, u32 seed)
	{
		u32 h = x * 374761393u + z * 668265263u + seed * 2246822519u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return float((h ^ (h >> 16)) & 0xffff) / 65535.f;
	}

	u32 ShadeColor(u32 color, const Fvector& n)
	{
		static Fvector light = []() { Fvector l; l.set(0.45f, 1.f, 0.3f); l.normalize(); return l; }();
		const float k = 0.3f + 0.7f * std::max(n.dotproduct(light), 0.f);
		return color_rgba(u32(color_get_R(color) * k), u32(color_get_G(color) * k), u32(color_get_B(color) * k), 255);
	}
}

CTerrainTool::CTerrainTool()
{
	TTools = this;
}

CTerrainTool::~CTerrainTool()
{
	TTools = nullptr;
}

bool CTerrainTool::OnCreate()
{
	m_bReady = true;
	SetAction(etaSelect);

	// The editor grid lies in the y = 0 plane of a new terrain and flickers through it
	psDeviceFlags.set(rsDrawGrid, false);
	NewTerrain();
	m_bModified = false;
	return true;
}

void CTerrainTool::OnDestroy()
{
	m_bReady = false;
	MaterialView.Release();
	m_Chunks.clear();
}

bool CTerrainTool::IfModified()
{
	if (!m_bModified)
		return true;

	const int res = ELog.DlgMsg(mtConfirmation, TMsgDlgButtons() | mbYes | mbNo | mbCancel, "Terrain '%s' was modified. Save it?", Data.Name.c_str());
	if (res == mrCancel)
		return false;
	if (res == mrYes)
		return SaveProject();
	return true;
}

//------------------------------------------------------------------------------
// Project
//------------------------------------------------------------------------------
xr_string CTerrainTool::ProjectPath(const char* name) const
{
	string_path path;
	xr_string rel = xr_string("terrain\\") + name + ".terrain";
	FS.update_path(path, "$server_data_root$", rel.c_str());
	return path;
}

xr_string CTerrainTool::ObjectRef() const
{
	return xr_string("levels\\") + Data.Name + "\\" + Data.Name + "_terrain";
}

void CTerrainTool::NewTerrain()
{
	if (m_Stroking) MouseEnd({});
	Data.Create(u32(NewResolution), NewSize, NewHeight);
	m_Undo.clear();
	m_Redo.clear();
	RebuildChunks();
	ZoomObject(false);
	m_bModified = true;
}

// Explicit opt-in integration test. Only writes a fresh fixture in the editor sandbox.
int CTerrainTool::TestTerrainBrushes()
{
	if (!FS.exist("$game_textures$", "qa\\grid.dds")) return 61;
	const char* fixture = "qa_local_terrain";
	if (GetFileAttributesA(ProjectPath(fixture).c_str()) != INVALID_FILE_ATTRIBUTES ||
		FS.exist(ProjectPath(fixture).c_str()) ||
		FS.exist(_objects_, "levels\\qa_local_terrain\\qa_local_terrain_terrain.object") ||
		FS.exist("$game_textures$", "terrain\\terrain_qa_local_terrain.dds") ||
		FS.exist("$game_textures$", "terrain\\terrain_qa_local_terrain_mask.dds") ||
		FS.exist("$game_textures$", "terrain\\terrain_qa_local_terrain.thm") ||
		FS.exist("$game_textures$", "terrain\\terrain_qa_local_terrain_mask.thm")) return 62;
	NewResolution = 129;
	NewSize = 64.f;
	NewTerrain();
	Data.Name = fixture;
	Data.Shader = "default";
	Data.GameMtl = "default";
	Data.ThmTemplate = "qa\\grid";
	if (!Data.Layers[0].SetTexture("qa\\grid")) return 63;
	Data.Layers[0].TileMeters = 8.f;
	m_CursorValid = true;
	m_Cursor.set(0, 0, 0);
	BrushRadius = 6.f;
	BrushStrength = 20.f;
	BrushFalloff = 0.8f;
	Brush = ETerrainBrush::Raise;
	ApplyBrush(0.1f);
	Brush = ETerrainBrush::Paint;
	PaintLayer = 1;
	BeginStroke();
	MouseEnd({});
	PushUndo();
	Brush = ETerrainBrush::Grass;
	GrassPercent = 80;
	ApplyBrush(0.1f);
	const u32 mid = 64 * Data.Resolution + 64;
	if (Data.Grass[mid] != 204 || Data.Grass.front() || Data.Heights[mid] != 2.f || Data.W(64,64)[1] != 255) return 64;
	Undo();
	if (Data.Grass[mid] != 0 || Data.Heights[mid] != 2.f) return 65;
	Redo();
	if (Data.Grass[mid] != 204) return 66;
	if (!SaveProject()) return 67;
	const auto check = Data.Grass;
	if (!LoadProject(fixture) || Data.Grass != check || Data.Heights[mid] != 2.f ||
		Data.Layers[0].Pixels.empty() || Data.Layers[0].Texture != "qa\\grid") return 68;
	ExportTexSize = 512;
	ExportStep = 2;
	if (!Export()) return 69;
	Msg("* QA terrain PASS: sculpt + DDS paint + density 204/255 + undo/redo + save/load + export");
	return 0;
}

bool CTerrainTool::SaveProject()
{
	if (!ValidTerrainName(Data.Name.c_str()))
	{
		ELog.DlgMsg(mtError, "Use a terrain name of 1-63 letters A-Z, numbers, underscore or dash.");
		return false;
	}
	const xr_string path = ProjectPath(Data.Name.c_str());
	if (!Data.Save(path.c_str()))
	{
		ELog.DlgMsg(mtError, "Can't save terrain '%s'", path.c_str());
		return false;
	}

	ELog.Msg(mtInformation, "Terrain saved: %s", path.c_str());
	m_bModified = false;
	return true;
}

bool CTerrainTool::LoadProject(const char* name)
{
	if (!name || !*name || strlen(name) > 63 || strstr(name, "..") || strpbrk(name, "\\/:")) return false;
	if (!IfModified())
		return false;

	const xr_string path = ProjectPath(name);
	CTerrainData loaded;
	if (!FS.TryLoad(path) || !loaded.Load(path.c_str()) || !loaded.IsValid())
	{
		ELog.DlgMsg(mtError, "Can't load terrain '%s'", path.c_str());
		return false;
	}

	// The chosen filename, not a string stored inside a project, controls subsequent writes.
	loaded.Name = name;
	if (m_Stroking) MouseEnd({});
	Data = std::move(loaded);
	m_Undo.clear();
	m_Redo.clear();
	RebuildChunks();
	ZoomObject(false);
	m_bModified = false;
	return true;
}

void CTerrainTool::ListProjects(xr_vector<xr_string>& names) const
{
	names.clear();
	// $server_data_root$ is deliberately non-recursive in fs.ltx.
	string_path directory{};
	FS.update_path(directory, "$server_data_root$", "terrain\\");
	if (GetFileAttributesA(directory) != INVALID_FILE_ATTRIBUTES) FS.rescan_path(directory, true, false);
	FS_FileSet files;
	FS.file_list(files, "$server_data_root$", FS_ListFiles | FS_ClampExt, "terrain\\*.terrain");
	for (const FS_File& file : files)
	{
		xr_string name = file.name;
		const size_t slash = name.find_last_of('\\');
		names.push_back(slash == xr_string::npos ? name : name.substr(slash + 1));
	}
}

bool CTerrainTool::Save(const char* name, bool bInternal)
{
	return SaveProject();
}

bool CTerrainTool::Load(const char* name)
{
	return name && LoadProject(name);
}

//------------------------------------------------------------------------------
// Export
//------------------------------------------------------------------------------
bool CTerrainTool::Export()
{
	if (!Data.IsValid())
		return false;

	if (!ValidTerrainName(Data.Name.c_str()))
	{
		ELog.DlgMsg(mtError, "Use a terrain name of 1-63 letters A-Z, numbers, underscore or dash.");
		return false;
	}
	const xr_string& name = Data.Name;
	const xr_string texture = xr_string("terrain\\terrain_") + name;

	string_path object_path, base_dds, mask_dds;
	FS.update_path(object_path, _objects_, (ObjectRef() + ".object").c_str());
	FS.update_path(base_dds, "$game_textures$", (texture + ".dds").c_str());
	FS.update_path(mask_dds, "$game_textures$", (texture + "_mask.dds").c_str());

	if (!Data.ExportObject(object_path, ObjectRef().c_str(), texture.c_str(), u32(ExportStep)))
	{
		ELog.DlgMsg(mtError, "Can't export terrain object '%s'", object_path);
		return false;
	}

	if (!Data.ExportTextures(base_dds, mask_dds, u32(ExportTexSize)))
	{
		ELog.DlgMsg(mtError, "Can't export terrain textures '%s'", base_dds);
		return false;
	}

	// Texture parameters (detail texture, type, flags) come from a game terrain of the same kind
	auto CopyThm = [](const xr_string& from, const xr_string& to)
	{
		string_path src;
		FS.update_path(src, "$game_textures$", (from + ".thm").c_str());
		IReader* R = FS.r_open(src);
		if (!R)
		{
			Msg("! Terrain: thumbnail template '%s' not found", src);
			return;
		}

		string_path dst;
		FS.update_path(dst, "$game_textures$", (to + ".thm").c_str());
		IWriter* W = FS.w_open(dst);
		if (W)
		{
			W->w(R->pointer(), R->length());
			FS.w_close(W);
		}
		FS.r_close(R);
	};

	if (Data.ThmTemplate == "builtin\\rgba")
	{
		// Opt-in neutral editor metadata for baked colour and four-channel splat.
		// This is not a game terrain material and never infers runtime detail IDs.
		auto writeThumbnail = [this](const xr_string& destination, bool mask)
		{
			ETextureThumbnail thumbnail(destination.c_str(), false);
			auto& fmt = thumbnail._Format();
			fmt.fmt = STextureParams::tfRGBA;
			fmt.type = STextureParams::ttImage;
			fmt.width = fmt.height = ExportTexSize;
			fmt.flags.set(STextureParams::flHasAlpha, mask);
			fmt.flags.set(STextureParams::flDitherColor, false);
			thumbnail.SetValid();
			thumbnail.Save(int(std::time(nullptr)));
			ETextureThumbnail check(destination.c_str(), false);
			if (!check.Load() || !check.Valid()) return false;
			auto& read = check._Format();
			return read.width == ExportTexSize && read.height == ExportTexSize &&
				read.fmt == STextureParams::tfRGBA && read.HasAlpha() == mask;
		};
		if (!writeThumbnail(texture, false) || !writeThumbnail(texture + "_mask", true))
		{
			ELog.Msg(mtError, "Neutral THM round trip failed for '%s'", texture.c_str());
			return false;
		}
		Msg("* Terrain: 2 neutral RGBA THM files, %dx%d, written and read back", ExportTexSize, ExportTexSize);
	}
	else
	{
		CopyThm(Data.ThmTemplate, texture);
		CopyThm(Data.ThmTemplate + "_mask", texture + "_mask");
	}

	ELog.Msg(mtInformation, "Terrain exported: %s", object_path);
	return true;
}

bool CTerrainTool::OpenInLevelEditor()
{
	if (!SaveProject() || !Export())
		return false;

	string_path exe;
	GetModuleFileNameA(nullptr, exe, sizeof(exe));
	if (char* slash = strrchr(exe, '\\'))
		slash[1] = 0;

	xr_string folder = exe;
	xr_string cmd = "\"" + folder + "LevelEditor.exe\" -nosound -scene " + Data.Name + ".level -add_object " + ObjectRef();

	STARTUPINFOA si = {};
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi = {};
	if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &si, &pi))
	{
		ELog.DlgMsg(mtError, "Can't start Level Editor: %s", cmd.c_str());
		return false;
	}

	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return true;
}

//------------------------------------------------------------------------------
// Undo
//------------------------------------------------------------------------------
CTerrainTool::SSnapshot CTerrainTool::TakeSnapshot() const
{
	return { Data.Heights, Data.Weights, Data.Grass };
}

void CTerrainTool::RestoreSnapshot(const SSnapshot& snapshot)
{
	Data.Heights = snapshot.Heights;
	Data.Weights = snapshot.Weights;
	Data.Grass = snapshot.Grass;
	for (SChunk& chunk : m_Chunks)
		chunk.Dirty = true;
	m_bModified = true;
}

void CTerrainTool::PushUndo()
{
	m_Undo.push_back(TakeSnapshot());
	// A 2049-square map uses ~36 MiB per snapshot. Keep the same 24-step
	// history on small projects and cap the working set on large ones.
	const size_t cost = Data.Weights.size() + Data.Heights.size() * sizeof(float) + Data.Grass.size();
	const size_t cap = std::clamp<size_t>(size_t(256 * 1024 * 1024) / std::max<size_t>(cost,1),2,MaxUndo);
	if (m_Undo.size() > cap)
		m_Undo.erase(m_Undo.begin());
	m_Redo.clear();
}

void CTerrainTool::Undo()
{
	if (m_Stroking) MouseEnd({});
	if (m_Undo.empty())
		return;

	m_Redo.push_back(TakeSnapshot());
	RestoreSnapshot(m_Undo.back());
	m_Undo.pop_back();
}

void CTerrainTool::Redo()
{
	if (m_Stroking) MouseEnd({});
	if (m_Redo.empty())
		return;

	m_Undo.push_back(TakeSnapshot());
	RestoreSnapshot(m_Redo.back());
	m_Redo.pop_back();
}

//------------------------------------------------------------------------------
// Brush
//------------------------------------------------------------------------------
void CTerrainTool::UpdateCursor()
{
	Fvector hit;
	m_CursorValid = Data.RayPick(UI->m_CurrentRStart, UI->m_CurrentRDir, UI->ZFar(), hit);
	if (m_CursorValid)
		m_Cursor = hit;
}

bool CTerrainTool::MouseStart(TShiftState Shift)
{
	if (!(Shift & ssLeft) || !Data.IsValid())
		return false;

	UpdateCursor();
	if (!m_CursorValid)
		return false;

	if (Brush == ETerrainBrush::Paint && PaintOpacity <= 0.f) return false;
	BeginStroke();
	return true;
}

void CTerrainTool::MouseMove(TShiftState Shift)
{
	UpdateCursor();
	if (m_Stroking && Brush == ETerrainBrush::Paint) ApplyBrush(0.f);
}

bool CTerrainTool::MouseEnd(TShiftState Shift)
{
	m_Stroking = false;
	m_HasPaintPoint = false;
	m_PaintCoverage.clear();
	return true;
}

// Sweep a round tip along the whole cursor path. A single mouse-down has
// one opacity ceiling. Repainting an area requires releasing the button;
// neither a stationary cursor nor a higher refresh rate darkens the stroke.
void CTerrainTool::PaintSegment()
{
	if (m_Undo.empty() || !Data.IsValid() || PaintLayer < 0 || PaintLayer >= int(Data.LayerCount))
		return;

	const auto& original = m_Undo.back().Weights;
	if (original.size() != Data.Weights.size()) return;
	const u32 count = Data.Resolution * Data.Resolution;
	if (m_PaintCoverage.size() != count) m_PaintCoverage.assign(count, 0);
	const Fvector from = m_HasPaintPoint ? m_PaintPoint : m_Cursor;
	if (m_HasPaintPoint && from.x == m_Cursor.x && from.z == m_Cursor.z) return;
	m_PaintPoint = m_Cursor;
	m_HasPaintPoint = true;

	float ax, az, bx, bz;
	Data.WorldToGrid(from.x, from.z, ax, az);
	Data.WorldToGrid(m_Cursor.x, m_Cursor.z, bx, bz);
	const int last = int(Data.Resolution) - 1;
	const float r = std::max(BrushRadius / Data.CellSize(), 1.f);
	const int x0 = std::max(int(std::floor(std::min(ax, bx) - r)), 0);
	const int x1 = std::min(int(std::ceil (std::max(ax, bx) + r)), last);
	const int z0 = std::max(int(std::floor(std::min(az, bz) - r)), 0);
	const int z1 = std::min(int(std::ceil (std::max(az, bz) + r)), last);
	const float vx = bx - ax, vz = bz - az, rr = r * r;
	const float inv = 1.f / std::max(vx * vx + vz * vz, 1e-9f);
	const float opacity = std::clamp(PaintOpacity, 0.f, 1.f);
	bool changed = false;
	for (int z = z0; z <= z1; ++z)
	{
		for (int x = x0; x <= x1; ++x)
		{
			const float t = std::clamp(((x - ax) * vx + (z - az) * vz) * inv, 0.f, 1.f);
			const float dx = x - ax - t * vx, dz = z - az - t * vz;
			const float d2 = dx * dx + dz * dz;
			if (d2 > rr) continue;
			const u32 id = z * Data.Resolution + x;
			const float coverage = TerrainWeights::Tip(std::sqrt(d2) / r, PaintSoftness);
			const u8 q = u8(255.f * opacity * coverage + 0.5f);
			if (q <= m_PaintCoverage[id]) continue;
			m_PaintCoverage[id] = q;
			const float alpha = float(q) / 255.f;
			const u8* s = original.data() + id * 4;
			float w[4] = {float(s[0]), float(s[1]), float(s[2]), float(s[3])};
			TerrainWeights::Normalize(w);
			float target[4] = {};
			if (SmoothMaterials)
			{
				// Separable 5x5 Gaussian evaluated against the immutable stroke
				// snapshot. Only the splat changes, never the height or grass.
				static constexpr int kernel[] = {1, 4, 6, 4, 1};
				for (int j = -2; j <= 2; ++j)
					for (int i = -2; i <= 2; ++i)
					{
						const u32 row = std::clamp(z + j, 0, last) * Data.Resolution;
						const u32 col = std::clamp(x + i, 0, last);
						const u8* v = original.data() + (row + col) * 4;
						const float k = float(kernel[i + 2] * kernel[j + 2]);
						for (int l = 0; l < 4; ++l) target[l] += k * v[l];
					}
				TerrainWeights::Normalize(target);
			}
			else
				target[PaintLayer] = 1.f;

			for (int l = 0; l < 4; ++l) w[l] += (target[l] - w[l]) * alpha;
			u8 packed[4];
			TerrainWeights::Pack(w, packed);
			u8* out = Data.W(x,z);
			if (std::memcmp(packed, out, 4))
			{
				std::memcpy(out, packed, 4);
				changed = true;
			}
		}
	}
	if (changed)
	{
		MarkDirty(std::max(x0 - 1, 0), std::max(z0 - 1, 0), std::min(x1 + 1, last), std::min(z1 + 1, last));
		Modified();
	}
}

void CTerrainTool::BeginStroke()
{
	PushUndo();
	m_PaintCoverage.clear();
	m_HasPaintPoint = false;
	m_FlattenHeight = m_Cursor.y;
	m_NoiseSeed++;
	m_Stroking = true;
	ApplyBrush(EDevice->fTimeDelta);
}


void CTerrainTool::ApplyBrush(float dt)
{
	if (!m_CursorValid || !Data.IsValid())
	{
		m_HasPaintPoint = false;
		return;
	}
	if (Brush == ETerrainBrush::Paint)
	{
		PaintSegment();
		return;
	}

	dt = std::clamp(dt, 0.f, 0.1f);
	const float cell = Data.CellSize();
	const float radius = std::max(BrushRadius, cell);
	const float inner = 1.f - std::clamp(BrushFalloff, 0.f, 1.f);

	float gx, gz;
	Data.WorldToGrid(m_Cursor.x, m_Cursor.z, gx, gz);
	const float rc = radius / cell;
	const u32 last = Data.Resolution - 1;
	const u32 x0 = u32(std::clamp(gx - rc, 0.f, float(last)));
	const u32 x1 = u32(std::clamp(gx + rc + 1.f, 0.f, float(last)));
	const u32 z0 = u32(std::clamp(gz - rc, 0.f, float(last)));
	const u32 z1 = u32(std::clamp(gz + rc + 1.f, 0.f, float(last)));

	// Smoothing reads the untouched neighbourhood
	xr_vector<float> source;
	if (Brush == ETerrainBrush::Smooth)
	{
		source.resize((x1 - x0 + 1) * (z1 - z0 + 1));
		for (u32 z = z0; z <= z1; ++z)
			for (u32 x = x0; x <= x1; ++x)
				source[(z - z0) * (x1 - x0 + 1) + (x - x0)] = Data.H(x, z);
	}

	auto Src = [&](u32 x, u32 z)
	{
		x = std::clamp(x, x0, x1);
		z = std::clamp(z, z0, z1);
		return source[(z - z0) * (x1 - x0 + 1) + (x - x0)];
	};

	for (u32 z = z0; z <= z1; ++z)
	{
		for (u32 x = x0; x <= x1; ++x)
		{
			const float dx = (float(x) - gx) * cell;
			const float dz = (float(z) - gz) * cell;
			const float d = _sqrt(dx * dx + dz * dz) / radius;
			if (d > 1.f)
				continue;

			const float w = (d <= inner) ? 1.f : 1.f - Smooth01((d - inner) / std::max(1.f - inner, EPS));
			const float k = BrushStrength * dt * w;
			float& h = Data.H(x, z);

			switch (Brush)
			{
			case ETerrainBrush::Raise:
				h += k;
				break;
			case ETerrainBrush::Lower:
				h -= k;
				break;
			case ETerrainBrush::Smooth:
			{
				const u32 xl = x > 0 ? x - 1 : x;
				const u32 zl = z > 0 ? z - 1 : z;
				const float avg = (Src(xl, z) + Src(x + 1, z) + Src(x, zl) + Src(x, z + 1) +
					Src(xl, zl) + Src(x + 1, zl) + Src(xl, z + 1) + Src(x + 1, z + 1) + Src(x, z)) / 9.f;
				h += (avg - h) * std::min(k * 0.5f, 1.f);
				break;
			}
			case ETerrainBrush::Flatten:
				h += (m_FlattenHeight - h) * std::min(k * 0.5f, 1.f);
				break;
			case ETerrainBrush::Noise:
				h += (Hash01(x, z, m_NoiseSeed) - 0.5f) * k * 2.f;
				break;
			case ETerrainBrush::Grass:
			{
				u8& density = Data.Grass[z * Data.Resolution + x];
				const int target = (GrassPercent * 255 + 50) / 100;
				// Move toward a target, not a cumulative multiplier. Avoid a dead band
				// caused by rounding per-frame 8-bit values near the target.
				if (k > 0.f && density != target)
				{
					const int delta = target - int(density);
					const int amount = std::max(1, int(std::abs(delta) * std::min(k, 1.f) + 0.5f));
					density = u8(int(density) + (delta < 0 ? -amount : amount));
				}
				break;
			}
			case ETerrainBrush::Paint: break; // handled as a swept stroke above
			}
		}
	}

	MarkDirty(x0 > 0 ? x0 - 1 : 0, z0 > 0 ? z0 - 1 : 0, std::min(x1 + 1, last), std::min(z1 + 1, last));
	m_bModified = true;
}

void CTerrainTool::OnFrame()
{
	if (!m_bReady)
		return;

	if (m_Stroking)
	{
		UpdateCursor();
		ApplyBrush(EDevice->fTimeDelta);
	}
	else if (!UI->IsMouseCaptured())
	{
		UpdateCursor();
	}
}

bool CTerrainTool::RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n)
{
	Fvector hit;
	if (!Data.RayPick(start, dir, dist, hit))
		return false;

	dist = start.distance_to(hit);
	if (pt)
		pt->set(hit);
	if (n)
		n->set(0.f, 1.f, 0.f);
	return true;
}

void CTerrainTool::ZoomObject(bool bSelOnly)
{
	Fbox box;
	Data.GetBox(box);
	if (!box.is_valid())
		return;

	// Look down at the terrain at an angle; a level camera sees a flat terrain edge-on
	CUI_Camera& camera = UI->CurrentView().m_Camera;
	Fvector hpb;
	hpb.set(0.f, -0.8f, 0.f);
	camera.Set(hpb, camera.GetPosition());
	camera.ZoomExtents(box);
}

CCommandVar CTerrainTool::CommandSave(CCommandVar p1, CCommandVar p2)
{
	return SaveProject();
}

CCommandVar CTerrainTool::CommandUndo(CCommandVar p1, CCommandVar p2)
{
	Undo();
	return true;
}

CCommandVar CTerrainTool::CommandRedo(CCommandVar p1, CCommandVar p2)
{
	Redo();
	return true;
}

CCommandVar CTerrainTool::CommandClear(CCommandVar p1, CCommandVar p2)
{
	if (!IfModified())
		return false;
	NewTerrain();
	return true;
}

//------------------------------------------------------------------------------
// Render
//------------------------------------------------------------------------------
void CTerrainTool::RebuildChunks()
{
	m_Chunks.clear();
	if (!Data.IsValid())
		return;

	const u32 cells = Data.Resolution - 1;
	m_ChunksPerSide = (cells + ChunkCells - 1) / ChunkCells;
	m_Chunks.resize(m_ChunksPerSide * m_ChunksPerSide);

	for (u32 cz = 0; cz < m_ChunksPerSide; ++cz)
	{
		for (u32 cx = 0; cx < m_ChunksPerSide; ++cx)
		{
			SChunk& chunk = m_Chunks[cz * m_ChunksPerSide + cx];
			chunk.X0 = cx * ChunkCells;
			chunk.Z0 = cz * ChunkCells;
		}
	}
}

void CTerrainTool::MarkDirty(u32 x0, u32 z0, u32 x1, u32 z1)
{
	if (m_ChunksPerSide == 0)
		return;

	const u32 cx0 = std::min(x0 / ChunkCells, m_ChunksPerSide - 1);
	const u32 cx1 = std::min(x1 / ChunkCells, m_ChunksPerSide - 1);
	const u32 cz0 = std::min(z0 / ChunkCells, m_ChunksPerSide - 1);
	const u32 cz1 = std::min(z1 / ChunkCells, m_ChunksPerSide - 1);

	for (u32 cz = cz0; cz <= cz1; ++cz)
		for (u32 cx = cx0; cx <= cx1; ++cx)
			m_Chunks[cz * m_ChunksPerSide + cx].Dirty = true;
}

void CTerrainTool::BuildChunk(SChunk& chunk, u32 step)
{
	chunk.Tris.clear();
	chunk.Colors.clear();
	chunk.Box.invalidate();
	chunk.Step = step;
	chunk.Dirty = false;

	const u32 last = Data.Resolution - 1;
	const u32 xe = std::min(chunk.X0 + ChunkCells, last);
	const u32 ze = std::min(chunk.Z0 + ChunkCells, last);

	for (u32 z = chunk.Z0; z < ze; z += step)
	{
		for (u32 x = chunk.X0; x < xe; x += step)
		{
			const u32 xn = std::min(x + step, xe);
			const u32 zn = std::min(z + step, ze);

			Fvector p00, p10, p01, p11;
			Data.VertexPos(x, z, p00);
			Data.VertexPos(xn, z, p10);
			Data.VertexPos(x, zn, p01);
			Data.VertexPos(xn, zn, p11);

			Fvector n;
			Data.Normal(x, z, n);
			u32 albedo = Data.BlendedColor(x, z);
			if (GrassOverlay)
			{
				const u32 d = Data.Grass[z * Data.Resolution + x];
				albedo = color_rgba((color_get_R(albedo) + 120 - d / 3) / 3,
					(color_get_G(albedo) + 140 + d * 2) / 3,
					(color_get_B(albedo) + 128 - d / 3) / 3, 255);
			}
			const u32 color = ShadeColor(albedo, n);

			auto V = [&](const Fvector& p, u32 vx, u32 vz)
			{
				Fvector normal;
				Data.Normal(vx,vz,normal);
				const auto* w = Data.W(vx,vz);
				return CTerrainMaterialView::Vertex{p,normal,color_rgba(w[0],w[1],w[2],w[3])};
			};
			const auto v00=V(p00,x,z), v10=V(p10,xn,z), v01=V(p01,x,zn), v11=V(p11,xn,zn);
			chunk.Tris.insert(chunk.Tris.end(), { v00,v01,v10,v10,v01,v11 });
			chunk.Colors.push_back(color);
			chunk.Colors.push_back(color);

			chunk.Box.modify(p00);
			chunk.Box.modify(p10);
			chunk.Box.modify(p01);
			chunk.Box.modify(p11);
		}
	}
}

void CTerrainTool::Render()
{
	if (!m_bReady || !Data.IsValid())
		return;

	const Fvector& cam = EDevice->vCameraPosition;
	CFrustum& frustum = ::Render->ViewBase;

	RCache.set_xform_world(Fidentity);
	// Build each visible section once. The material pass and the old debug
	// fallback share its geometry and never overlap RHI state transitions.
	xr_vector<SChunk*> visible;
	const float chunk_size = ChunkCells * Data.CellSize();
	for (SChunk& chunk : m_Chunks)
	{
		Fvector center;
		center.set(-Data.HalfSize() + (chunk.X0 + ChunkCells * 0.5f) * Data.CellSize(), cam.y,
			-Data.HalfSize() + (chunk.Z0 + ChunkCells * 0.5f) * Data.CellSize());
		const float dist = center.distance_to(cam) / std::max(chunk_size, 1.f);
		const bool marked = (GrassOverlay || Brush == ETerrainBrush::Paint) && m_CursorValid &&
			_sqrt((center.x - m_Cursor.x) * (center.x - m_Cursor.x) + (center.z - m_Cursor.z) * (center.z - m_Cursor.z)) < BrushRadius + chunk_size;
		const u32 step = marked || dist < 4.f ? 1 : dist < 8.f ? 2 : dist < 16.f ? 4 : 8;
		if (chunk.Dirty || chunk.Step != step)
			BuildChunk(chunk, step);
		if (chunk.Tris.empty()) continue;
		float aabb[6] = { chunk.Box.min.x, chunk.Box.min.y, chunk.Box.min.z, chunk.Box.max.x, chunk.Box.max.y, chunk.Box.max.z };
		u32 mask = 0xff;
		if (frustum.testAABB(aabb, mask) != fcvNone)
			visible.push_back(&chunk);
	}

	bool drawn = false;
	if (MaterialPreview && !GrassOverlay && !visible.empty() && MaterialView.Begin(Data))
	{
		drawn = true;
		for (const SChunk* piece : visible)
		{
			if (!MaterialView.Draw(piece->Tris.data(), piece->Tris.size()))
			{
				drawn = false;
				break;
			}
		}
		if (drawn && m_CaptureRequested && ++m_CaptureFrames >= 4)
		{
			m_CaptureRequested = false;
			m_Captured = MaterialView.Capture("checks\\brush-view.tga");
		}
		MaterialView.End();
	}
	m_MaterialDrawn = drawn;
	if (!drawn)
	{
		DU_impl.DD_DrawFace_begin(false);
		GRHI->StateManager->SetCullMode(ERHI_CULLMODE::NONE);
		EDevice->SetShader(EDevice->m_WireShader);
		for (const SChunk* piece : visible)
		{
			const auto& v = piece->Tris;
			for (size_t i = 0, t = 0; i < v.size(); i += 3, ++t)
				DU_impl.DD_DrawFace_push(v[i].Position,v[i+1].Position,v[i+2].Position,piece->Colors[t]);
		}
		DU_impl.DD_DrawFace_end();
	}


	// Brush outline on the surface
	if (m_CursorValid)
	{
		const float visibleRadius = std::max(BrushRadius, Data.CellSize());
		const float ringOffset = std::clamp(visibleRadius * .003f, .002f, .03f);
		constexpr int segments = 48;
		Fvector ring[segments + 1];
		for (int i = 0; i <= segments; ++i)
		{
			const float a = PI_MUL_2 * float(i) / float(segments);
			ring[i].set(m_Cursor.x + visibleRadius * std::cos(a), 0.f, m_Cursor.z + visibleRadius * std::sin(a));
			ring[i].y = Data.HeightAt(ring[i].x, ring[i].z) + ringOffset;
		}
		DU_impl.DrawPrimitiveL(ERHI_PRIMITIVE_TOPOLOGY::LINE_STRIP, segments, ring, segments + 1, 0xffffbf63, false, false);
		if (Brush == ETerrainBrush::Paint && PaintSoftness > .02f && PaintSoftness < .99f)
		{
			const float core = visibleRadius * (1.f - PaintSoftness);
			for (int i = 0; i <= segments; ++i)
			{
				const float a = PI_MUL_2 * float(i) / float(segments);
				ring[i].set(m_Cursor.x + core*std::cos(a),0.f,m_Cursor.z + core*std::sin(a));
				ring[i].y = Data.HeightAt(ring[i].x,ring[i].z) + ringOffset;
			}
			DU_impl.DrawPrimitiveL(ERHI_PRIMITIVE_TOPOLOGY::LINE_STRIP, segments, ring, segments + 1, 0xff79d3ca, false, false);
		}
	}
}

#include "MaterialBrushChecks.inl"
