
#include <imgui_internal.h>
#include <cmath>
#include <fstream>

#if __has_include("../Editor/Utils/SdkNpcLogic.inl")
#include "../Editor/Utils/SdkNpcLogic.inl"
#define NETANOMALY_NPC_LOGIC_PANE 1
#endif

namespace SdkWorldBrowser
{
	void DrawRoutesInWorkspace();
}

namespace SdkBottomWorkspace
{
	constexpr char Window[] = "Проект###lzBottomWorkspace";

	struct GameLogicReference
	{
		std::string Kind, Section, Label, File;
	};

	const std::vector<GameLogicReference>& GetGameLogicReference()
	{
		// UTF-8 data extracted from active Lost Zone configs. No class loading or placement.
		static const auto Rows = []
		{
			std::vector<GameLogicReference> Result;
			std::ifstream Input("sdk-data\\game-logic-reference.tsv", std::ios::binary);
			std::string Line;
			if (!std::getline(Input, Line))
				return Result;
			if (!Line.empty() && Line.back() == '\r')
				Line.pop_back();
			if (Line != "kind\tsection\tlabel\tfile")
				return Result;
			while (Result.size() < 4096 && std::getline(Input, Line))
			{
				if (!Line.empty() && Line.back() == '\r')
					Line.pop_back();
				if (Line.size() > 4096 || Line.find('\0') != std::string::npos)
					continue;
				const auto A = Line.find('\t');
				if (A == std::string::npos)
					continue;
				const auto B = Line.find('\t', A + 1);
				if (B == std::string::npos)
					continue;
				const auto C = Line.find('\t', B + 1);
				if (C == std::string::npos || B <= A + 1 || C <= B + 1 || C + 1 >= Line.size() ||
					Line.find('\t', C + 1) != std::string::npos)
					continue;
				const auto Kind = Line.substr(0, A);
				if (Kind == "npc" || Kind == "trader" || Kind == "smart" || Kind == "mutant")
					Result.push_back({ Kind, Line.substr(A + 1, B - A - 1), Line.substr(B + 1, C - B - 1), Line.substr(C + 1) });
			}
			Msg("* [Workspace] read-only Lost Zone config reference: %zu", Result.size());
			return Result;
		}();
		return Rows;
	}

	void DrawGameLogicReference(const char* Kind)
	{
		ImGui::TextWrapped("Записи из конфигов Lost Zone. Можно скопировать секцию; эти игровые классы нельзя разместить из справки.");
		const auto& Rows = GetGameLogicReference();
		if (Rows.empty())
		{
			ImGui::TextDisabled("Файл справки не установлен в этом профиле SDK.");
			return;
		}
		ImGui::PushID(Kind);
		static ImGuiTextFilter Filter;
		static std::string LastKind;
		if (LastKind != Kind)
		{
			Filter.Clear();
			LastKind = Kind;
		}
		ImGui::SetNextItemWidth(-1);
		if (ImGui::InputTextWithHint("##logicReferenceFilter", "Поиск названия, секции или файла", Filter.InputBuf, sizeof(Filter.InputBuf)))
			Filter.Build();
		std::vector<const GameLogicReference*> Visible;
		size_t Total = 0;
		for (const auto& Row : Rows)
		{
			if (Row.Kind != Kind)
				continue;
			++Total;
			if (!Filter.IsActive() || Filter.PassFilter((Row.Label + " " + Row.Section + " " + Row.File).c_str()))
				Visible.push_back(&Row);
		}
		ImGui::TextDisabled("Показано %zu из %zu. Нажмите на запись, чтобы скопировать секцию.", Visible.size(), Total);
		if (!Visible.empty() && ImGui::BeginTable("##gameLogicReference", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
			ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY, ImVec2(0, 0)))
		{
			ImGui::TableSetupColumn("Название");
			ImGui::TableSetupColumn("Секция");
			ImGui::TableSetupColumn("Файл конфига");
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableHeadersRow();

			ImGuiListClipper Clipper;
			Clipper.Begin(static_cast<int>(Visible.size()));
			while (Clipper.Step())
			{
				for (int I = Clipper.DisplayStart; I < Clipper.DisplayEnd; ++I)
				{
					const auto& Row = *Visible[I];
					ImGui::PushID(I);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (ImGui::Selectable(Row.Label.c_str(), false, ImGuiSelectableFlags_SpanAllColumns))
						ImGui::SetClipboardText(Row.Section.c_str());
					if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
						ImGui::SetTooltip("%s\n%s", Row.Section.c_str(), Row.File.c_str());
					ImGui::TableSetColumnIndex(1);
					ImGui::TextUnformatted(Row.Section.c_str());
					ImGui::TableSetColumnIndex(2);
					ImGui::TextUnformatted(Row.File.c_str());
					ImGui::PopID();
				}
			}
			ImGui::EndTable();
		}
		ImGui::PopID();
	}

