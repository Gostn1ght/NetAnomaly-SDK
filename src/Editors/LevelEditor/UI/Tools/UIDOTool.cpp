#include "stdafx.h"

namespace
{
	struct TerrainDensityMap
	{
		u32 width = 0;
		float meters = 0;
		xr_vector<u8> pixels;
		bool Read(const char* name)
		{
			string_path path{};
			FS.update_path(path, "$server_data_root$", name);
			if (!FS.TryLoad(path)) return false;
			IReader* source = FS.r_open(path);
			if (!source) return false;
			bool ok = false;
			// Optional chGrass in TerrainEditor v1: resolution, size, row-major density.
			if (IReader* chunk = source->open_chunk(0x0006))
			{
				if (chunk->length() >= 8)
				{
					width = chunk->r_u32();
					meters = chunk->r_float();
					if (width >= 2 && width <= 2049 && meters >= 1.f && meters <= 8192.f &&
						chunk->length() == 8 + width * width)
					{
						pixels.resize(width * width);
						chunk->r(pixels.data(), width * width);
						ok = true;
					}
				}
				chunk->close();
			}
			FS.r_close(source);
			return ok;
		}

		u16 Sample(float x, float z, u16 old) const
		{
			const float gx = (x / meters + 0.5f) * (width - 1);
			const float gz = (z / meters + 0.5f) * (width - 1);
			if (!(gx >= 0 && gx <= width - 1 && gz >= 0 && gz <= width - 1)) return old;
			const u32 x0 = std::min(u32(gx), width - 2), z0 = std::min(u32(gz), width - 2);
			const float fx = gx - x0, fz = gz - z0;
			const u32 i = z0 * width + x0;
			const float p0 = pixels[i] * (1.f - fx) + pixels[i + 1] * fx;
			const float p1 = pixels[i + width] * (1.f - fx) + pixels[i + width + 1] * fx;
			return u16((p0 * (1.f - fz) + p1 * fz) / 17.f + 0.5f);
		}
	};

	bool WriteSlotDensity(DetailSlot& slot, int id, float x0, float z0,
		const TerrainDensityMap* map, int target)
	{
		bool changed = false;
		for (u32 k = 0; k < 4; ++k)
		{
			if (slot.r_id(k) == DetailSlot::ID_Empty || slot.r_id(k) != id) continue;
			auto& p = slot.palette[k];
			const u16 value = u16((target * 15 + 50) / 100);
			const u16 a = !map ? value : map->Sample(x0, z0, p.a0);
			const u16 b = !map ? value : map->Sample(x0 + DETAIL_SLOT_SIZE, z0, p.a1);
			const u16 c = !map ? value : map->Sample(x0, z0 + DETAIL_SLOT_SIZE, p.a2);
			const u16 d = !map ? value : map->Sample(x0 + DETAIL_SLOT_SIZE, z0 + DETAIL_SLOT_SIZE, p.a3);
			if (p.a0 == a && p.a1 == b && p.a2 == c && p.a3 == d) continue;
			p.a0 = a; p.a1 = b; p.a2 = c; p.a3 = d;
			changed = true;
		}
		return changed;
	}

