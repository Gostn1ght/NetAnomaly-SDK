#include "stdafx.h"
#include "TerrainWeights.h"
#include "TerrainLayerUI.h"

namespace
{
	constexpr int Resolutions[] = { 129, 257, 513, 1025, 2049 };
	constexpr const char* ResolutionNames[] = { "129", "257", "513", "1025", "2049" };
	constexpr int ExportSteps[] = { 1, 2, 4 };
	constexpr const char* ExportStepNames[] = { "1 (full)", "2", "4" };
	constexpr int TexSizes[] = { 1024, 2048, 4096 };
	constexpr const char* TexSizeNames[] = { "1024", "2048", "4096" };

	template<size_t N>
	int IndexOf(const int (&values)[N], int value)
	{
		for (size_t i = 0; i < N; ++i)
			if (values[i] == value)
				return int(i);
		return 0;
	}

	bool InputString(const char* label, xr_string& value)
	{
		char buffer[256];
		xr_strcpy(buffer, value.c_str());
		if (!ImGui::InputText(label, buffer, sizeof(buffer))) return false;
		value = buffer;
		return true;
	}
}

void UILeftBarForm::Draw()
{
	if (ImGui::Begin("Terrain", nullptr))
	{
		DrawProject();
		if (ImGui::Checkbox("3D material preview", &TTools->MaterialPreview))
			TTools->InvalidateRender();
		if (TTools->MaterialPreview && !TTools->MaterialDrawn() && !TTools->GrassOverlay)
			ImGui::TextDisabled("Flat view / awaiting visible terrain");
		DrawBrush();
		DrawLayers();
		DrawExport();

		ImGui::Separator();
		if (TTools->CursorValid())
		{
			const Fvector& c = TTools->Cursor();
			ImGui::Text("Cursor: %.1f, %.1f  height %.2f m", c.x, c.z, c.y);
		}
		ImGui::TextDisabled("LMB - brush, Shift+mouse - camera");
	}
	ImGui::End();
}

void UILeftBarForm::DrawProject()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader("Project"))
		return;

	CTerrainData& data = TTools->Data;
	xr_strcpy(m_NameBuffer, data.Name.c_str());
	if (ImGui::InputText("Name", m_NameBuffer, sizeof(m_NameBuffer), ImGuiInputTextFlags_CharsNoBlank))
	{
		data.Name = m_NameBuffer;
		TTools->Modified();
	}

	if (GetFileAttributesA(TTools->ProjectPath("brush_lab").c_str()) != INVALID_FILE_ATTRIBUTES && ImGui::Button("Open brush lab"))
		TTools->OpenMaterialExample();
	ImGui::TextDisabled("Name: A-Z, 0-9, dash or underscore");
	ImGui::Text("Grid %u x %u, %.0f m, cell %.2f m", data.Resolution, data.Resolution, data.Size, data.IsValid() ? data.CellSize() : 0.f);

	if (ImGui::TreeNode("New terrain"))
	{
		int res = IndexOf(Resolutions, TTools->NewResolution);
		if (ImGui::Combo("Resolution", &res, ResolutionNames, IM_ARRAYSIZE(ResolutionNames)))
			TTools->NewResolution = Resolutions[res];
		ImGui::InputFloat("Size, m", &TTools->NewSize, 16.f, 128.f, "%.0f");
		ImGui::InputFloat("Base height, m", &TTools->NewHeight, 1.f, 10.f, "%.1f");
		TTools->NewSize = std::clamp(TTools->NewSize, 16.f, 8192.f);

		if (ImGui::Button("Create"))
			ExecCommand(COMMAND_CLEAR);
		ImGui::TreePop();
	}

	if (ImGui::Button("Save"))
	{
		ExecCommand(COMMAND_SAVE);
		m_ProjectsListed = false;
	}
	ImGui::SameLine();
	if (ImGui::Button("Undo"))
		TTools->Undo();
	ImGui::SameLine();
	if (ImGui::Button("Redo"))
		TTools->Redo();

	if (ImGui::TreeNode("Open"))
	{
		if (!m_ProjectsListed || ImGui::Button("Refresh"))
		{
			TTools->ListProjects(m_Projects);
			m_ProjectsListed = true;
		}

		for (const xr_string& name : m_Projects)
		{
			if (ImGui::Selectable(name.c_str()))
				TTools->LoadProject(name.c_str());
		}
		ImGui::TreePop();
	}
}

