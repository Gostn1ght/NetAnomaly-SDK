struct DrawVertex
{
	Fvector Position;
	u32 Color;
	Fvector2 UV;
};

struct Batch
{
	xr_vector<DrawVertex> Vertices;
	xr_vector<Fvector> Base;
	xr_vector<u32> Indices;
	xr_string Texture;
	u32 Tint = 0;
	int Layer = 0;
};

// One state per native workspace. Render transient geometry directly in the ImGui viewport.
struct Stage
{
	xr_vector<Batch> Batches;
	xr_map<xr_string, ComPtr<IDirect3DTexture9>> Textures;
	u32 Triangles = 0;
	bool Green = false, Wind = false, Wire = false;
	bool AutoFrame = true, Textured = true;
	float Breeze = .35f, Heading = 18, Speed = 1, Clock = 0;
	float Azimuth = .46f, Pitch = .16f, Range = 1, Span = 1, Ground = 0;
	Fvector Target = Point(0, 0, 0), Right, Up, Forward, Eye;
	ImVec2 Size, At, Offset;
	float Focus = 1;

	int Drag = -1;
	int MeshIndex = -1;
	xr_vector<u32> Selected;

	xr_vector<float> Weights;
	Fvector Pivot;
	float Shift[3] = {}, Rotation[3] = {}, Stretch[3] = {1, 1, 1};
	int Action = 0, Axis = -1;
	bool Soft = false;
	float Radius = .15f;
	ImVec2 Anchor;
	CEditableObject* Source = nullptr;


	void Clear()
	{
		Batches.clear();
		Triangles = 0;
		Selected.clear();

		Weights.clear();
		MeshIndex = -1;
		ResetDelta();
		Drag = -1;
		Source = nullptr;
	}

	void Fit(bool Reset = true)
	{
		Fbox Bounds;
		Bounds.invalidate();
		for (auto& B : Batches)
		{
			for (auto& V : B.Base)
			{
				Bounds.modify(V);
			}
		}
		if (!Triangles)
		{
			return;
		}
		Ground = Bounds.min.y;
		auto Extent = Fvector().sub(Bounds.max, Bounds.min);
		float Old = Span;
		Span = std::max({.001f, Extent.x, Extent.y, Extent.z});
		if (Reset)
		{
			Target.lerp(Bounds.min, Bounds.max, .5f);
			Range = Span * 1.94f;
			Radius = Span * .11f;
		}
		else if (Old < .00001f)
		{
			Range = Span * 1.94f;
		}
	}

	void Shade(Batch& B)
	{
		xr_vector<Fvector> Normals(B.Base.size(), Point(0, 0, 0));
		for (size_t I = 0; I < B.Indices.size(); I += 3)
		{
			auto A = B.Indices[I], D = B.Indices[I + 1], C = B.Indices[I + 2];
			auto N = Fvector().crossproduct(Fvector().sub(B.Base[D], B.Base[A]), Fvector().sub(B.Base[C], B.Base[A]));
			Normals[A].add(N);
			Normals[D].add(N);
			Normals[C].add(N);
		}
		const auto Light = Point(-.48f, .76f, -.44f);
		B.Vertices.resize(B.Base.size());
		for (size_t I = 0; I < B.Base.size(); ++I)
		{
			auto& Out = B.Vertices[I];
			Out.Position = B.Base[I];
			auto N = Normals[I].normalize_safe();
			float Lambert = N.dotproduct(Light);
			float H = std::clamp((Out.Position.y - Ground) / Span, 0.f, 1.f);
			float Sun = (.42f + .18f * H + .59f * std::max(0.f, Lambert) + .14f * std::max(0.f, N.y));
			if (Green && B.Layer > 0)
			{
				Sun = .36f + .35f * H + .5f * fabsf(Lambert) + .11f * sinf(31 * Out.Position.x / Span + 9 * H);
			}
			auto Channel = [&](int Shift, float White)
			{ return u32(std::clamp(float((B.Tint >> Shift) & 255) * Sun * White, 0.f, 255.f)) << Shift; };
			Out.Color = 0xff000000 | Channel(16, 1.04f) | Channel(8, 1.f) | Channel(0, .96f);
		}
	}

