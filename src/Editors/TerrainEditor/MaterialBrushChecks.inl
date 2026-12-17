// Optional native integration check. Never entered while editing normal projects.
// Its output is confined to a distribution-independent, explicitly marked test kit.
bool CTerrainTool::OpenMaterialExample(bool startup)
{
	// COMMAND_INITIALIZE creates a new, unsaved default project. Only bypass
	// that dirty flag before the very first event of an explicit demo launch.
	if (startup && Data.Name == "new_terrain" && !CanUndo() && !CanRedo()) m_bModified = false;
	if (GetFileAttributesA(ProjectPath("brush_lab").c_str()) == INVALID_FILE_ATTRIBUTES ||
		!LoadProject("brush_lab")) return false;
	Brush = ETerrainBrush::Paint;
	PaintLayer = 1;
	BrushRadius = 0.62f;
	PaintSoftness = 0.68f;
	PaintOpacity = 0.86f;
	SmoothMaterials = false;
	MaterialPreview = true;
	SetGrassOverlay(false);
	// A close metre-scale view of the road shoulder, not the entire square.
	Fvector hpb, pos;
	hpb.set(0.20f, -0.97f, 0.f);
	pos.set(1.37f, 1.27f, -0.90f);
	UI->CurrentView().m_Camera.Set(hpb, pos);
	UI->RedrawScene();
	Msg("* Brush lab opened: %u x %u, %g m, diffuse, normal, height: %d / %d layers",
		Data.Resolution, Data.Resolution, Data.Size,
		int(Data.Layers[0].HasNormal() && Data.Layers[0].HasHeight()) +
		int(Data.Layers[1].HasNormal() && Data.Layers[1].HasHeight()), 2);
	xrLogger::FlushLog();
	return true;
}

