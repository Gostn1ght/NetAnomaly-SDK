#include "stdafx.h"
#include "../../Studio/Language.h"
#include "SdkWorldBrowser.inl"
#include "Editor/Utils/SdkGrass.h"
#include "../../xrEUI/imgui_IconMenuItem.h"

#include "../Nodes/UIMacroView.h"
#include "../Editor/Utils/ReferenceReplacer.h"

#include "../../xrEUI/xrUITheme.h"
#include "../../xrEUI/Windows/Help.h"
#include "../../xrECore/Editor/EThumbnail.h"

#include "../xrECore/Editor/imgui_EditorEx.h"

#include "Plugins/PluginManager.h"
#include "Plugins/PluginsUIRun.h"

#include "../../xrEUI/ModernUI.h"
#include "UIWidgetsTest.h"


#include "IconsFontAwesome6.h"

namespace Landscape { void Menu(); }
namespace LocalWater
{
	constexpr const char* Shader = "effects\\water";
	constexpr const char* Material = "materials\\water";
	constexpr const char* DefaultTexture = "water\\water_water";

	static bool SaveUnitPatch(const char* path, const char* ref, const char* texture)
	{
		// A real, editable two-triangle library model. Width and length belong
		// to the scene instance, so multiple placements reuse one library file.
		Fvector v[4];
		v[0].set(-0.5f, 0.f, -0.5f); v[1].set(0.5f, 0.f, -0.5f);
		v[2].set(-0.5f, 0.f,  0.5f); v[3].set(0.5f, 0.f,  0.5f);
		st_Face f[2]{};
		const u32 indices[6] = { 0, 2, 1, 1, 2, 3 };
		for (u32 i = 0; i < 6; ++i)
		{
			auto& pair = f[i / 3].pv[i % 3];
			pair.pindex = indices[i];
			pair.vmref = indices[i];
		}

		auto* object = new CEditableObject(ref);
		auto* mesh = new CEditableMesh(object);
		object->AppendMesh(mesh);
		mesh->SetName("waterPatch");
		mesh->Create(f, 2, v, 4, nullptr, 0);
		auto* uv = new st_VMap("Texture", vmtUV, false);
		mesh->m_VMaps.push_back(uv);
		mesh->m_VMRefs.resize(4);
		for (u32 i = 0; i < 4; ++i)
		{
			uv->appendUV(float(i & 1), 1.f - float(i >> 1));
			auto& entry = mesh->m_VMRefs[i];
			entry.count = 1;
			entry.pts = xr_alloc<st_VMapPt>(1);
			entry.pts[0].vmap_index = 0;
			entry.pts[0].index = i;
		}
		auto* surface = mesh->GetSurfaceByFaceID(0);
		surface->SetName("water");
		surface->SetShader(Shader);
		surface->SetShaderXRLC("def_shaders\\def_ghost");
		surface->SetGameMtl(Material);
		surface->SetTexture(texture);
		surface->SetVMap("Texture");
		surface->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
		object->UpdateBox();
		const bool saved = object->Save(path);
		xr_delete(object);
		return saved;
	}

	static const char* Place(const char* texture, Fvector position, float width, float length)
	{
		auto* tool = Scene->GetTool(OBJCLASS_SCENEOBJECT);
		if (Scene->locked() || !tool || !tool->IsEditable()) return "The scene or object layer is locked.";
		if (!(width >= 0.1f && width <= 512.f && length >= 0.1f && length <= 512.f &&
			std::fabs(position.x) <= 50000.f && std::fabs(position.y) <= 50000.f && std::fabs(position.z) <= 50000.f))
			return "Use dimensions 0.1 to 512 metres and valid coordinates.";
		if (!texture || !*texture || strlen(texture) > 160 || strstr(texture, "..") || strchr(texture, ':') ||
			!FS.exist("$game_textures$", (xr_string(texture) + ".dds").c_str()))
			return "Choose an installed water texture first.";
		if (!GameMaterialLibraryEditors || !GameMaterialLibraryEditors->GetMaterial(Material) ||
			!EDevice->Resources->_FindBlender(Shader))
			return "This data set has no effects\\water shader or materials\\water game material.";

		u32 hash = 2166136261u;
		for (const char* p = texture; *p; ++p) hash = (hash ^ u8(*p)) * 16777619u;
		string128 ref;
		xr_sprintf(ref, "water\\local\\plane_v1_%08x", hash);
		string_path path;
		FS.update_path(path, _objects_, (xr_string(ref) + ".object").c_str());
		if (!FS.exist(path))
		{
			if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) return "Refresh the library first; this filename already exists.";
			if (!SaveUnitPatch(path, ref, texture)) return "Could not write the water patch to rawdata/objects.";
			string_path dir;
			FS.update_path(dir, _objects_, "water\\local\\");
			FS.rescan_path(dir, true, false);
		}