	void Populate(Growth& Model, bool Flora, bool Reset)
	{
		Clear();
		Green = Flora;
		for (int I = 0; I < 4; ++I)
		{
			const auto& Mesh = Model.Layers[I];
			if (Mesh.Faces.empty())
			{
				continue;
			}
			auto& B = Batches.emplace_back();
			B.Layer = I;
			B.Tint = Model.Colors[I];
			B.Texture = Model.Maps[I];
			B.Base = Mesh.Points;
			B.Vertices.resize(Mesh.Points.size());
			for (size_t J = 0; J < Mesh.Points.size(); ++J)
			{
				B.Vertices[J].UV = Mesh.UV[J];
			}
			B.Indices.reserve(Mesh.Faces.size() * 3);
			for (auto& Face : Mesh.Faces)
			{
				for (auto& P : Face.pv)
				{
					B.Indices.push_back(P.pindex);
				}
			}
			Triangles += u32(Mesh.Faces.size());
		}
		Fit(Reset || AutoFrame);
		for (auto& B : Batches)
		{
			Shade(B);
		}
	}

	void Load(CEditableObject& Object, bool Flora, bool Reset = true)
	{
		Clear();
		Green = Flora;

		Source = &Object;
		for (auto* Mesh : Object.Meshes())
		{
			auto& B = Batches.emplace_back();
			B.Base.assign(Mesh->Vertices(), Mesh->Vertices() + Mesh->GetVCount());
			B.Vertices.resize(B.Base.size());
			B.Tint = Flora ? 0x887155 : 0xbfc6ce;
			B.Indices.reserve(3 * Mesh->GetFCount());
			for (u32 I = 0; I < Mesh->GetFCount(); ++I)
			{
				const Fvector2* UV[3] = {};
				if (!Mesh->m_VMRefs.empty() && Mesh->m_VMaps.size())
				{
					Mesh->GetFaceTC(I, UV);
				}
				for (int J = 0; J < 3; ++J)
				{
					auto Index = Mesh->Faces()[I].pv[J].pindex;
					B.Indices.push_back(Index);
					if (UV[J])
					{
						B.Vertices[Index].UV = *UV[J];
					}
				}
			}
			Triangles += Mesh->GetFCount();
			if (Mesh->GetFCount() && Mesh->GetSurfFaces().size() == 1)
			{
				auto* Surface = Mesh->GetSurfaceByFaceID(0);
				if (Surface && Surface->m_Texture.size())
				{
					B.Texture = *Surface->m_Texture;
					B.Tint = 0x9e978b;
					B.Layer = B.Texture.Contains("leaf") || B.Texture.Contains("needl") || B.Texture.Contains("cluster") || B.Texture.Contains("detail") || B.Texture.Contains("petal");
					if (B.Layer)
					{
						B.Tint = 0x798061;
					}
				}
			}
		}
		Fit(Reset);
		for (auto& B : Batches)
		{
			Shade(B);
		}
	}

	void Camera()
	{
		Right = Point(cosf(Azimuth), 0, -sinf(Azimuth));
		Forward = Point(sinf(Azimuth) * cosf(Pitch), -sinf(Pitch), cosf(Azimuth) * cosf(Pitch));
		Up.crossproduct(Forward, Right);
		Eye = Along(Target, Forward, -Range);
		Focus = std::min(Size.x, Size.y) * 1.48f;
	}

	ImVec2 Project(Fvector V) const
	{
		V.sub(Eye);
		float Z = V.dotproduct(Forward);
		if (Z <= .00001f)
		{
			return {-1.e5f, -1.e5f};
		}
		return {At.x + Size.x * .5f + Focus * V.dotproduct(Right) / Z, At.y + Size.y * .5f - Focus * V.dotproduct(Up) / Z};
	}

	void WindFrame(float Dt)
	{
		Clock += Dt * Speed;
		const float Force = Wind ? Breeze : 0;
		auto Dir = Radial(deg2rad(Heading));
		const float Wave = .52f + .35f * sinf(2.4f * Clock) + .13f * sinf(4.3f * Clock);
		for (auto& B : Batches)
		{
			for (size_t I = 0; I < B.Base.size(); ++I)
			{
				const auto& P = B.Base[I];
				float H = std::clamp((P.y - Ground) / Span, 0.f, 1.f);
				float Phase = P.dotproduct(Dir) / Span;
				const float Motion = Wave * .102f * H * H + .022f * H * sinf(3.1f * Clock - 5.f * Phase + H * 7.f);
				const float Flutter = B.Layer ? .0038f * H * sinf(11.f * Clock + Phase * 46.f + H * 33.f) : 0.f;
				B.Vertices[I].Position = Along(P, Dir, Span * Force * (Motion + Flutter));
				B.Vertices[I].Position.y += Span * Force * (Flutter - .004f * Wave * H * H);
			}
		}
	}