	void DockOnFirstUse(bool& Initialized)
	{
		if (Initialized)
			return;

		ImGuiWindow* Host = ImGui::FindWindowByName("MyDockspace");
		if (!Host)
			return;
		const ImGuiID Root = Host->GetID("MyDockspace");
		ImGuiDockNode* Center = ImGui::DockBuilderGetCentralNode(Root);
		if (!Center || !Center->IsLeafNode() || Center->Size.y < 240.f)
			return;

		Initialized = true;
		// Respect a layout already saved for the new window. The old Content
		// Browser often has a floating entry, so it is deliberately not reused.
		if (ImGui::FindWindowSettingsByID(ImHashStr(Window)))
			return;

		const bool DockViewport = !ImGui::FindWindowSettingsByID(ImHashStr("Render##0"));
		ImGuiID Bottom = 0, Main = 0;
		const float Ratio = std::clamp(GUIManager->ScaleByDpi(310.f) / Center->Size.y, .24f, .40f);
		ImGui::DockBuilderSplitNode(Center->ID, ImGuiDir_Down, Ratio, &Bottom, &Main);
		if (Bottom)
		{
			ImGui::DockBuilderDockWindow(Window, Bottom);
			// Fresh profile: give the primary viewport the empty center.
			// Existing viewport placements (docked or floating) stay with the user.
			if (DockViewport && Main)
				ImGui::DockBuilderDockWindow("Render##0", Main);
			ImGui::DockBuilderFinish(Root);
			ImGui::SetNextWindowDockID(Bottom, ImGuiCond_Always);
			Msg("* [Workspace] bottom project dock initialized");
		}
	}
}

void CContentView::OpenLogicWorkspace()
{
	PendingWorkspaceTab = 1;
	LogicPage = ELogicPage::Spawns;
	FocusWorkspace = true;
}

void CContentView::OpenAssetsWorkspace()
{
	PendingWorkspaceTab = 0;
	FocusWorkspace = true;
}

void CContentView::OpenGamePreviewWorkspace()
{
	PendingWorkspaceTab = 2;
	FocusWorkspace = true;
}

void CContentView::SetGamePreviewPanel(void (*Panel)())
{
	GamePreviewPanel = Panel;
}