	void DrawLocalDensity(EDetailManager* manager)
	{
		if (!manager || !manager->IsEditable() || !manager->dtSlots || manager->objects.empty() ||
			size_t(manager->dtH.size_x) * manager->dtH.size_z != manager->m_Selected.size())
		{
			ImGui::TextWrapped("Choose Object List, Base Texture and First Init below to create grass slots.");
			return;
		}
		static int target = 70;
		static xr_string species, project, message;
		static bool selectedOnly = true;
		int id = -1;
		const bool expanded = ImGui::BeginCombo("Plant", species.empty() ? "Choose a grass model" : species.c_str());
		for (u32 i = 0; i < manager->objects.size(); ++i)
		{
			auto* model = static_cast<EDetail*>(manager->objects[i]);
			const char* name = model ? model->GetName() : nullptr;
			if (!name || !*name) continue;
			if (expanded && ImGui::Selectable(name, species == name)) species = name;
			if (species == name) id = int(i);
		}
		if (expanded) ImGui::EndCombo();
		ImGui::SliderInt("Density", &target, 0, 100, "%d%%");
		ImGui::TextWrapped("Select terrain slots in the viewport. Only this plant changes. Ctrl+Z to undo.");
		ImGui::BeginDisabled(id < 0);
		const bool uniform = ImGui::Button("Set density on selected slots");
		if (ImGui::BeginCombo("Terrain map", project.empty() ? "Saved terrain..." : project.c_str()))
		{
			if (ImGui::IsWindowAppearing())
			{
				string_path directory{};
				FS.update_path(directory, "$server_data_root$", "terrain\\");
				if (GetFileAttributesA(directory) != INVALID_FILE_ATTRIBUTES) FS.rescan_path(directory, true, false);
			}
			FS_FileSet files;
			FS.file_list(files, "$server_data_root$", FS_ListFiles, "terrain\\*.terrain");
			for (const auto& file : files)
			{
				xr_string name = file.name;
				if (name.find_first_of("\\/") == xr_string::npos) name = "terrain\\" + name;
				if (ImGui::Selectable(name.c_str(), name == project)) project = name;
			}
			if (files.empty()) ImGui::TextDisabled("Save a Terrain Editor project first.");
			ImGui::EndCombo();
		}
		ImGui::Checkbox("Map: selected slots only", &selectedOnly);
		ImGui::TextWrapped("Map is centred at world X/Z = 0. A black area clears this plant.");
		ImGui::BeginDisabled(project.empty());
		const bool painted = ImGui::Button("Apply painted grass map");
		ImGui::EndDisabled();
		ImGui::EndDisabled();
		if ((uniform || painted) && id >= 0)
		{
			TerrainDensityMap map;
			if (painted && !map.Read(project.c_str()))
			{
				message = "No valid grass map. Paint and save in Terrain Editor first.";
			}
			else
			{
				u32 changed = 0;
				const auto& h = manager->dtH;
				for (u32 z = 0; z < h.size_z; ++z)
				for (u32 x = 0; x < h.size_x; ++x)
				{
					const size_t i = size_t(z) * h.size_x + x;
					if ((uniform || selectedOnly) && !manager->m_Selected[i]) continue;
					auto& slot = manager->dtSlots[i];
					const float x0 = (float(x) - float(h.offs_x)) * DETAIL_SLOT_SIZE;
					const float z0 = (float(z) - float(h.offs_z)) * DETAIL_SLOT_SIZE;
					if (WriteSlotDensity(slot, id, x0, z0, uniform ? nullptr : &map, target)) ++changed;
				}
				if (changed)
				{
					manager->InvalidateCache();
					Scene->Modified();
					Scene->UndoSave();
					message = xr_string("Changed slots: ") + xr_string::ToString(changed);
				}
				else message = "No changes. Check the plant, slot selection and terrain bounds.";
			}
		}
		if (!message.empty()) ImGui::TextWrapped("%s", message.c_str());
	}
}

// Read-only native slot smoke test; never touches scene objects, the camera or undo history.
bool QALocalGrass()
{
	TerrainDensityMap map;
	if (!map.Read("terrain\\qa_local_terrain.terrain") || map.width != 129 || map.meters != 64.f)
		return false;

	DetailSlot slot{};
	slot.w_id(0, 2);
	slot.w_id(1, 4);
	slot.w_id(2, DetailSlot::ID_Empty);
	slot.w_id(3, DetailSlot::ID_Empty);
	slot.w_y(1.0f, 3.f);
	slot.palette[1].a0 = 7;
	// Non-symmetric bounds (x 2..4, z 0..2) also catch swapped axes/corner order.
	if (!WriteSlotDensity(slot, 2, 2.f, 0.f, &map, 0)) return false;
	if (WriteSlotDensity(slot, 2, 2.f, 0.f, &map, 0)) return false;
	if (WriteSlotDensity(slot, 2, 100.f, 100.f, &map, 0)) return false;
	if (WriteSlotDensity(slot, 7, 0.f, 0.f, &map, 0)) return false;

	// Same count + packed DetailSlot layout as EDetailManager::SaveStream, no disk writes.
	CMemoryWriter memory;
	memory.open_chunk(0x0002);
	memory.w_u32(1);
	memory.w(&slot, sizeof(slot));
	memory.close_chunk();
	IReader in(memory.pointer(), memory.size());
	if (!in.find_chunk(0x0002) || in.r_u32() != 1) return false;
	DetailSlot read{};
	in.r(&read, sizeof(read));
	auto& p = read.palette[0];
	Msg("* QA grass palette: %d %d %d %d; untouched plant: %d; packed bytes: %u",
		int(p.a0), int(p.a1), int(p.a2), int(p.a3), int(read.palette[1].a0), u32(sizeof(read)));
	if (p.a0 != 12 || p.a1 != 9 || p.a2 != 12 || p.a3 != 6 || read.palette[1].a0 != 7 ||
		read.r_id(0) != 2 || read.r_id(1) != 4 || read.r_id(2) != DetailSlot::ID_Empty ||
		read.r_ybase() != slot.r_ybase()) return false;
	if (!WriteSlotDensity(read, 2, 0.f, 0.f, nullptr, 0) || p.a0 || p.a1 || p.a2 || p.a3) return false;
	return WriteSlotDensity(read, 2, 0.f, 0.f, nullptr, 100) && p.a0 == 15 && p.a1 == 15 &&
		p.a2 == 15 && p.a3 == 15 && read.palette[1].a0 == 7;
}