void UILeftBarForm::DrawBrush()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader("Brush"))
		return;

	int brush = int(TTools->Brush);
	ImGui::RadioButton("Raise", &brush, int(ETerrainBrush::Raise)); ImGui::SameLine();
	ImGui::RadioButton("Lower", &brush, int(ETerrainBrush::Lower)); ImGui::SameLine();
	ImGui::RadioButton("Smooth", &brush, int(ETerrainBrush::Smooth));
	ImGui::RadioButton("Flatten", &brush, int(ETerrainBrush::Flatten)); ImGui::SameLine();
	ImGui::RadioButton("Noise", &brush, int(ETerrainBrush::Noise)); ImGui::SameLine();
	if (ImGui::RadioButton("Paint", &brush, int(ETerrainBrush::Paint))) TTools->SetGrassOverlay(false);
	if (ImGui::RadioButton("Grass density", &brush, int(ETerrainBrush::Grass)))
		TTools->SetGrassOverlay(true);
	TTools->Brush = ETerrainBrush(brush);
	bool overlay = TTools->GrassOverlay;
	ImGui::SameLine();
	if (ImGui::Checkbox("Heat map", &overlay))
		TTools->SetGrassOverlay(overlay);
	if (TTools->Brush == ETerrainBrush::Grass)
	{
		ImGui::SliderInt("Target", &TTools->GrassPercent, 0, 100, "%d%%");
		if (ImGui::Button("Erase")) TTools->GrassPercent = 0;
		ImGui::SameLine();
		if (ImGui::Button("Sparse")) TTools->GrassPercent = 20;
		ImGui::SameLine();
		if (ImGui::Button("Dense")) TTools->GrassPercent = 100;
		ImGui::TextWrapped("Green = dense. Save this project, then apply it to grass slots in Level Editor > Detail Objects.");
		if (TTools->CursorValid())
		{
			float gx, gz;
			const auto& p = TTools->Cursor();
			const auto& data = TTools->Data;
			if (data.WorldToGrid(p.x, p.z, gx, gz))
			{
				const u32 i = u32(gz + 0.5f) * data.Resolution + u32(gx + 0.5f);
				ImGui::Text("Under brush: %.0f%%", data.Grass[i] * (100.f / 255.f));
			}
		}
	}

	const float minRadius = TTools->Data.IsValid() ? std::max(.01f, TTools->Data.CellSize()) : .5f;
	const float maxRadius = std::max(200.f, minRadius*2.f);
	TTools->BrushRadius = std::clamp(TTools->BrushRadius,minRadius,maxRadius);
	ImGui::SliderFloat("Radius, m", &TTools->BrushRadius, minRadius, maxRadius, "%.2f",
		ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
	if (TTools->Brush == ETerrainBrush::Paint)
	{
		auto& data = TTools->Data;
		ImGui::Checkbox("Blend edges only", &TTools->SmoothMaterials);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Smooth the four material channels. Height and grass stay intact.");
		if (ImGui::Button("Soft soil")) { TTools->PaintSoftness = .88f; TTools->PaintOpacity = .62f; TTools->SmoothMaterials = false; }
		ImGui::SameLine();
		if (ImGui::Button("Road")) { TTools->PaintSoftness = .25f; TTools->PaintOpacity = 1.f; TTools->SmoothMaterials = false; }
		ImGui::SameLine();
		if (ImGui::Button("Feather")) { TTools->PaintSoftness = .72f; TTools->PaintOpacity = .8f; TTools->SmoothMaterials = true; }
		int opacity = int(TTools->PaintOpacity * 100.f + .5f);
		int softness = int(TTools->PaintSoftness * 100.f + .5f);
		if (ImGui::SliderInt("Opacity", &opacity, 1, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
			TTools->PaintOpacity = opacity / 100.f;
		if (ImGui::SliderInt("Softness", &softness, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp))
			TTools->PaintSoftness = softness / 100.f;
		if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive())
		{
			if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) TTools->BrushRadius = std::max(minRadius, TTools->BrushRadius / 1.15f);
			if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) TTools->BrushRadius = std::min(maxRadius, TTools->BrushRadius * 1.15f);
		}
		const float pixels = std::max(36.f, std::min(67.f, (ImGui::GetContentRegionAvail().x - 30.f) / 4.f));
		float under[4] = {};
		if (TTools->CursorValid())
		{
			const auto& point = TTools->Cursor();
			float gx, gz;
			if (data.WorldToGrid(point.x, point.z, gx, gz)) data.WeightsAt(gx, gz, under);
		}
		for (int l = 0; l < 4; ++l)
		{
			if (l) ImGui::SameLine(0, 6.f);
			ImGui::PushID(l);
			const auto& layer = data.Layers[l];
			const ImVec2 p = ImGui::GetCursorScreenPos();
			if (ImGui::InvisibleButton("material", ImVec2(pixels,pixels + ImGui::GetTextLineHeight() + 5.f)))
			{
				TTools->PaintLayer = l;
				TTools->SmoothMaterials = false;
			}
			auto* draw = ImGui::GetWindowDrawList();
			const bool hovered = ImGui::IsItemHovered();
			const bool active = l == TTools->PaintLayer && !TTools->SmoothMaterials;
			const u32 border = active ? IM_COL32(241,183,77,255) : hovered ? IM_COL32(191,203,210,255) : IM_COL32(72,81,91,255);
			constexpr int tiles = 22;
			for (int y = 0; y < tiles; ++y)
				for (int x = 0; x < tiles; ++x)
				{
					const float cell = pixels / float(tiles);
					const u32 c = layer.Sample(float(x) / tiles * layer.TileMeters, -float(y) / tiles * layer.TileMeters);
					draw->AddRectFilled({p.x + x*cell,p.y + y*cell}, {p.x + (x+1)*cell+.15f,p.y + (y+1)*cell+.15f},
						IM_COL32(color_get_R(c),color_get_G(c),color_get_B(c),255));
				}
			draw->AddRect(p, {p.x + pixels,p.y + pixels}, border, 1.f, 0, active ? 2.5f : 1.f);
			char label[20];
			if (TTools->CursorValid())
				xr_sprintf(label,"%c %d%%","RGBA"[l],int(under[l] * 100.f + .5f));
			else
				xr_sprintf(label,"%c  %d","RGBA"[l],l+1);
			draw->AddText({p.x,p.y + pixels + 3.f}, active ? border : ImGui::GetColorU32(ImGuiCol_Text),label);
			if (hovered) ImGui::SetTooltip("%s\n%s\nRepeat: %.2f m",layer.Name.c_str(),
				layer.Texture.empty() ? "Solid colour" : layer.Texture.c_str(), layer.TileMeters);
			ImGui::PopID();
		}
		const auto& current = data.Layers[TTools->PaintLayer];
		ImGui::TextWrapped("Active: %s", TTools->SmoothMaterials ? "Smooth transitions" : current.Name.c_str());
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		const auto maxWidth = ImGui::GetContentRegionAvail().x;
		ImGui::Dummy({maxWidth, 34.f});
		auto* list = ImGui::GetWindowDrawList();
		list->AddRectFilled(pos,{pos.x+maxWidth,pos.y+30.f},IM_COL32(26,30,34,255),4.f);
		for (int step=0; step < 80; ++step)
		{
			const float alpha = TTools->PaintOpacity * TerrainWeights::Tip(std::fabs((step+.5f)/40.f-1.f),TTools->PaintSoftness);
			const float width = maxWidth/80.f;
			list->AddRectFilled({pos.x+step*width,pos.y+29.f-alpha*27.f},{pos.x+(step+1)*width+.15f,pos.y+29.f},IM_COL32(93,187,172,212));
		}
		ImGui::TextWrapped("[ ] size. One stroke, one opacity. Release and paint again to build up.");
		if (data.IsValid() && TTools->BrushRadius * TTools->PaintSoftness < data.CellSize() * 1.5f)
			ImGui::TextWrapped("For a softer edge increase radius or grid resolution.");
	}
	else
	{
		ImGui::SliderFloat("Strength", &TTools->BrushStrength, 0.05f, 50.f, "%.2f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
		ImGui::SliderFloat("Falloff", &TTools->BrushFalloff, 0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	}


}

void UILeftBarForm::DrawLayers()
{
	if (!ImGui::CollapsingHeader("Layers"))
		return;

	CTerrainData& data = TTools->Data;
	for (u32 l = 0; l < CTerrainData::LayerCount; ++l)
	{
		ImGui::PushID(int(l));
		STerrainLayer& layer = data.Layers[l];

		float color[3] = { color_get_R(layer.PreviewColor) / 255.f, color_get_G(layer.PreviewColor) / 255.f, color_get_B(layer.PreviewColor) / 255.f };
		if (ImGui::ColorEdit3("##color", color, ImGuiColorEditFlags_NoInputs))
		{
			layer.PreviewColor = color_rgba(u32(color[0] * 255.f), u32(color[1] * 255.f), u32(color[2] * 255.f), 255);
			TTools->Modified();
			TTools->InvalidateRender();
		}
		ImGui::SameLine();
		if (InputString("##name", layer.Name)) TTools->Modified();
		if (ImGui::BeginCombo("DDS", layer.Texture.empty() ? "Solid colour" : layer.Texture.c_str()))
		{
			static xr_vector<xr_string> textures;
			static char filter[96]{};
			if (textures.empty() || ImGui::Button("Refresh DDS list"))
			{
				textures.clear();
				FS_FileSet files;
				FS.file_list(files, "$game_textures$", FS_ListFiles | FS_ClampExt, "*.dds");
				for (const auto& file : files)
				{
					const xr_string name = file.name;
					if (name.find("_bump") == xr_string::npos && name.find("_mask") == xr_string::npos &&
						!name.StartWith("ed\\") && !name.StartWith("ui\\") && name.size() <= 160)
						textures.push_back(name);
				}
			}
			ImGui::InputTextWithHint("##find", "Find texture...", filter, sizeof(filter));
			auto apply = [&](const char* name)
			{
				if (!layer.SetTexture(name))
				{
					ELog.DlgMsg(mtError, "Cannot read DDS: %s", name);
					return;
				}
				TTools->Modified();
				TTools->InvalidateRender();
			};
			if (ImGui::Selectable("Solid colour", layer.Texture.empty())) apply("");
			int shown = 0;
			for (const auto& name : textures)
			{
				if (filter[0] && !strstr(name.c_str(), filter)) continue;
				if (++shown > 120) { ImGui::TextDisabled("Narrow the search..."); break; }
				if (ImGui::Selectable(name.c_str(), name == layer.Texture)) apply(name.c_str());
			}
			ImGui::EndCombo();
		}
		if (!layer.Texture.empty())
		{
			if (layer.Pixels.empty()) ImGui::TextColored(ImVec4(1.f, 0.5f, 0.25f, 1.f), "Missing DDS; colour fallback");
			if (ImGui::SliderFloat("Tile, m", &layer.TileMeters, 0.25f, 512.f, "%.2f",
				ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp))
			{
				TTools->Modified();
				TTools->InvalidateRender();
			}
		}
		if (DrawTerrainLayerDetail(layer))
		{
			TTools->Modified();
			TTools->InvalidateRender();
		}
		ImGui::Separator();
		ImGui::PopID();
	}
	ImGui::TextDisabled("Mask channels: R, G, B, A = layers 1-4");
}

void UILeftBarForm::DrawExport()
{
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	if (!ImGui::CollapsingHeader("Export"))
		return;

	CTerrainData& data = TTools->Data;
	if (InputString("Shader", data.Shader)) TTools->Modified();
	if (InputString("Game material", data.GameMtl)) TTools->Modified();
	if (InputString("Thm template", data.ThmTemplate)) TTools->Modified();
	if (ImGui::Button("Use neutral RGBA THM"))
	{
		data.ThmTemplate = "builtin\\rgba";
		TTools->Modified();
	}
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use when no game template is available. Saves a colour/weight pair, not a game shader.");

	int step = IndexOf(ExportSteps, TTools->ExportStep);
	if (ImGui::Combo("Mesh step", &step, ExportStepNames, IM_ARRAYSIZE(ExportStepNames)))
		TTools->ExportStep = ExportSteps[step];

	int tex = IndexOf(TexSizes, TTools->ExportTexSize);
	if (ImGui::Combo("Texture size", &tex, TexSizeNames, IM_ARRAYSIZE(TexSizeNames)))
		TTools->ExportTexSize = TexSizes[tex];

	ImGui::TextDisabled("Object: %s", TTools->ObjectRef().c_str());

	if (ImGui::Button("Export"))
		TTools->Export();
	ImGui::SameLine();
	if (ImGui::Button("Save to Level Library"))
		TTools->ExportToLevelLibrary();
}