	IDirect3DTexture9* Texture(IDirect3DDevice9* Gpu, const xr_string& Key)
	{
		if (Key.empty() || Key.Contains("..") || Key.Contains(":"))
		{
			return nullptr;
		}
		if (auto It = Textures.find(Key); It != Textures.end())
		{
			return It->second.Get();
		}
		auto& Slot = Textures[Key];
		std::ifstream Input(("gamedata\\textures\\" + Key + ".dds").c_str(), std::ios::binary);
		u32 H[32] = {};
		if (!Input.read(reinterpret_cast<char*>(H), 128) || H[0] != 0x20534444 || H[1] != 124)
		{
			return nullptr;
		}
		u32 W = H[4], Height = H[3], Mips = std::clamp(H[7], 1u, 15u);
		if (!W || !Height || W > 16384 || Height > 16384)
		{
			return nullptr;
		}
		auto Format = D3DFORMAT(H[21]);
		if (Format != D3DFMT_DXT5 && Format != D3DFMT_DXT1 && Format != D3DFMT_DXT3)
		{
			if (H[22] != 32 || H[23] != 0xff0000)
			{
				return nullptr;
			}
			Format = D3DFMT_A8R8G8B8;
		}
		const bool Raw = Format == D3DFMT_A8R8G8B8;
		auto Stride = [&]()
		{ return Raw ? W * 4 : ((W + 3) / 4) * (Format == D3DFMT_DXT1 ? 8 : 16); };
		auto Rows = [&]()
		{ return Raw ? Height : (Height + 3) / 4; };
		auto Next = [&]()
		{W=std::max(W/2,1u);Height=std::max(Height/2,1u); };
		while (std::max(W, Height) > 1024 && Mips > 1)
		{
			Input.seekg(Stride() * Rows(), std::ios::cur);
			Next();
			--Mips;
		}
		if (std::max(W, Height) > 2048)
		{
			return nullptr;
		}
		ComPtr<IDirect3DTexture9> Loaded;
		if (FAILED(Gpu->CreateTexture(W, Height, Mips, 0, Format, D3DPOOL_MANAGED, &Loaded, nullptr)))
		{
			return nullptr;
		}
		for (u32 I = 0; I < Mips; ++I)
		{
			D3DLOCKED_RECT Lock;
			if (FAILED(Loaded->LockRect(I, &Lock, nullptr, 0)))
			{
				return nullptr;
			}
			if (Lock.Pitch >= int(Stride()))
			{
				for (u32 J = 0; J < Rows(); ++J)
				{
					Input.read(static_cast<char*>(Lock.pBits) + J * Lock.Pitch, Stride());
				}
			}
			Loaded->UnlockRect(I);
			if (!Input || Lock.Pitch < int(Stride()))
			{
				return nullptr;
			}
			Next();
		}
		Slot = Loaded;
		return Slot.Get();
	}

#include "DirectEdit.inl"