		string256 name;
		Scene->GenObjectName(OBJCLASS_SCENEOBJECT, name, "local_water");
		auto* obj = new CSceneObject(nullptr, name);
		auto* model = obj->SetReference(ref);
		if (!model || !obj->Valid() || model->Surfaces().size() != 1 || model->GetFaceCount(false, false) != 2 ||
			!model->Surfaces()[0]->_Texture() || xr_strcmp(model->Surfaces()[0]->_Texture(), texture) ||
			!model->Surfaces()[0]->_ShaderName() || xr_strcmp(model->Surfaces()[0]->_ShaderName(), Shader) ||
			!model->Surfaces()[0]->_GameMtlName() || xr_strcmp(model->Surfaces()[0]->_GameMtlName(), Material))
		{
			xr_delete(obj);
			return "Cannot verify the generated patch. Existing library files are not replaced.";
		}
		Fvector scale;
		scale.set(width, 1.f, length);
		obj->SetScale(scale);
		obj->SetPosition(position);
		obj->SetLoadedState();
		Scene->SelectObjects(false, OBJCLASS_SCENEOBJECT);
		Scene->AppendObject(obj, true);
		Msg("* Local water: %s, %.2f x %.2f m, %s", ref, width, length, texture);
		return nullptr;
	}

	static void DrawMenu()
	{
		static xr_string texture = DefaultTexture;
		static xr_vector<xr_string> list;
		static bool collected = false;
		static float width = 3.f, length = 2.f;
		static Fvector p{ 0.f, 0.f, 0.f };
		static const char* status = nullptr;
		ImGui::PushItemWidth(205.f);
		ImGui::TextDisabled(NetAnomaly::Label("Water surface only, not a swimming volume", "\xd0\xa2\xd0\xbe\xd0\xbb\xd1\x8c\xd0\xba\xd0\xbe \xd0\xbf\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd1\x85\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c \xd0\xb2\xd0\xbe\xd0\xb4\xd1\x8b \xd0\xb1\xd0\xb5\xd0\xb7 \xd0\xb7\xd0\xbe\xd0\xbd\xd1\x8b \xd0\xbf\xd0\xbb\xd0\xb0\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x8f"));
		if (!collected || ImGui::Button(NetAnomaly::Label("Refresh game textures", "\xd0\x9e\xd0\xb1\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb8\xd0\xb3\xd1\x80\xd0\xbe\xd0\xb2\xd1\x8b\xd0\xb5 \xd1\x82\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd1\x8b")))
		{
			list.clear();
			FS_FileSet files;
			FS.file_list(files, "$game_textures$", FS_ListFiles | FS_ClampExt, "*.dds");
			for (const auto& file : files)
			{
				xr_string candidate = file.name;
				if (candidate.find("water") == xr_string::npos || candidate.find("_bump") != xr_string::npos ||
					candidate.StartWith("ui\\") || candidate.StartWith("ed\\") || candidate.size() > 160) continue;
				list.push_back(candidate);
			}
			if (!list.empty() && std::find(list.begin(), list.end(), texture) == list.end()) texture = list.front();
			collected = true;
		}
		if (ImGui::BeginCombo("Game DDS", list.empty() ? "No water DDS installed" : texture.c_str()))
		{
			for (const auto& item : list)
				if (ImGui::Selectable(item.c_str(), item == texture)) texture = item;
			ImGui::EndCombo();
		}
		ImGui::DragFloat("Width X, m", &width, 0.05f, 0.1f, 512.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::DragFloat("Depth Z, m", &length, 0.05f, 0.1f, 512.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::DragFloat3("Centre XYZ", &p.x, 0.05f);
		if (ImGui::Button(NetAnomaly::Label("Use selected object's position", "\xd0\x9f\xd0\xbe\xd0\xb7\xd0\xb8\xd1\x86\xd0\xb8\xd1\x8f \xd0\xb2\xd1\x8b\xd0\xb1\xd1\x80\xd0\xb0\xd0\xbd\xd0\xbd\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0")))
		{
			status = "Select one static object first.";
			for (auto* item : Scene->ListObj(OBJCLASS_SCENEOBJECT))
			{
				if (!item->Selected()) continue;
				p.set(item->GetPosition());
				status = nullptr;
				break;
			}
		}
		ImGui::BeginDisabled(list.empty());
		if (ImGui::Button(NetAnomaly::Label("Place local water", "\xd0\xa0\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb2\xd0\xbe\xd0\xb4\xd1\x83")))
		{
			status = Place(texture.c_str(), p, width, length);
			if (!status) ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		if (status) ImGui::TextColored(ImVec4(1.f, 0.7f, 0.4f, 1.f), "%s", status);
		ImGui::TextDisabled(NetAnomaly::Label("Move and scale after placing. Ctrl+Z undoes placement.", "\xd0\x9f\xd0\xbe\xd1\x81\xd0\xbb\xd0\xb5 \xd1\x80\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x89\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd0\xbc\xd0\xbe\xd0\xb6\xd0\xbd\xd0\xbe \xd0\xbc\xd0\xb5\xd0\xbd\xd1\x8f\xd1\x82\xd1\x8c \xd0\xbf\xd0\xbe\xd0\xbb\xd0\xbe\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 \xd0\xb8 \xd0\xbc\xd0\xb0\xd1\x81\xd1\x88\xd1\x82\xd0\xb0\xd0\xb1. Ctrl+Z \xd0\xbe\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x8f\xd0\xb5\xd1\x82 \xd1\x80\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x89\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5."));
		ImGui::PopItemWidth();
	}
}

bool QALocalWater()
{
	if (!Scene->ListObj(OBJCLASS_SCENEOBJECT).empty() || !FS.exist("$game_textures$", "qa\\grid.dds")) return false;
	Fvector position; position.set(2.f, 0.25f, -3.f);
	const char* tex = FS.exist("$game_textures$", "water\\water_water.dds") ? LocalWater::DefaultTexture : "qa\\grid";
	const char* error = LocalWater::Place(tex, position, 2.5f, 1.25f);
	if (error) Msg("! QA water: %s", error);
	return !error && Scene->ListObj(OBJCLASS_SCENEOBJECT).size() == 1;
}

UIMainMenuForm::UIMainMenuForm()
{
	PlugPy = EDevice->Resources->_CreateTexture("ed\\plugins\\python");
	PlugLua = EDevice->Resources->_CreateTexture("ed\\plugins\\lua");
}

UIMainMenuForm::~UIMainMenuForm()
{
}

shared_str UIMainMenuForm::GetCommandShortcat(int CommandID) const
{
	ECommandVec& CommandVec = GetEditorCommands();

	if (CommandVec[CommandID] == nullptr)
		return {};

	ESubCommandVec& SubCommandVec = CommandVec[CommandID]->sub_commands;

	if (SubCommandVec.empty())
		return {};

	const xr_shortcut& Cat = SubCommandVec[0]->shortcut;

	xr_string txt;
	if (Cat.key == 0)
	{
		return {};
	}

	if (Cat.ext.test(xr_shortcut::flCtrl))
	{
		txt.append("Ctrl+");
	}
	if (Cat.ext.test(xr_shortcut::flShift))
	{
		txt.append("Shift+");
	}
	if (Cat.ext.test(xr_shortcut::flAlt))
	{
		txt.append("Alt+");
	}

	txt += SDL_GetScancodeName((SDL_Scancode)Cat.key);


	return txt.c_str();
}

void UIMainMenuForm::DrawMenuItem(const char* label, int command, const xr_string& param, int flag)
{
	if (ImGui::MenuItem(label, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

bool UIMainMenuForm::DrawMenuItem(const char* label, int command, int param, int flag)
{
	if (ImGui::MenuItem(label, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
		return true;
	}

	return false;
}

void UIMainMenuForm::DrawMenuItemI(const char* label, const char* icon, int command, const xr_string& param, int flag)
{
	if (ImGui::MenuItemI(label, icon, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

void UIMainMenuForm::DrawMenuItemI(const char* label, const char* icon, int command, int param, int flag)
{
	if (ImGui::MenuItemI(label, icon, *GetCommandShortcat(command)))
	{
		ExecCommand(command, param, flag);
	}
}

void UIMainMenuForm::Draw()
{
	ImGui::PushStyleColor(ImGuiCol_Button, XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::BackgroundTint).Value);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	//ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 8.f));

	if (IXBeginMainMenuBar())
	{
		ImVec2 cp;
		if (ImGui::BeginMenu(NetAnomaly::Label("File###File", "\xd0\xa4\xd0\xb0\xd0\xb9\xd0\xbb###File"))){
			DrawMenuItemI("Clear", ICON_FA_FILE, COMMAND_CLEAR);
			DrawMenuItemI(NetAnomaly::Label("Open", "\xd0\x9e\xd1\x82\xd0\xba\xd1\x80\xd1\x8b\xd1\x82\xd1\x8c"), ICON_FA_FILE_IMPORT, COMMAND_LOAD);
			DrawMenuItemI(NetAnomaly::Label("Save", "\xd0\xa1\xd0\xbe\xd1\x85\xd1\x80\xd0\xb0\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c"), ICON_FA_FLOPPY_DISK, COMMAND_SAVE, LTools->m_LastFileName);
			DrawMenuItemI("Save As...", ICON_FA_FLOPPY_DISK, COMMAND_SAVE, 0, 1);
			ImGui::Separator();

			DrawMenuItemI("Open Selection", ICON_FA_FILE_IMPORT, COMMAND_LOAD_SELECTION);
			DrawMenuItemI("Save Selection", ICON_FA_FLOPPY_DISK, COMMAND_SAVE_SELECTION);
			ImGui::Separator();

			if (ImGui::BeginMenu(NetAnomaly::Label("Open Recent", "\xd0\x9d\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xb2\xd0\xbd\xd0\xb8\xd0\xb5"), *GetCommandShortcat(COMMAND_LOAD)))
			{
				for (auto& str : EPrefs->scene_recent_list)
				{
					if (ImGui::MenuItem(str.c_str(), ""))
					{
						ExecCommand(COMMAND_LOAD, str);
					}
				}

				if (!EPrefs->scene_recent_list.empty())
				{
					ImGui::Separator();
					if (ImGui::MenuItem(NetAnomaly::Label("Clear List", "\xd0\x9e\xd1\x87\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c \xd1\x81\xd0\xbf\xd0\xb8\xd1\x81\xd0\xbe\xd0\xba"), ""))
					{
						EPrefs->scene_recent_list.clear();
					}
				}
				ImGui::EndMenu();
			}
			ImGui::Separator();

			DrawMenuItemI(NetAnomaly::Label("Quit", "\xd0\x92\xd1\x8b\xd1\x85\xd0\xbe\xd0\xb4"), ICON_FA_POWER_OFF, COMMAND_QUIT);
			ImGui::EndMenu();
		}
		

		SdkWorldBrowser::Menu();
		Landscape::Menu();
		SdkGrass::DrawMenu();
		if (ImGui::BeginMenu(NetAnomaly::Label("Scene###Scene", "\xd0\xa1\xd1\x86\xd0\xb5\xd0\xbd\xd0\xb0###Scene"))){
			{
				auto* left = MainForm->GetLeftBarForm();
				bool selected = left->HasPane(UILeftBarForm::Pane::World);
				if (ImGui::MenuItemI(NetAnomaly::Label("World properties", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0 \xd0\xbc\xd0\xb8\xd1\x80\xd0\xb0"), ICON_FA_EARTH_EUROPE, "", &selected))
					left->SetPane(UILeftBarForm::Pane::World, selected);

				if (ImGui::MenuItemI(NetAnomaly::Label("Export as archive", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 \xd0\xb2 \xd0\xb0\xd1\x80\xd1\x85\xd0\xb8\xd0\xb2"), ICON_FA_FILE_ZIPPER))
				{
					ExportLevelAsArchive();
				}
			}
			ImGui::Separator();

			if (ImGui::BeginMenuI(NetAnomaly::Label("Validate##list", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xba\xd0\xb0##list"), ICON_FA_CIRCLE_CHECK))
			{
				DrawMenuItemI("Validate", ICON_FA_CIRCLE_CHECK, COMMAND_VALIDATE_SCENE);
				ImGui::Separator();
				ImGui::Checkbox(NetAnomaly::Label("Validate at make", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbf\xd1\x80\xd0\xb8 \xd1\x81\xd0\xb1\xd0\xbe\xd1\x80\xd0\xba\xd0\xb5"), &Scene->IsValidateAtMake);
				ImGui::Checkbox(NetAnomaly::Label("Validate LODs", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd0\xb8 \xd0\xb4\xd0\xb5\xd1\x82\xd0\xb0\xd0\xbb\xd0\xb8\xd0\xb7\xd0\xb0\xd1\x86\xd0\xb8\xd0\xb8"), &Scene->IsValidateLODs);
				ImGui::Checkbox(NetAnomaly::Label("Validate Dublicate Names", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c \xd0\xbf\xd0\xbe\xd0\xb2\xd1\x82\xd0\xbe\xd1\x80\xd1\x8b \xd0\xb8\xd0\xbc\xd1\x91\xd0\xbd"), &Scene->IsValidateDublicateNames);
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (ImGui::MenuItem(NetAnomaly::Label("Summary Info", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb4\xd0\xba\xd0\xb0"), ""))
			{
				ExecCommand(COMMAND_CLEAR_SCENE_SUMMARY);
				ExecCommand(COMMAND_COLLECT_SCENE_SUMMARY);
				ExecCommand(COMMAND_SHOW_SCENE_SUMMARY);
			}

			if (DrawMenuItem("Highlight Texture", COMMAND_SCENE_HIGHLIGHT_TEXTURE))
			{
				IsChooseFormDraw = true;
			}

			ImGui::Separator();

			DrawMenuItem("Clear Debug Draw", COMMAND_CLEAR_DEBUG_DRAW);
			ImGui::Separator();
			if (ImGui::MenuItemI(NetAnomaly::Label("Export entire Scene as Obj", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 \xd1\x81\xd1\x86\xd0\xb5\xd0\xbd\xd1\x8b \xd0\xb2 OBJ"), ICON_FA_FILE_EXPORT, ""))
			{
				Scene->ExportObj(false);
			}
			if (ImGui::MenuItemI(NetAnomaly::Label("Export selection as Obj", "\xd0\xad\xd0\xba\xd1\x81\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd0\xb2 OBJ"), ICON_FA_FILE_EXPORT, ""))
			{
				Scene->ExportObj(true);
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Compile###Compile", "\xd0\xa1\xd0\xb1\xd0\xbe\xd1\x80\xd0\xba\xd0\xb0###Compile"))) {
			if (ImGui::BeginMenuI(NetAnomaly::Label("Make", "\xd0\x9f\xd0\xbe\xd0\xb4\xd0\xb3\xd0\xbe\xd1\x82\xd0\xbe\xd0\xb2\xd0\xba\xd0\xb0"), ICON_FA_WRENCH))
			{
				DrawMenuItem("Make All", COMMAND_BUILD);
				ImGui::Checkbox(NetAnomaly::Label("Compile AI Map as Legacy", "\xd0\xa1\xd0\xbe\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c \xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd1\x83 \xd0\x98\xd0\x98 \xd0\xb2 \xd1\x81\xd1\x82\xd0\xb0\xd1\x80\xd0\xbe\xd0\xbc \xd1\x84\xd0\xbe\xd1\x80\xd0\xbc\xd0\xb0\xd1\x82\xd0\xb5"), &Scene->IsAIMapDefaultLegacy);
				ImGui::Separator();
				DrawMenuItem("Make Game", COMMAND_MAKE_GAME);
				DrawMenuItem("Make Puddles", COMMAND_MAKE_PUDDLES);
				DrawMenuItem("Make Details", COMMAND_MAKE_DETAILS);
				DrawMenuItem("Make Hom", COMMAND_MAKE_HOM);
				DrawMenuItem("Make SOM", COMMAND_MAKE_SOM);
				DrawMenuItem("Make AI-Map (25 bit)", COMMAND_MAKE_AIMAP);
				DrawMenuItem("Make AI-Map (Legacy)", COMMAND_MAKE_AIMAP_LEGACY);
				ImGui::EndMenu();
			}
			bool bDisable = false;
			if (LTools->IsCompilerRunning() || LTools->IsGameRunning())
			{
				ImGui::BeginDisabled();
				bDisable = true;
			}
			if (ImGui::BeginMenuI(NetAnomaly::Label("Compile", "\xd0\x9a\xd0\xbe\xd0\xbc\xd0\xbf\xd0\xb8\xd0\xbb\xd1\x8f\xd1\x86\xd0\xb8\xd1\x8f"), ICON_FA_TROWEL_BRICKS))
			{
				if (ImGui::MenuItem(NetAnomaly::Label("Geometry & Light", "\xd0\x93\xd0\xb5\xd0\xbe\xd0\xbc\xd0\xb5\xd1\x82\xd1\x80\xd0\xb8\xd1\x8f \xd0\xb8 \xd1\x81\xd0\xb2\xd0\xb5\xd1\x82"), ""))
				{
					LTools->RunXrLC();
				}
				if (ImGui::MenuItem(NetAnomaly::Label("Detail Object Light", "\xd0\x9e\xd1\x81\xd0\xb2\xd0\xb5\xd1\x89\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 \xd0\xb4\xd0\xb5\xd1\x82\xd0\xb0\xd0\xbb\xd0\xb5\xd0\xb9"), ""))
				{
					LTools->RunXrDO();
				}
				if (ImGui::BeginMenu(NetAnomaly::Label("AI-Map", "\xd0\x9a\xd0\xb0\xd1\x80\xd1\x82\xd0\xb0 \xd0\x98\xd0\x98")))
				{
					if (ImGui::MenuItem(NetAnomaly::Label("High", "\xd0\x92\xd1\x8b\xd1\x81\xd0\xbe\xd0\xba\xd0\xbe\xd0\xb5"), ""))
					{
						LTools->RunXrAI_AIMap(false);
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Low", "\xd0\x9d\xd0\xb8\xd0\xb7\xd0\xba\xd0\xbe\xd0\xb5"), ""))
					{
						LTools->RunXrAI_AIMap(true);
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Verify", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd1\x8c"), ""))
					{
						LTools->RunXrAI_Verify();
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu(NetAnomaly::Label("Spawn", "\xd0\xa1\xd0\xbf\xd0\xb0\xd0\xb2\xd0\xbd")))
				{
					if (ImGui::MenuItem(NetAnomaly::Label("Only current level", "\xd0\xa2\xd0\xbe\xd0\xbb\xd1\x8c\xd0\xba\xd0\xbe \xd1\x82\xd0\xb5\xd0\xba\xd1\x83\xd1\x89\xd0\xb8\xd0\xb9 \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd0\xbd\xd1\x8c"), ""))
					{
						LTools->RunXrAI_Spawn(true);
					}
					if (ImGui::MenuItem(NetAnomaly::Label("All levels", "\xd0\x92\xd1\x81\xd0\xb5 \xd1\x83\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbd\xd0\xb8"), ""))
					{
						LTools->RunXrAI_Spawn(false);
					}
					ImGui::EndMenu();
				}

				ImGui::EndMenu();
			}
			if (bDisable)
			{
				ImGui::EndDisabled();
			}
			ImGui::Separator();

			DrawMenuItemI("Import Error List", ICON_FA_FILE_IMPORT, COMMAND_IMPORT_COMPILER_ERROR);
			DrawMenuItemI("Import xrAI Error List", ICON_FA_FILE_IMPORT, COMMAND_IMPORT_AICOMPILER_ERROR);
			DrawMenuItemI("Export Error List", ICON_FA_FILE_EXPORT, COMMAND_EXPORT_COMPILER_ERROR);
			DrawMenuItemI("Clear Error List", ICON_FA_ERASER, COMMAND_CLEAR_DEBUG_DRAW);
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Objects###Objects", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b###Objects"))) {
			if (ImGui::BeginMenu(NetAnomaly::Label("Local water plane", "\xd0\x9b\xd0\xbe\xd0\xba\xd0\xb0\xd0\xbb\xd1\x8c\xd0\xbd\xd0\xb0\xd1\x8f \xd0\xbf\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd1\x85\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c \xd0\xb2\xd0\xbe\xd0\xb4\xd1\x8b")))
			{
				LocalWater::DrawMenu();
				ImGui::EndMenu();
			}
			DrawMenuItemI("Library Editor", ICON_FA_BOOK, COMMAND_LIBRARY_EDITOR);
			ImGui::Separator();

			DrawMenuItem("Clip Editor", COMMAND_SHOW_CLIP_EDITOR);
			DrawMenuItem("Multi Rename", COMMAND_MULTI_RENAME_OBJECTS);

			if (ImGui::MenuItem(NetAnomaly::Label("Multi Replace", "\xd0\x9c\xd0\xb0\xd1\x81\xd1\x81\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x8f \xd0\xb7\xd0\xb0\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb0")))
			{ 
				UIReferenceReplacer* RefUI = new UIReferenceReplacer;
				RefUI->UpdateReferences();

				UI->Push(RefUI);
			}
			DrawMenuItemI("Reload", ICON_FA_ARROWS_ROTATE, COMMAND_RELOAD_OBJECTS);
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Images###Images", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd1\x8b###Images"))) {
			DrawMenuItemI("Image Editor", ICON_FA_IMAGE, COMMAND_IMAGE_EDITOR);
			ImGui::Separator();

			DrawMenuItemI("Reload Textures", ICON_FA_ARROWS_ROTATE, COMMAND_RELOAD_TEXTURES);
			ImGui::Separator();

			DrawMenuItemI("Synchronize Textures", ICON_FA_REPEAT, COMMAND_REFRESH_TEXTURES);
			DrawMenuItemI("Check New Textures", ICON_FA_CHECK, COMMAND_CHECK_TEXTURES);
			ImGui::Separator();

			DrawMenuItemI("Edit minimap", ICON_FA_MAP, COMMAND_MINIMAP_EDITOR);
			if (ImGui::MenuItemI(NetAnomaly::Label("Sync THM", "\xd0\xa1\xd0\xb8\xd0\xbd\xd1\x85\xd1\x80\xd0\xbe\xd0\xbd\xd0\xb8\xd0\xb7\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f THM"), ICON_FA_REPEAT, ""))
			{
				FS_FileSet      files;
				FS.file_list(files, _textures_, FS_ListFiles, "*.thm");
				FS_FileSet::iterator I = files.begin();
				FS_FileSet::iterator E = files.end();

				for (; I != E; ++I)
				{
					ETextureThumbnail* TH = new ETextureThumbnail((*I).name.c_str(), false);
					TH->Load((*I).name.c_str(), _textures_);
					TH->Save();
					xr_delete(TH);
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Sounds###Sounds", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba\xd0\xb8###Sounds"))) {
			DrawMenuItemI("Sound Editor", ICON_FA_MUSIC, COMMAND_SOUND_EDITOR, "");
			ImGui::Separator();

			DrawMenuItemI("Synchronize Sounds (Soft)", ICON_FA_REPEAT, COMMAND_SYNC_SOUNDS);
			DrawMenuItemI("Synchronize Sounds (Hard)", ICON_FA_REPEAT, COMMAND_SYNC_SOUNDS_HARD);
			ImGui::Separator();

			DrawMenuItemI("Refresh Environment Library", ICON_FA_ARROWS_ROTATE, COMMAND_REFRESH_SOUND_ENVS);
			DrawMenuItemI("Refresh Environment Geometry", ICON_FA_ARROWS_ROTATE, COMMAND_REFRESH_SOUND_ENV_GEOMETRY);
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Options###Options", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8###Options"))) {
			if (ImGui::BeginMenu(NetAnomaly::Label("Render", "\xd0\xa0\xd0\xb5\xd0\xbd\xd0\xb4\xd0\xb5\xd1\x80")))
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Quality", "\xd0\x9a\xd0\xb0\xd1\x87\xd0\xb5\xd1\x81\xd1\x82\xd0\xb2\xd0\xbe")))
				{
					static bool selected[4] = { false,false,true,false };
					if (ImGui::MenuItem("25%", "", &selected[0]))
					{
						selected[1] = selected[2] = selected[3] = false;
						UI->SetRenderQuality(1 / 4.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("50%", "", &selected[1]))
					{
						selected[0] = selected[2] = selected[3] = false;
						UI->SetRenderQuality(1 / 2.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("100%", "", &selected[2]))
					{
						selected[1] = selected[0] = selected[3] = false;
						UI->SetRenderQuality(1.f);
						UI->RedrawScene();
					}
					if (ImGui::MenuItem("200%", "", &selected[3]))
					{
						selected[1] = selected[2] = selected[0] = false;
						UI->SetRenderQuality(2.f);
						UI->RedrawScene();
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu(NetAnomaly::Label("Fill Mode", "\xd0\x97\xd0\xb0\xd0\xbb\xd0\xb8\xd0\xb2\xd0\xba\xd0\xb0")))
				{
					bool selected[3] = { EDevice->dwFillMode == D3DFILL_POINT,EDevice->dwFillMode == D3DFILL_WIREFRAME,EDevice->dwFillMode == D3DFILL_SOLID };
					if (ImGui::MenuItem(NetAnomaly::Label("Point", "\xd0\xa2\xd0\xbe\xd1\x87\xd0\xba\xd0\xb8"), "", &selected[0]))
					{
						EDevice->dwFillMode = D3DFILL_POINT;
						UI->RedrawScene();
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Wireframe", "\xd0\x9a\xd0\xb0\xd1\x80\xd0\xba\xd0\xb0\xd1\x81"), "", &selected[1]))
					{
						EDevice->dwFillMode = D3DFILL_WIREFRAME;
						UI->RedrawScene();
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Solid", "\xd0\xa1\xd0\xbf\xd0\xbb\xd0\xbe\xd1\x88\xd0\xbd\xd0\xbe\xd0\xb9"), "", &selected[2]))
					{
						EDevice->dwFillMode = D3DFILL_SOLID;
						UI->RedrawScene();
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu(NetAnomaly::Label("Shader Mode", "\xd0\x97\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5")))
				{
					bool selected[2] = { EDevice->dwShadeMode == D3DSHADE_FLAT,EDevice->dwShadeMode == D3DSHADE_GOURAUD };
					if (ImGui::MenuItem(NetAnomaly::Label("Flat", "\xd0\x9f\xd0\xbb\xd0\xbe\xd1\x81\xd0\xba\xd0\xbe\xd0\xb5"), "", &selected[0]))
					{
						EDevice->dwShadeMode = D3DSHADE_FLAT;
						UI->RedrawScene();
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Gouraud", "\xd0\x9f\xd0\xbe \xd0\x93\xd1\x83\xd1\x80\xd0\xbe"), "", &selected[1]))
					{
						EDevice->dwShadeMode = D3DSHADE_GOURAUD;
						UI->RedrawScene();
					}
					ImGui::EndMenu();
				}
				{
					bool selected = psDeviceFlags.test(rsEdgedFaces);
					if (ImGui::MenuItem(NetAnomaly::Label("Edged Faces", "\xd0\x9f\xd0\xbe\xd0\xba\xd0\xb0\xd0\xb7\xd0\xb0\xd1\x82\xd1\x8c\x20\xd1\x80\xd1\x91\xd0\xb1\xd1\x80\xd0\xb0"), "", &selected))
					{
						psDeviceFlags.set(rsEdgedFaces, selected);
						UI->RedrawScene();
					}
				}
				ImGui::Separator();
				{
					bool selected = !Caps.bForceGPU_SW;
					if (ImGui::MenuItem(NetAnomaly::Label("RenderHW", "\xd0\x90\xd0\xbf\xd0\xbf\xd0\xb0\xd1\x80\xd0\xb0\xd1\x82\xd0\xbd\xd1\x8b\xd0\xb9 \xd1\x80\xd0\xb5\xd0\xbd\xd0\xb4\xd0\xb5\xd1\x80"), "", &selected))
					{
						Caps.bForceGPU_SW = !selected;
						UI->Resize();
					}
				}
				ImGui::Separator();
				{
					bool selected = psDeviceFlags.test(rsFilterLinear);
					if (ImGui::MenuItem(NetAnomaly::Label("Filter Linear", "\xd0\x9b\xd0\xb8\xd0\xbd\xd0\xb5\xd0\xb9\xd0\xbd\xd1\x8b\xd0\xb9 \xd1\x84\xd0\xb8\xd0\xbb\xd1\x8c\xd1\x82\xd1\x80"), "", &selected))
					{
						psDeviceFlags.set(rsFilterLinear, selected);
						UI->RedrawScene();
					}
				}
				{
					bool selected = psDeviceFlags.test(rsRenderTextures);
					if (ImGui::MenuItem(NetAnomaly::Label("Textures", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd1\x8b"), "", &selected))
					{
						psDeviceFlags.set(rsRenderTextures, selected);
						UI->RedrawScene();
					}
				}
				ImGui::EndMenu();
			}
			{
				bool selected = psDeviceFlags.test(rsDrawGrid);
				if (ImGui::MenuItemI(NetAnomaly::Label("Draw Grid", "\xd0\xa1\xd0\xb5\xd1\x82\xd0\xba\xd0\xb0"), ICON_FA_TABLE_CELLS, "", &selected))
				{
					psDeviceFlags.set(rsDrawGrid, selected);
					UI->RedrawScene();
				}
			}
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Coordinate Axes", "\xd0\x9e\xd1\x81\xd0\xb8 \xd0\xba\xd0\xbe\xd0\xbe\xd1\x80\xd0\xb4\xd0\xb8\xd0\xbd\xd0\xb0\xd1\x82")))
				{
					bool disabled = psDeviceFlags.test(rsDisableAxisCube);

					if (ImGui::MenuItem(NetAnomaly::Label("None", "\xd0\x9d\xd0\xb5\xd1\x82"), "", &disabled))
					{
						psDeviceFlags.set(rsDisableAxisCube, disabled);
					}

					ImGui::BeginDisabled(disabled);

					bool selected_a = false;
					bool selected_c = false;

					(!psDeviceFlags.test(rsDrawAxis) ? selected_c : selected_a) = true;

					if (ImGui::MenuItem(NetAnomaly::Label("Axis", "\xd0\x9e\xd1\x81\xd0\xb8"), "", &selected_a))
					{
						psDeviceFlags.set(rsDrawAxis, true);
					}
					if (ImGui::MenuItem(NetAnomaly::Label("Cube", "\xd0\x9a\xd1\x83\xd0\xb1"), "", &selected_c))
					{
						psDeviceFlags.set(rsDrawAxis, false);
					}

					ImGui::EndDisabled();
					ImGui::EndMenu();
				}
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsFog);
				if (ImGui::MenuItemI(NetAnomaly::Label("Fog", "\xd0\xa2\xd1\x83\xd0\xbc\xd0\xb0\xd0\xbd"), ICON_FA_CLOUD, "", &selected))
				{
					psDeviceFlags.set(rsFog, selected);
					UI->RedrawScene();
				}
			}
            // Погода
			{
				if (ImGui::BeginMenuI(NetAnomaly::Label("Environment", "\xd0\x9e\xd0\xba\xd1\x80\xd1\x83\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5"), ICON_FA_CLOUD_SUN))
				{
                    {
                        if (ImGui::Button(NetAnomaly::Label("Weather properties", "\xd0\x9f\xd0\xb0\xd1\x80\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x82\xd1\x80\xd1\x8b \xd0\xbf\xd0\xbe\xd0\xb3\xd0\xbe\xd0\xb4\xd1\x8b")))
                        {
                            ExecCommand(COMMAND_WEATHER_PROPERTIES);
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    }
					bool selected = !psDeviceFlags.test(rsEnvironment);
					if (ImGui::MenuItem(NetAnomaly::Label("None", "\xd0\x9d\xd0\xb5\xd1\x82"), "", &selected))
					{
						psDeviceFlags.set(rsEnvironment, false);
						UI->RedrawScene();
					}
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::Separator();
					for (auto& i : g_pGamePersistent->Environment().WeatherCycles)
					{
						selected = psDeviceFlags.test(rsEnvironment) && i.first == g_pGamePersistent->Environment().CurrentCycleName;
						if (ImGui::MenuItem(i.first.c_str(), "", &selected))
						{
							psDeviceFlags.set(rsEnvironment, true);
							g_pGamePersistent->Environment().SetWeather(i.first.c_str(), true);
							UI->RedrawScene();
						}
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					}

					ImGui::EndMenu();
				}
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsMuteSounds);
				if (ImGui::MenuItemI(NetAnomaly::Label("Mute Sounds", "\xd0\x9e\xd1\x82\xd0\xba\xd0\xbb\xd1\x8e\xd1\x87\xd0\xb8\xd1\x82\xd1\x8c \xd0\xb7\xd0\xb2\xd1\x83\xd0\xba"), ICON_FA_VOLUME_XMARK, "", &selected))
				{
					psDeviceFlags.set(rsMuteSounds, selected);
				}
			}
			{
				bool selected = psDeviceFlags.test(rsRenderRealTime);
				if (ImGui::MenuItemI(NetAnomaly::Label("Real Time", "\xd0\x92 \xd1\x80\xd0\xb5\xd0\xb0\xd0\xbb\xd1\x8c\xd0\xbd\xd0\xbe\xd0\xbc \xd0\xb2\xd1\x80\xd0\xb5\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8"), ICON_FA_HOURGLASS_HALF, "", &selected))
				{
					psDeviceFlags.set(rsRenderRealTime, selected);
				}
			}
			ImGui::Separator();
			{
				bool selected = psDeviceFlags.test(rsStatistic);
				if (ImGui::MenuItem(NetAnomaly::Label("FPS and statistics", "FPS \xd0\xb8 \xd1\x81\xd1\x82\xd0\xb0\xd1\x82\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8\xd0\xba\xd0\xb0"), "", &selected))
				{
					psDeviceFlags.set(rsStatistic, selected);
					UI->RedrawScene();
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Windows###Windows", "\xd0\x9e\xd0\xba\xd0\xbd\xd0\xb0###Windows")))
		{
			DrawMenuItemI("Light Anim Editor", ICON_FA_LIGHTBULB, COMMAND_LIGHTANIM_EDITOR);

			if (ImGui::MenuItemI(NetAnomaly::Label("Macro Editor", "\xd0\xa0\xd0\xb5\xd0\xb4\xd0\xb0\xd0\xba\xd1\x82\xd0\xbe\xd1\x80 \xd0\xbc\xd0\xb0\xd0\xba\xd1\x80\xd0\xbe\xd1\x81\xd0\xbe\xd0\xb2"), ICON_FA_SQUARE_SHARE_NODES, ""))
			{
				static CUIMacroView* View = nullptr;
				if (View == nullptr)
				{
					View = new CUIMacroView;
					UI->Push(View);
				}

				View->Show(true);
			}

			ImGui::Separator();

			{
				bool selected = MainForm->GetLeftBarForm()->IsShowSnapList();
				if (ImGui::MenuItem(NetAnomaly::Label("Snapping in Scene panel", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd1\x8f\xd0\xb7\xd0\xba\xd0\xb0 \xd0\xb2 \xd0\xbf\xd0\xb0\xd0\xbd\xd0\xb5\xd0\xbb\xd0\xb8 \xc2\xab\xd0\xa1\xd1\x86\xd0\xb5\xd0\xbd\xd0\xb0\xc2\xbb"), "", &selected))
				{
					MainForm->GetLeftBarForm()->ShowSnapList(selected);
				}
			}
			{
				auto* left = MainForm->GetLeftBarForm();
				bool selected = left->HasPane(UILeftBarForm::Pane::Properties);
				if (ImGui::MenuItemI(NetAnomaly::Label("Object properties", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0 \xd0\xbe\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd0\xb0"), ICON_FA_GEAR, "", &selected))
					left->SetPane(UILeftBarForm::Pane::Properties, selected);
				selected = left->HasPane(UILeftBarForm::Pane::Placed);
				if (ImGui::MenuItem(NetAnomaly::Label("Placed objects", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82\xd1\x8b \xd0\xbd\xd0\xb0 \xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb5"), "", &selected))
					left->SetPane(UILeftBarForm::Pane::Placed, selected);
			}
			{
				auto* left = MainForm->GetLeftBarForm();
				bool selected = left->HasPane(UILeftBarForm::Pane::Log);
				if (ImGui::MenuItem(NetAnomaly::Label("Log", "\xd0\x96\xd1\x83\xd1\x80\xd0\xbd\xd0\xb0\xd0\xbb"), *GetCommandShortcat(COMMAND_LOG_COMMANDS), &selected))
					left->SetPane(UILeftBarForm::Pane::Log, selected);

				CUIThemeManager& ThemeInstance = CUIThemeManager::Get();
				bool selected2 = !ThemeInstance.IsClosed();
				if (ImGui::MenuItemI(NetAnomaly::Label("Theme", "\xd0\xa2\xd0\xb5\xd0\xbc\xd0\xb0"), ICON_FA_PAINT_ROLLER, "", &selected2))
				{
					if (selected2)
					{
						if (!UI->HasWindow<CUIThemeManager>())
						{
							UI->Push(&ThemeInstance);
						}
						ThemeInstance.Show(true);
					}
					else
						ThemeInstance.Show(false);
				}
			}

			ImGui::Separator();

			{
				if (ImGui::MenuItemI(NetAnomaly::Label("UI Widgets Test", "\xd0\xa2\xd0\xb5\xd1\x81\xd1\x82 \xd0\xb8\xd0\xbd\xd1\x82\xd0\xb5\xd1\x80\xd1\x84\xd0\xb5\xd0\xb9\xd1\x81\xd0\xb0"), ICON_FA_FLASK, ""))
				{
					auto& W = CUIWidgetsTest::Instance();

					if (!UI->HasWindow<CUIWidgetsTest>())
						UI->Push(&W, false);      // false = не удалять UI менеджером

					W.Show(true);
				}

			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Help###Help", "\xd0\xa1\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xba\xd0\xb0###Help"))) {
			if (ImGui::MenuItem(NetAnomaly::Label("Wiki", "\xd0\xa1\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xba\xd0\xb0"), ""))
			{

			}
			ImGui::Separator();
			if (ImGui::MenuItem(NetAnomaly::Label("About...", "\xd0\x9e \xd0\xbf\xd1\x80\xd0\xbe\xd0\xb3\xd1\x80\xd0\xb0\xd0\xbc\xd0\xbc\xd0\xb5..."), ""))
			{
				CUIHelp::Instance().Show();
				UI->Push(&CUIHelp::Instance(), false);
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu(NetAnomaly::Label("Plugins###Plugins", "\xd0\x9f\xd0\xbb\xd0\xb0\xd0\xb3\xd0\xb8\xd0\xbd\xd1\x8b###Plugins"), "")) {
			CPluginsManagers& PlugMngr = CPluginsManagers::Instance();

			bool NeedReinit = false;
			if (ImGui::MenuItem(NetAnomaly::Label("Reinit", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb7\xd0\xb0\xd0\xbf\xd1\x83\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c")))
			{
				PlugMngr.Reinit();
			}

			PlugPy->Load();
			PlugLua->Load();

			for (IPluginBase* Plug : PlugMngr.Plugins)
			{
				if (Plug->Type == EPluginType::Lua)
				{
					ImGui::Image(PlugLua->get_SRView()->GetRawSRV(), { 15, 15 });
				}
				else
				{
					ImGui::Image(PlugPy->get_SRView()->GetRawSRV(), { 15, 15 });
				}
				ImGui::SameLine();
				if (ImGui::MenuItem(Plug->Name.c_str(), ""))
				{
					if (Plug->IsSimple())
					{
						Plug->Run();
					}
					else
					{
						UI->Push(new CPluginUIRun(Plug));
					}
				}

				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip(Plug->Desc.c_str());
				}
			}
			ImGui::EndMenu();
		}

		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 405);
		ImGui::SetCursorPosY(4);

		if (UI->IsLoading)
		{
			ImGui::SetNextWindowBgAlpha(0);
			if (ImGui::BeginChild("##renderloader", {255, 22}, true))
			{
				ImGui::ProgressBar(UI->ProgressStatus / 100.f, {250, 22});
				ImGui::SameLine();

				const float TextSize = ImGui::CalcTextSize(UI->ProgressStatusName.c_str()).x;
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() - 255 + (125 - (TextSize / 2)));
				ImGui::Text(UI->ProgressStatusName.c_str());
			}
			ImGui::EndChild();
		}

		IXEndMainMenuBar();
	}

	ImGui::PopStyleColor();
	ImGui::PopStyleVar(1);

	SdkWorldBrowser::Draw();
	SdkGrass::DrawPanel();
	if (IsChooseFormDraw)
	{
		xr_string TextureName;
		bool Change = false;
		if (UIChooseForm::GetResult(Change, TextureName))
		{
			Scene->HighlightTexture(TextureName.c_str(), false, 0, 0, false);
			IsChooseFormDraw = false;
		}

		UIChooseForm::Update();
	}
}

void UIMainMenuForm::ExportLevelAsArchive()
{
	if (!std::filesystem::exists("export"))
	{
		std::filesystem::create_directory("export");
	}

	if (LTools->m_LastFileName.empty())
	{
		Msg("! Scene is empty!");
		return;
	}

	xr_path File = LTools->m_LastFileName;
	const xr_string LevelName = File.xfilename();

	xr_string FullPath = "export\\" + LevelName;
	if (std::filesystem::exists(FullPath.data()))
	{
		std::filesystem::remove_all(FullPath.data());
	}
	std::filesystem::create_directory(FullPath.data());

	ObjectIt _F = Scene->FirstObj(OBJCLASS_SCENEOBJECT);
	ObjectIt _E = Scene->LastObj(OBJCLASS_SCENEOBJECT);

	xr_path RawPath = (FullPath + "\\rawdata").data();
	xr_path GamePath = (FullPath + "\\gamedata").data();
	xr_path RawObjectPath = (RawPath.xstring() + "\\objects").data();
	xr_path RawGroupPath = (RawPath.xstring() + "\\groups").data();
	xr_path LevelPath = (RawPath.xstring() + "\\levels").data();
	xr_path TexturesObjectPath = (GamePath.xstring() + "\\textures").data();
	xr_path TextureLodsObjectPath = (TexturesObjectPath.xstring() + "\\lods").data();


	std::filesystem::create_directory(RawPath);
	std::filesystem::create_directory(RawObjectPath);
	std::filesystem::create_directory(RawGroupPath);
	std::filesystem::create_directory(LevelPath);
	std::filesystem::create_directory(GamePath);
	std::filesystem::create_directory(TexturesObjectPath);
	std::filesystem::create_directory(TextureLodsObjectPath);

	string_path GameTextures = {};
	FS.update_path(GameTextures, "$game_textures$", "");
	string_path Rawdata = {};
	FS.update_path(Rawdata, "$server_data_root$", "");

	auto ParseBumpFromTexture = [&](const xr_string& InFileThm)
	{
		ETextureThumbnail* pThmTexture = (ETextureThumbnail*)CreateThumbnail(InFileThm.c_str(), ECustomThumbnail::ETTexture, false);
		pThmTexture->Load(InFileThm.c_str(), "");

		if (pThmTexture != nullptr)
		{
			shared_str Temp = *pThmTexture->_Format().bump_name;

			if (Temp.size() > 0)
			{
				xr_string BumpTextureIn = xr_string(GameTextures) + *Temp + ".dds";
				xr_string BumpTextureOut = TexturesObjectPath.xstring() + "\\" + *Temp + ".dds";
				FS.file_copy(BumpTextureIn.c_str(), BumpTextureOut.c_str());

				BumpTextureIn = xr_string(GameTextures) + *Temp + "#.dds";
				BumpTextureOut = TexturesObjectPath.xstring() + "\\" + *Temp + "#.dds";
				FS.file_copy(BumpTextureIn.c_str(), BumpTextureOut.c_str());
			}
		}
	};
	
	auto ParseObject = [&](auto Obj, xr_path FilePath, xr_path DirFilePath)
	{
		auto Dirs = FilePath.xstring().Split('\\');
		for (size_t Iter = 0; Iter < Dirs.size() - 1; Iter++)
		{
			DirFilePath += ("\\" + Dirs[Iter]).data();
			if (!std::filesystem::exists(DirFilePath))
			{
				std::filesystem::create_directories(DirFilePath);
			}
		}

		xr_string InFile = xr_string(Rawdata) + "objects\\" + FilePath.xstring() + ".object";
		xr_string OutFile = DirFilePath.xstring() + "\\" + Dirs[Dirs.size() - 1] + ".object";
		FS.file_copy(InFile.c_str(), OutFile.c_str());

		// Parse textures
		for (CSurface* Surface : Obj->m_Surfaces)
		{
			DirFilePath = TexturesObjectPath;
			xr_string TextureName = Surface->m_Texture.c_str();
			TextureName += ".dds";

			auto Dirs = TextureName.Split('\\');

			for (size_t Iter = 0; Iter < Dirs.size() - 1; Iter++)
			{
				DirFilePath += ("\\" + Dirs[Iter]).data();
				if (!std::filesystem::exists(DirFilePath))
				{
					std::filesystem::create_directories(DirFilePath);
				}
			}

			InFile = GameTextures + TextureName;
			OutFile = DirFilePath.xstring() + "\\" + Dirs[Dirs.size() - 1];
			xr_string BaseFileName = DirFilePath.xstring() + "\\" + Dirs[Dirs.size() - 1];
			xr_string OutFileThm = BaseFileName.substr(0, BaseFileName.size() - 3) + "thm";
			xr_string InFileThm = InFile.substr(0, InFile.size() - 3) + "thm";
			FS.file_copy(InFile.c_str(), OutFile.c_str());
			FS.file_copy(InFileThm.c_str(), OutFileThm.c_str());

			// Parse bumps
			ParseBumpFromTexture(InFileThm);
		}
	};
	
	// LOD's
	auto CopyLodTexture = [&TextureLodsObjectPath](const xr_string& InputFile)
	{
		string_path LodTexturePath = {};
		FS.update_path(LodTexturePath, _game_textures_, (InputFile + ".dds").data());
		string_path LodTexturePathThm = {};
		FS.update_path(LodTexturePathThm, _game_textures_, (InputFile + ".thm").data());

		if (std::filesystem::exists(LodTexturePath))
		{
			xr_string OutLodTexture = TextureLodsObjectPath;
			OutLodTexture += "\\" + xr_path(InputFile).xfilename() + ".dds";

			std::filesystem::copy(LodTexturePath, OutLodTexture.data(), std::filesystem::copy_options::skip_existing);
		}

		if (!std::filesystem::exists(LodTexturePathThm))
			return;

		xr_string OutLodTextureThm = TextureLodsObjectPath;
		OutLodTextureThm += "\\" + xr_path(InputFile).xfilename() + ".thm";

		std::filesystem::copy(LodTexturePathThm, OutLodTextureThm.data(), std::filesystem::copy_options::skip_existing);
	};

	// Parse objects
	for (; _F != _E; _F++)
	{
		CSceneObject* Obj = (CSceneObject *)*_F;
		ParseObject(Obj, Obj->GetReference()->GetName(), RawObjectPath);
		
		const xr_string& LodTexture = Obj->GetReference()->GetLODTextureName();

		if (LodTexture.empty())
			continue;

		CopyLodTexture(LodTexture);
		CopyLodTexture(LodTexture + "_nm");
	}

	// Parse levels
	FS.file_copy(File.xstring().c_str(), (LevelPath / LevelName).xstring().c_str());

	xr_path LevelDir = File.xstring().substr(0, File.xstring().size() - xr_strlen(".level")).c_str();
	xr_path OutLevelDir = LevelPath / File.xfilename().substr(0, File.xfilename().size() - xr_strlen(".level")).c_str();
	std::filesystem::copy(LevelDir, OutLevelDir, std::filesystem::copy_options::update_existing | std::filesystem::copy_options::recursive);

	// Parse details 
	EDetailManager* pDetTool = (EDetailManager*)Scene->GetTool(OBJCLASS_DO);

	if (pDetTool->m_Base.name.size() > 0)
	{

		xr_string TexturePath = GameTextures;
		TexturePath += *pDetTool->m_Base.name;
		TexturePath += ".dds";

		xr_string TexturePathOut = TexturesObjectPath;
		TexturePathOut += "\\";
		TexturePathOut += *pDetTool->m_Base.name;
		TexturePathOut += ".dds";

		xr_path TextureMask = TexturePathOut;
		TextureMask = TextureMask.parent_path();

		if (!std::filesystem::exists(TextureMask))
		{
			std::filesystem::create_directories(TextureMask);
		}

		std::filesystem::copy(TexturePath.data(), TexturePathOut.data(), std::filesystem::copy_options::update_existing);
	}

	for (CDetail* DetObjPtr : pDetTool->objects)
	{
		EDetail* NormalPtr = (EDetail*)DetObjPtr;
		ParseObject(NormalPtr->m_pRefs, NormalPtr->m_pRefs->GetName(), RawObjectPath);
	}
}