void UIDOTool::Draw()
{
	float ItemSpacingX = ImGui::GetStyle().ItemSpacing.x;

	if (XRay::ImGui::BeginDarkChild("ObjectToolsBorder", { 0, 0 }, ImGuiChildFlags_AutoResizeY))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0.f);

		if (XRay::ImGui::BeginExpand("Local grass density"))
		{
			DrawLocalDensity(DM);
			XRay::ImGui::EndExpand();
		}
		ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
		if (XRay::ImGui::BeginExpand("Affect in D3D"))
		{
			float SizeX = (ImGui::GetContentRegionAvail().x - ItemSpacingX) / 2;

			if (XRay::ImGui::Button("First Init", { SizeX, 0 }))
			{
				if (DM->Initialize())
				{
					Scene->UndoSave();
				}
			}
			
			ImGui::SameLine(0, ItemSpacingX);
			if (XRay::ImGui::Button("Reinit All", { SizeX, 0 }))
			{
				if (DM->Reinitialize())
				{
					Scene->UndoSave();
				}
			}

			if (XRay::ImGui::Button("Reinit Objects Only", { SizeX, 0 }))
			{
				if (DM->UpdateObjects(true, false))
				{
					Scene->UndoSave();
				}
			}
			
			ImGui::SameLine(0, ItemSpacingX);
			if (XRay::ImGui::Button("Reinit Selected Slot", { SizeX, 0 }))
			{
				if (DM->UpdateObjects(false, true))
				{
					Scene->UndoSave();
				}
			}

			XRay::ImGui::Separator();

			if (XRay::ImGui::Button("Clear Slots", { SizeX, 0 }))
			{
				if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to reset slots?") == mrYes)
				{
					DM->ClearSlots();
					Scene->UndoSave();
				}
			}

			ImGui::SameLine(0, ItemSpacingX);
			if (XRay::ImGui::Button("Clear Details", { SizeX, 0 }))
			{
				if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to clear details?") == mrYes)
				{
					ExecCommand(COMMAND_UPDATE_PROPERTIES);
					DM->Clear();
					Scene->UndoSave();
				}
			}

			XRay::ImGui::Separator();

			if (XRay::ImGui::Button("Object List", { SizeX, 0 }))
			{
				m_DOShuffle = true;
				UIDOShuffle::Show(DM);
			}
			ImGui::SameLine(0, ItemSpacingX);
			if (XRay::ImGui::Button("Update Renderer", { SizeX, 0 }))
			{
				DM->InvalidateCache();
				Scene->UndoSave();
			}

			XRay::ImGui::Separator();

			XRay::ImGui::TextFramed("Base Texture");
			ImGui::SameLine(0, ItemSpacingX);

			shared_str StrBaseTextureName = "<none>";
			if (DM->m_Base.name.size() > 0)
			{
				StrBaseTextureName = DM->m_Base.name;
			}

			if (XRay::ImGui::Button(*StrBaseTextureName, ImVec2(-0.01, 0)))
			{
				UIChooseForm::SelectItem(smTexture, 1);
				IsChooseDraw = true;
			}

			XRay::ImGui::EndExpand();
		}

		ImGui::PopStyleVar(); // IndentSpacing

		XRay::ImGui::EndDarkChild();
	}

	if (IsChooseDraw)
	{
		xr_string str;
		bool ok;
		if (UIChooseForm::GetResult(ok, str))
		{
			if (ok)
			{
				DM->m_Base.name = str.c_str();
				DM->OnBaseTextureChange(nullptr);
			}

			IsChooseDraw = false;
		}

		UIChooseForm::Update();
	}

	HandleDragDrop();
}

void UIDOTool::HandleDragDrop()
{
	const ImGuiPayload* payload = ImGui::GetDragDropPayload();

	if (payload && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && GUIManager->DnDType == EDragDropType::Details)
	{
		ImDrawList* draw_list = ImGui::GetWindowDrawList();
		ImVec2 p_min = ImGui::GetItemRectMin();
		ImVec2 p_max = ImGui::GetItemRectMax();
		draw_list->AddRectFilled(p_min, p_max, IM_COL32(50, 50, 70, 100));
		draw_list->AddRect(p_min, p_max, IM_COL32(100, 180, 255, 255));
	}

	if (!ImGui::BeginDragDropTarget())
		return;

	auto ImData = ImGui::AcceptDragDropPayload("TEST#dti");

	if (ImData == nullptr)
	{
		ImGui::EndDragDropTarget();
		return;
	}

	struct DragDropData
	{
		xr_string FileName;
	} Data = *(DragDropData*)ImData->Data;


	if (Data.FileName.ends_with(".dti"))
	{
		m_DOShuffle = true; 
		UIDOShuffle::Show(DM);
		UIDOShuffle::LoadFromStream(Data.FileName);
	}

	ImGui::EndDragDropTarget();
}

void UIDOTool::OnDrawUI()
{
	if (m_DOShuffle)
	{
		if (UIDOShuffle::GetResult())
		{
			m_DOShuffle = false;
		}
		UIDOShuffle::Update();
	}
}