	void Paint()
	{
		auto& Rt = UI->Views[0].RTFreez;
		if (!Rt || !Rt->pSurface || !Rt->pSurface->GetRawTexture())
		{
			return;
		}
		ComPtr<IDirect3DDevice9> Gpu;
		auto* R = static_cast<IDirect3DTexture9*>(Rt->pSurface->GetRawTexture());
		if (FAILED(R->GetDevice(&Gpu)))
		{
			return;
		}
		ComPtr<IDirect3DSurface9> TargetSurface, Depth, Temporary;
		D3DSURFACE_DESC Info = {};
		if (FAILED(Gpu->GetRenderTarget(0, &TargetSurface)) || FAILED(TargetSurface->GetDesc(&Info)))
		{
			return;
		}
		int X = int(At.x - Offset.x), Y = int(At.y - Offset.y);
		if (X < 0 || Y < 0 || X >= int(Info.Width) || Y >= int(Info.Height))
		{
			return;
		}
		u32 W = std::min(u32(Size.x), Info.Width - X), H = std::min(u32(Size.y), Info.Height - Y);
		if (!W || !H)
		{
			return;
		}
		ComPtr<IDirect3DStateBlock9> Saved;
		if (FAILED(Gpu->CreateStateBlock(D3DSBT_ALL, &Saved)) || FAILED(Saved->Capture()))
		{
			return;
		}
		D3DVIEWPORT9 Old = {};
		Gpu->GetViewport(&Old);
		D3DVIEWPORT9 Viewport = {DWORD(X), DWORD(Y), W, H, 0.f, 1.f};
		if (FAILED(Gpu->GetDepthStencilSurface(&Depth)))
		{
			if (FAILED(Gpu->CreateDepthStencilSurface(Info.Width, Info.Height, D3DFMT_D16, Info.MultiSampleType, Info.MultiSampleQuality, TRUE, &Temporary, nullptr)))
			{
				return;
			}
			Gpu->SetDepthStencilSurface(Temporary.Get());
		}
		Gpu->SetViewport(&Viewport);
		Gpu->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		Gpu->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1, 0);
		Gpu->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
		Gpu->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		Gpu->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		Gpu->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		Gpu->SetRenderState(D3DRS_LIGHTING, FALSE);
		Gpu->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		Gpu->SetRenderState(D3DRS_FILLMODE, Wire ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
		Gpu->SetRenderState(D3DRS_CLIPPING, TRUE);
		Gpu->SetRenderState(D3DRS_ALPHAREF, 93);
		Gpu->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
		Gpu->SetVertexShader(nullptr);
		Gpu->SetPixelShader(nullptr);
		Gpu->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		D3DMATRIX Identity = {}, View = {}, Projection = {};
		Identity._11 = Identity._22 = Identity._33 = Identity._44 = 1.f;
		View._11 = Right.x;
		View._21 = Right.y;
		View._31 = Right.z;
		View._41 = -Right.dotproduct(Eye);
		View._12 = Up.x;
		View._22 = Up.y;
		View._32 = Up.z;
		View._42 = -Up.dotproduct(Eye);
		View._13 = Forward.x;
		View._23 = Forward.y;
		View._33 = Forward.z;
		View._43 = -Forward.dotproduct(Eye);
		View._44 = 1;
		float Front = std::max(Span * .0004f, Range * .005f), Back = Range + Span * 100.f;
		Projection._11 = 2 * Focus / W;
		Projection._22 = 2 * Focus / H;
		Projection._33 = Back / (Back - Front);
		Projection._34 = 1;
		Projection._43 = -Front * Projection._33;
		Gpu->SetTransform(D3DTS_WORLD, &Identity);
		Gpu->SetTransform(D3DTS_VIEW, &View);
		Gpu->SetTransform(D3DTS_PROJECTION, &Projection);
		Gpu->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		Gpu->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		Gpu->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		for (auto& B : Batches)
		{
			if (B.Indices.empty())
			{
				continue;
			}
			auto* Map = Textured ? Texture(Gpu.Get(), B.Texture) : nullptr;
			Gpu->SetTexture(0, Map);
			Gpu->SetRenderState(D3DRS_ALPHATESTENABLE, Map != nullptr);
			Gpu->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
			Gpu->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
			Gpu->SetTextureStageState(0, D3DTSS_COLOROP, Map ? D3DTOP_MODULATE2X : D3DTOP_SELECTARG1);
			Gpu->SetTextureStageState(0, D3DTSS_ALPHAARG1, Map ? D3DTA_TEXTURE : D3DTA_DIFFUSE);
			Gpu->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
			for (size_t I = 0; I < B.Indices.size(); I += 3 * 48000)
			{
				UINT Count = UINT(std::min<size_t>(48000, (B.Indices.size() - I) / 3));
				Gpu->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, UINT(B.Vertices.size()), Count, B.Indices.data() + I, D3DFMT_INDEX32, B.Vertices.data(), sizeof(DrawVertex));
			}
		}
		if (Temporary)
		{
			Gpu->SetDepthStencilSurface(nullptr);
		}
		Saved->Apply();
		Gpu->SetViewport(&Old);
	}

	void DrawScene(bool Modeling)
	{
		ImGuiWindowClass Config;
		Config.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_HiddenTabBar | ImGuiDockNodeFlags_NoDockingOverMe | ImGuiDockNodeFlags_NoDockingOverOther;
		ImGui::SetNextWindowClass(&Config);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
		bool Visible = ImGui::Begin("Render##0", nullptr, ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
		ImGui::PopStyleVar();
		if (!Visible)
		{
			ImGui::End();
			return;
		}
		UI->CurrentView().m_Camera.SetNavigationCanvas(nullptr);
		At = ImGui::GetCursorScreenPos();
		Size = ImGui::GetContentRegionAvail();
		Offset = ImGui::GetWindowViewport()->Pos;
		if (Size.x < 50 || Size.y < 50)
		{
			ImGui::End();
			return;
		}
		auto& IO = ImGui::GetIO();
		ImGui::InvisibleButton("##turntable", Size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
		const bool Hover = ImGui::IsItemHovered();
		if (Hover)
		{
			if (ImGui::IsMouseClicked(2))
			{
				Drag = IO.KeyShift ? 1 : 0;
			}
			else if (!Modeling && ImGui::IsMouseClicked(0))
			{
				Drag = 0;
			}
			else if (!Modeling && ImGui::IsMouseClicked(1))
			{
				Drag = 1;
			}
			if (IO.MouseWheel != 0)
			{
				AutoFrame = false;
			}
			Range = std::clamp(Range * powf(.84f, IO.MouseWheel), Span * .025f, Span * 34.f);
			if (!IO.WantTextInput && (ImGui::IsKeyPressed(ImGuiKey_Home) || ImGui::IsKeyPressed(ImGuiKey_F)))
			{
				AutoFrame = true;
				Fit();
			}
			if (!IO.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Keypad1))
			{
				Azimuth = 0;
				Pitch = 0;
			}
			if (!IO.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Keypad3))
			{
				Azimuth = -1.570796f;
				Pitch = 0;
			}
			if (!IO.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Keypad7))
			{
				Azimuth = 0;
				Pitch = 1.570795f;
			}
		}
		if (!IO.MouseDown[0] && !IO.MouseDown[1] && !IO.MouseDown[2])
		{
			Drag = -1;
		}
		Camera();
		if (Drag == 0)
		{
			Azimuth -= IO.MouseDelta.x * .009f;
			Pitch = std::clamp(Pitch + IO.MouseDelta.y * .009f, -1.55f, 1.55f);
		}
		if (Drag == 1)
		{
			AutoFrame = false;
			Target.mad(Right, -IO.MouseDelta.x * Range / Focus).mad(Up, IO.MouseDelta.y * Range / Focus);
		}
		Camera();
		if (Green)
		{
			WindFrame(std::min(.06f, IO.DeltaTime));
		}
		auto* Canvas = ImGui::GetWindowDrawList();
		ImVec2 End(At.x + Size.x, At.y + Size.y);
		Canvas->PushClipRect(At, End, true);
		const ImU32 Sky = Green ? IM_COL32(73, 98, 116, 255) : IM_COL32(42, 44, 48, 255);
		const ImU32 Horizon = Green ? IM_COL32(195, 204, 194, 255) : IM_COL32(66, 69, 74, 255);
		const ImU32 Floor = Green ? IM_COL32(92, 105, 83, 255) : IM_COL32(49, 51, 54, 255);
		ImVec2 Divide(At.x, At.y + Size.y * .66f);
		Canvas->AddRectFilledMultiColor(At, {End.x, Divide.y}, Sky, Sky, Horizon, Horizon);
		Canvas->AddRectFilledMultiColor(Divide, End, Horizon, Horizon, Floor, Floor);
		if (Triangles)
		{
			auto Root = Project(Point(Target.x, Ground, Target.z));
			for (int K = 1; K <= 22; ++K)
			{
				float Scale = Span * Focus / Range * (.04f + .014f * K);
				Canvas->AddEllipseFilled({Root.x + Scale * .24f, Root.y}, ImVec2(Scale, Scale * .18f), IM_COL32(15, 21, 17, 9), 0.f, 48);
			}
			Canvas->AddCallback([](const ImDrawList*, const ImDrawCmd* Command)
								{ static_cast<Stage*>(Command->UserCallbackData)->Paint(); },
								this);
		}
		if (Modeling)
		{
			Tools3D(Hover, Canvas);
		}
		auto Text = [&](float Y, const char* Line)
		{
			auto Extent = ImGui::CalcTextSize(Line);
			Canvas->AddRectFilled({At.x + 10, Y}, {At.x + 25 + Extent.x, Y + Extent.y + 9}, IM_COL32(23, 26, 29, 216), 3);
			Canvas->AddText({At.x + 17, Y + 4}, IM_COL32(239, 234, 216, 255), Line);
		};
		char Caption[256];
		xr_sprintf(Caption, "%s    |    %u %s     %s", Green ? Label("Botany", u8"Растительность"_ui) : Label("Studio", u8"Мастерская"_ui), Triangles, Label("triangles", u8"треугольников"_ui), Wire ? Label("Wire", u8"Каркас"_ui) : "");
		Text(At.y + 10, Caption);
		Text(End.y - ImGui::GetFontSize() - 20, Modeling ? Label("LMB select   Shift add   MMB orbit   Shift MMB pan   G/R/S   X/Y/Z   F frame", u8"ЛКМ выбор   Shift добавить   СКМ орбита   Shift СКМ панорама   G/R/S   X/Y/Z   F в кадр"_ui) : Label("LMB orbit    RMB pan    Wheel zoom    F frame", u8"ЛКМ орбита    ПКМ панорама    Колесо масштаб    F в кадр"_ui));
		Canvas->PopClipRect();
		ImGui::End();
	}
};