int CTerrainTool::TestMaterialBrush()
{
	if (GetFileAttributesA("checks\\isolated-fixture.flag") == INVALID_FILE_ATTRIBUTES ||
		GetFileAttributesA("checks\\brush-qa-generated.flag") == INVALID_FILE_ATTRIBUTES) return 70;

	// This test is likewise invoked before any user interaction.
	if (Data.Name != "new_terrain" || CanUndo() || CanRedo()) return 89;
	m_bModified = false;
	// Old version 1 (no detail chunk, existing weight and grass data).
	if (!LoadProject("qa_local_terrain") || Data.Resolution != 129 ||
		Data.Grass[64*129+64] != 204 || Data.H(64,64) != 2.f ||
		Data.Layers[0].Texture != "qa\\grid" || Data.Layers[0].HasNormal() ||
		Data.Layers[0].HasHeight()) return 71;
	Msg("* Brush QA: old project PASS (129, height=2, grass=204, no detail chunk)");

	NewResolution = 257;
	NewSize = 16.f;
	NewHeight = 0.f;
	NewTerrain();
	Data.Name = "brush_lab";
	Data.Shader = "default";
	Data.GameMtl = "default";
	Data.ThmTemplate = "builtin\\rgba";
	auto setLayer = [](STerrainLayer& layer, const char* name, float height)
	{
		layer.Name = name;
		layer.TileMeters = 1.65f;
		layer.HeightMeters = height;
		layer.NormalStrength = 1.f;
		const xr_string ref = xr_string("brush\\") + name;
		return layer.SetTexture(ref.c_str()) && layer.SetNormalTexture((ref + "_n").c_str()) &&
			layer.SetHeightTexture((ref + "_h").c_str());
	};
	if (!setLayer(Data.Layers[0], "earth", 0.016f) || !setLayer(Data.Layers[1], "asphalt", 0.012f))
		return 72;
	// Unused channels are deliberately left as ordinary colour swatches.
	Data.Layers[2].Name = "moss";
	Data.Layers[2].PreviewColor = 0xff576144;
	Data.Layers[3].Name = "sand";
	Data.Layers[3].PreviewColor = 0xffa79474;
	Brush = ETerrainBrush::Paint;
	BrushRadius = 2.f;
	PaintLayer = 1;
	PaintOpacity = 0.4f;
	PaintSoftness = 1.f;
	GrassOverlay = false;
	MaterialPreview = true;
	SmoothMaterials = false;
	m_CursorValid = true;
	m_Cursor.set(0.f, 0.f, 0.f);
	const auto original = Data.Weights;
	BeginStroke();
	const auto stamp = Data.Weights;
	for (int i = 0; i < 80; ++i) ApplyBrush(0.011f);
	MouseEnd({});
	if (stamp != Data.Weights || Data.W(128,128)[1] != 102 ||
		Data.W(144,128)[1] != 51 || Data.W(160,128)[1] != 0) return 73;
	Undo();
	if (original != Data.Weights) return 74;
	Redo();
	if (stamp != Data.Weights) return 75;
	Undo();
	Msg("* Brush QA: opacity=0.4, soft tip center/half/edge = 102/51/0; 80 idle frames + undo/redo PASS");

	auto sweep = [&](int steps)
	{
		m_Cursor.set(-6.f,0.f,0.f);
		BeginStroke();
		for (int i=1; i<=steps; ++i)
		{
			m_Cursor.set(-6.f + 12.f * float(i) / float(steps),0.f,0.f);
			ApplyBrush(1.f / float(steps));
		}
		MouseEnd({});
	};
	sweep(1);
	const auto sparse = Data.Weights;
	for (u32 x=32; x<=224; ++x) if (Data.W(x,128)[1] != 102) return 76;
	Undo();
	sweep(24);
	if (sparse != Data.Weights) return 77;
	Undo();
	Msg("* Brush QA: sparse 12 m stroke vs 24 segments bitwise identical, no gaps PASS");

	m_Cursor.set(0,0,0);
	for (int layer=1; layer<=3; ++layer) { PaintLayer = layer; BeginStroke(); MouseEnd({}); }
	const u8* w = Data.W(128,128);
	if (!w[0] || !w[1] || !w[2] || !w[3] || w[0]+w[1]+w[2]+w[3] != 255) return 78;
	Msg("* Brush QA: four channels = %u/%u/%u/%u PASS", w[0], w[1], w[2], w[3]);
	PaintOpacity = 1.f;
	PaintSoftness = 0.f;
	PaintLayer = 1;
	BeginStroke(); MouseEnd({});
	if (Data.W(160,128)[1] != 255 || Data.W(161,128)[1] != 0) return 79;
	m_Cursor.set(2.f,0.f,0.f);
	SmoothMaterials = true;
	BeginStroke(); MouseEnd({});
	if (Data.W(160,128)[1] == 255 || Data.W(161,128)[1] == 0) return 80;
	Undo();
	if (Data.W(160,128)[1] != 255 || Data.W(161,128)[1] != 0) return 81;
	Msg("* Brush QA: hard edge, Gaussian blend-only and undo PASS");

	// Create the actual sample through the same continuous brush as the viewport.
	NewTerrain();
	SmoothMaterials = false;
	PaintLayer = 1;
	BrushRadius = 1.95f;
	PaintSoftness = 0.44f;
	PaintOpacity = 1.f;
	m_CursorValid = true;
	for (int i=0; i<=64; ++i)
	{
		const float z = -8.f + i * 0.25f;
		m_Cursor.set(0.57f*std::sin(0.56f*z),0.f,z);
		if (!i) BeginStroke(); else ApplyBrush(1.f/60.f);
	}
	MouseEnd({});
	bool codes[256] = {};
	int unique = 0, feather = 0;
	for (u32 i=0; i<Data.Resolution*Data.Resolution; ++i)
	{
		const u8* v = Data.Weights.data()+4*i;
		if (v[0]+v[1]+v[2]+v[3] != 255 || Data.Heights[i] != 0.f || Data.Grass[i] != 0) return 82;
		if (!codes[v[1]]) { codes[v[1]]=true; ++unique; }
		if (v[1] && v[1] != 255) ++feather;
	}
	if (unique < 100 || !codes[0] || !codes[255] || feather < 500) return 83;
	const auto finalWeights = Data.Weights;
	if (!SaveProject() || !OpenMaterialExample()) return 84;
	if (finalWeights != Data.Weights || Data.Layers[0].NormalTexture != "brush\\earth_n" ||
		Data.Layers[1].HeightTexture != "brush\\asphalt_h" ||
		!Data.Layers[0].HasNormal() || !Data.Layers[1].HasNormal() ||
		!Data.Layers[0].HasHeight() || !Data.Layers[1].HasHeight() ||
		Data.Layers[0].HeightMeters != 0.016f || Data.Layers[1].HeightMeters != 0.012f) return 85;
	Msg("* Brush QA: 257x257, %d distinct weights, %d mixed samples, sum=255; save/reopen PASS", unique, feather);
	ExportTexSize = 1024;
	ExportStep = 2;
	if (!Export()) return 86;
	Msg("* Brush QA: object, DDS 1024 and layer manifest exported");
	m_CaptureRequested = true;
	return 0;
}

