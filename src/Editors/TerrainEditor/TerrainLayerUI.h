#pragma once
#include "TerrainData.h"

namespace TerrainLayerDetailUI
{
	inline bool DrawMap(STerrainLayer& layer, bool normal)
	{
		const auto& ref = normal ? layer.NormalTexture : layer.HeightTexture;
		const bool has = normal ? layer.HasNormal() : layer.HasHeight();
		bool modified = false;
		if (ImGui::BeginCombo(normal ? "Normal DDS" : "Height DDS", ref.empty() ? "None" : ref.c_str()))
		{
			static xr_vector<xr_string> known;
			static char filter[96]{};
			static bool listed = false;
			const bool refresh = ImGui::Button("Refresh DDS list");
			if (!listed || refresh)
			{
				known.clear();
				FS_FileSet files;
				FS.file_list(files, "$game_textures$", FS_ListFiles | FS_ClampExt, "*.dds");
				for (const auto& file : files)
				{
					const xr_string name = file.name;
					if (name.StartWith("ed\\") || name.StartWith("ui\\") || !STerrainLayer::IsDetailTextureRef(name.c_str()))
						continue;
					known.push_back(name);
				}
				listed = true;
			}
			ImGui::InputTextWithHint("##detail_search", "Find a DDS...", filter, sizeof(filter));
			if (ImGui::Selectable("None", ref.empty()) && !ref.empty())
				modified = normal ? layer.SetNormalTexture("") : layer.SetHeightTexture("");
			int shown = 0;
			for (const auto& name : known)
			{
				if (filter[0] && !strstr(name.c_str(), filter)) continue;
				if (++shown > 120) { ImGui::TextDisabled("Narrow the search..."); break; }
				if (ImGui::Selectable(name.c_str(), name == ref))
				{
					const bool ok = normal ? layer.SetNormalTexture(name.c_str()) : layer.SetHeightTexture(name.c_str());
					if (ok) modified = true;
					else ELog.DlgMsg(mtError, "Cannot read detail DDS: %s\nUse 2D RGB 24/32-bit, BC1/2/3, or 8-bit grayscale for height, up to 4096 px.", name.c_str());
				}
			}
			if (known.empty()) ImGui::TextDisabled("No compatible texture names in gamedata/textures.");
			ImGui::EndCombo();
		}
		if (!ref.empty() && !has && !modified) ImGui::TextColored(ImVec4(1.f, .65f, .27f, 1.f), "DDS missing or unsupported");
		return modified;
	}
}

// Caller supplies an ImGui ID for this layer. Returns true if the project changed.
inline bool DrawTerrainLayerDetail(STerrainLayer& layer)
{
	if (!ImGui::TreeNode("3D material detail")) return false;
	ImGui::TextWrapped("Normal: conventional RGB, green points up. Height: separate grayscale DDS. "
		"Both repeat at the layer's tile size. Packed X-Ray bump maps are not supported.");
	bool edited = TerrainLayerDetailUI::DrawMap(layer, true);
	ImGui::BeginDisabled(layer.NormalTexture.empty());
	edited |= ImGui::SliderFloat("Normal strength", &layer.NormalStrength, 0.f, 2.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	ImGui::EndDisabled();
	edited |= TerrainLayerDetailUI::DrawMap(layer, false);
	ImGui::BeginDisabled(layer.HeightTexture.empty());
	float cm = layer.HeightMeters * 100.f;
	if (ImGui::SliderFloat("Height relief", &cm, 0.f, 10.f, "%.1f cm", ImGuiSliderFlags_AlwaysClamp))
	{
		layer.HeightMeters = cm / 100.f;
		edited = true;
	}
	ImGui::EndDisabled();
	ImGui::TextWrapped("Preview and authoring metadata only. Export does not change the game's terrain shader.");
	ImGui::TreePop();
	return edited;
}