void CContentView::DrawWorkspaceTabs()
{
	if (FocusWorkspace)
	{
		ImGui::SetNextWindowFocus();
		FocusWorkspace = false;
	}
	SdkBottomWorkspace::DockOnFirstUse(WorkspaceDockInitialized);
	ImGui::SetNextWindowSize(ImVec2(GUIManager->ScaleByDpi(960.f), GUIManager->ScaleByDpi(310.f)), ImGuiCond_FirstUseEver);

	if (ImGui::Begin(SdkBottomWorkspace::Window))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.f, 4.f));
		if (ImGui::BeginTabBar("##lzWorkspaceTabs"))
		{
			const auto Select = [this](int Tab)
			{
				return PendingWorkspaceTab == Tab ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
			};
			if (ImGui::BeginTabItem("Ассеты###assets", nullptr, Select(0)))
			{
				if (PendingWorkspaceTab == 0)
					PendingWorkspaceTab = -1;
				DrawAssetsWorkspace();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Логика###logic", nullptr, Select(1)))
			{
				if (PendingWorkspaceTab == 1)
					PendingWorkspaceTab = -1;
				DrawLogicWorkspace();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Предпросмотр###preview", nullptr, Select(2)))
			{
				if (PendingWorkspaceTab == 2)
					PendingWorkspaceTab = -1;
				if (GamePreviewPanel)
					GamePreviewPanel();
				else
					ImGui::TextWrapped("Этот профиль пока не подключил отдельный игровой режим просмотра. Обычная сцена остаётся доступна сверху.");
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		ImGui::PopStyleVar();
	}
	ImGui::End();
}

void CContentView::DrawLogicWorkspace()
{
	if (!ImGui::BeginTable("##lzLogicAreas", 2, ImGuiTableFlags_Resizable, ImVec2(0, -1)))
		return;
	ImGui::TableSetupColumn("##Categories", ImGuiTableColumnFlags_WidthFixed, GUIManager->ScaleByDpi(190.f));
	ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthStretch);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::BeginChild("##lzLogicCategories", ImVec2(0, 0), ImGuiChildFlags_Borders))
	{
		const auto Row = [this](const char* Label, ELogicPage Page)
		{
			if (ImGui::Selectable(Label, LogicPage == Page))
				LogicPage = Page;
		};
		Row("Спавны", ELogicPage::Spawns);
		Row("Переходы", ELogicPage::Routes);
		Row("Торговцы", ELogicPage::Traders);
		Row("НПС", ELogicPage::Npcs);
		Row("Маршруты и смарты", ELogicPage::NpcRoutes);
	}
	ImGui::EndChild();
	ImGui::TableSetColumnIndex(1);
	if (ImGui::BeginChild("##lzLogicContent", ImVec2(0, 0), ImGuiChildFlags_Borders))
	{
		using View = LevelEditorSpawnPalette::EView;

		const auto NativeAndReference = [this](const char* Kind, View NativeView, bool ShowMutants)
		{
			if (ImGui::BeginTabBar("##readOnlyVsNative"))
			{
				if (ImGui::BeginTabItem("Из игры · только справка"))
				{
					SdkBottomWorkspace::DrawGameLogicReference(Kind);
					ImGui::EndTabItem();
				}
				if (ShowMutants && ImGui::BeginTabItem("Мутанты · только справка"))
				{
					SdkBottomWorkspace::DrawGameLogicReference("mutant");
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Размещение из SDK"))
				{
					ImGui::TextWrapped("Здесь только нативные спавны, поддерживаемые редактором. Скриптовые варианты Lost Zone перечислены в справке.");
					WorkspaceSpawnPalette.DrawEmbedded(NativeView);
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
		};
		switch (LogicPage)
		{
		case ELogicPage::Spawns:
			WorkspaceSpawnPalette.DrawEmbedded(View::All);
			break;
		case ELogicPage::Routes:
			SdkWorldBrowser::DrawRoutesInWorkspace();
			break;
		case ELogicPage::Traders:
			ImGui::PushID("trader");
			NativeAndReference("trader", View::Traders, false);
			ImGui::PopID();
			break;
		case ELogicPage::Npcs:
			ImGui::PushID("npc");
			NativeAndReference("npc", View::Npcs, true);
			ImGui::PopID();
			break;
		case ELogicPage::NpcRoutes:
#ifdef NETANOMALY_NPC_LOGIC_PANE
			if (ImGui::BeginTabBar("##routeOrSmartReference"))
			{
				if (ImGui::BeginTabItem("Маршруты и параметры"))
				{
					SdkNpcLogic::Draw();
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Смарты · только справка"))
				{
					SdkBottomWorkspace::DrawGameLogicReference("smart");
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
#else
			ImGui::TextWrapped("Доступны штатные точки пути. Игровая привязка НПС и смарт-террейна не подключена в этой сборке.");
			ImGui::BeginDisabled(!Scene || !Scene->valid() || Scene->locked() || Scene->IsPlayInEditor());
			if (ImGui::Button("Инструмент путей"))
				ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_WAY);
			ImGui::EndDisabled();
#endif
			break;
		}
	}
	ImGui::EndChild();
	ImGui::EndTable();
}

void CContentView::GoToAssetFolder(const char* Alias, const char* Subdirectory)
{
	if (!FS.path_exist(Alias))
		return;
	string_path Folder = {};
	FS.update_path(Folder, Alias, Subdirectory);
	std::error_code Error;
	if (!std::filesystem::is_directory(Folder, Error))
	{
		// The importer creates its own folder on the first successful import.
		FS.update_path(Folder, Alias, "");
		Error.clear();
		if (!std::filesystem::is_directory(Folder, Error))
			return;
	}
	MountedAssetKind = EMountedAssetKind::None;
	CurrentDir = Folder;
	IsFindResult = IsSpawnElement = IsParticles = false;
	VirtualPath.clear();
	SelectedObjects.clear();
	std::memset(FindStr, 0, sizeof(FindStr));
	RescanDirectory();
}

void CContentView::DrawAssetShortcuts()
{
	const auto Shortcut = [this](const char* Label, const char* Alias, const char* Tail)
	{
		if (ImGui::Selectable(Label, false))
			GoToAssetFolder(Alias, Tail);
	};
	ImGui::TextDisabled("Библиотека");
	Shortcut("Модели сцены", "$objects$", "");
	Shortcut("Импортированные", "$objects$", "imports\\");
	if (FS.path_exist("$objects$"))
	{
		string_path Vehicles = {};
		FS.update_path(Vehicles, "$objects$", "vehicles\\");
		std::error_code Error;
		if (std::filesystem::is_directory(Vehicles, Error))
			Shortcut("Транспорт", "$objects$", "vehicles\\");
	}
	Shortcut("Группы", "$groups$", "");
	Shortcut("Террейн", "$server_data_root$", "terrain\\");
	ImGui::Separator();
	ImGui::TextDisabled("Исходные ресурсы игры");
	if (ImGui::Selectable("Текстуры DDS", MountedAssetKind == EMountedAssetKind::Textures))
		SelectMountedAssets(EMountedAssetKind::Textures);
	if (ImGui::Selectable("Модели OGF", MountedAssetKind == EMountedAssetKind::Meshes))
		SelectMountedAssets(EMountedAssetKind::Meshes);
	ImGui::Separator();
}

void CContentView::SelectMountedAssets(EMountedAssetKind Kind)
{
	if (MountedAssetKind == Kind)
		return;
	MountedAssetKind = Kind;
	SelectedMountedPath.clear();
	SelectedMountedTexture.destroy();
	MountedAssetFilter.Clear();
	MountedAssetFolder.clear();
	MountedAssets.clear();
	MountedFolders.clear();
	RebuildMountedAssets();
}

void CContentView::RebuildMountedAssets()
{
	MountedAssets.clear();
	MountedFolders.clear();
	const bool Textures = MountedAssetKind == EMountedAssetKind::Textures;
	const char* Alias = Textures ? "$game_textures$" : "$game_meshes$";
	if (!FS.path_exist(Alias))
	{
		VisibleMountedAssets.clear();
		return;
	}
	FS_FileSet Entries;
	FS.file_list(Entries, Alias, FS_ListFiles, Textures ? "*.dds" : "*.ogf");
	for (const auto& Entry : Entries)
	{
		xr_string Path = Entry.name;
		xr_strlwr(Path);
		const size_t Slash = Path.find_first_of("\\/");
		if (!Path.ends_with(Textures ? ".dds" : ".ogf"))
			continue;
		MountedAssets.push_back({ Path, Platform::ANSI_TO_UTF8(Path.c_str()) });
		if (Slash != xr_string::npos)
			MountedFolders.push_back(Path.substr(0, Slash));
	}
	std::sort(MountedFolders.begin(), MountedFolders.end());
	MountedFolders.erase(std::unique(MountedFolders.begin(), MountedFolders.end()), MountedFolders.end());
	RefreshMountedAssetFilter();
	Msg("* [Workspace] indexed %zu effective %s", MountedAssets.size(), Alias);
}

void CContentView::RefreshMountedAssetFilter()
{
	VisibleMountedAssets.clear();
	VisibleMountedAssets.reserve(MountedAssets.size());
	for (size_t I = 0; I < MountedAssets.size(); ++I)
	{
		const auto& Asset = MountedAssets[I];
		const size_t Slash = Asset.Path.find_first_of("\\/");
		if (!MountedAssetFolder.empty() &&
			(Slash == xr_string::npos || Asset.Path.compare(0, Slash, MountedAssetFolder) != 0))
			continue;
		if (MountedAssetFilter.PassFilter(Asset.Caption.c_str()))
			VisibleMountedAssets.push_back(I);
	}
}

void CContentView::DrawMountedAssetList()
{
	const bool Textures = MountedAssetKind == EMountedAssetKind::Textures;
	ImGui::TextUnformatted(Textures ? "Игровые текстуры DDS" : "Игровые модели OGF");
	ImGui::SameLine();
	ImGui::TextDisabled("%zu", MountedAssets.size());
	ImGui::SameLine();
	if (ImGui::SmallButton("Обновить##mounted"))
	{
		SelectedMountedPath.clear();
		SelectedMountedTexture.destroy();
		RebuildMountedAssets();
	}

	ImGui::SetNextItemWidth(GUIManager->ScaleByDpi(150.f));
	bool FilterChanged = false;
	const xr_string FolderLabel = MountedAssetFolder.empty() ? "Все папки" : Platform::ANSI_TO_UTF8(MountedAssetFolder.c_str());
	if (ImGui::BeginCombo("##mountedFolder", FolderLabel.c_str()))
	{
		if (ImGui::Selectable("Все папки", MountedAssetFolder.empty()))
		{
			MountedAssetFolder.clear();
			FilterChanged = true;
		}
		for (const auto& Folder : MountedFolders)
		{
			if (ImGui::Selectable(Platform::ANSI_TO_UTF8(Folder.c_str()).c_str(), Folder == MountedAssetFolder))
			{
				MountedAssetFolder = Folder;
				FilterChanged = true;
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-1);
	if (ImGui::InputTextWithHint("##mountedFilter", "Поиск по пути", MountedAssetFilter.InputBuf, sizeof(MountedAssetFilter.InputBuf)))
	{
		MountedAssetFilter.Build();
		FilterChanged = true;
	}
	if (FilterChanged)
		RefreshMountedAssetFilter();

	const float Side = SelectedMountedPath.empty() ? 0.f : GUIManager->ScaleByDpi(178.f);
	if (ImGui::BeginChild("##lzMountedList", ImVec2(Side == 0.f ? 0.f : -Side, 0), ImGuiChildFlags_Borders))
	{
		if (VisibleMountedAssets.empty())
			ImGui::TextDisabled("Ничего не найдено");
		ImGuiListClipper Clipper;
		Clipper.Begin(static_cast<int>(VisibleMountedAssets.size()));
		while (Clipper.Step())
		{
			for (int I = Clipper.DisplayStart; I < Clipper.DisplayEnd; ++I)
			{
				const auto& Asset = MountedAssets[VisibleMountedAssets[I]];
				ImGui::PushID(Asset.Path.c_str());
				if (ImGui::Selectable(Asset.Caption.c_str(), SelectedMountedPath == Asset.Path))
				{
					SelectedMountedPath = Asset.Path;
					SelectedMountedTexture.destroy();
					if (Textures)
					{
						const xr_string Stem = Asset.Path.substr(0, Asset.Path.size() - 4);
						string_path Filename = {};
						if (FS.exist(Filename, "$game_textures$", Stem.c_str(), ".dds"))
						{
							auto* File = FS.r_open(Filename);
							u32 Magic = 0;
							if (File && File->length() >= 128)
								Magic = File->r_u32();
							if (File)
								FS.r_close(File);
							if (Magic == 0x20534444u)
							{
								SelectedMountedTexture = EDevice->Resources->_CreateTexture(Stem.c_str());
								if (SelectedMountedTexture)
									SelectedMountedTexture->Load();
							}
						}
					}
				}
				ImGui::PopID();
			}
		}
	}
	ImGui::EndChild();
	if (Side > 0.f)
	{
		ImGui::SameLine();
		if (ImGui::BeginChild("##lzMountedPreview", ImVec2(0, 0), ImGuiChildFlags_Borders))
		{
			if (SelectedMountedTexture && SelectedMountedTexture->get_SRView())
				ImGui::Image(SelectedMountedTexture->get_SRView()->GetRawSRV(), ImVec2(Side - 25.f, Side - 25.f));
			else
				ImGui::TextWrapped(Textures ? "Нет миниатюры" : "OGF из игры. Для правки геометрии нужен редактируемый .object.");
			ImGui::TextWrapped("%s", Platform::ANSI_TO_UTF8(SelectedMountedPath.c_str()).c_str());
			if (ImGui::SmallButton("Копировать путь"))
				ImGui::SetClipboardText(Platform::ANSI_TO_UTF8(SelectedMountedPath.c_str()).c_str());
		}
		ImGui::EndChild();
	}
}
