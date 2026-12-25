#pragma once

namespace NetAnomaly
{
	class StudioPalette
	{
		struct Entry
		{
			const char* En;
			const char* Ru;
			const char* Aliases;
			int Workspace;
			u32 Command = 0;
			u32 Parameter = 0;
		};

		char Filter[160] = {};
		int Selected = 0;

		static bool Available(const Entry& Item)
		{
			if (Item.Workspace >= 0)
			{
				return Item.Workspace != Active;
			}
			const auto& Registry = GetEditorCommands();
			return Item.Command < Registry.size() && Registry[Item.Command] != nullptr;
		}

		static bool Allowed()
		{
			return UI && !UI->IsLoading && !UI->IsPlayInEditor() && !UI->IsMouseCaptured() && Requested < 0;
		}

	public:
		void Draw(ImVec2 Position, float Width, float Height)
		{
			const auto Text = [](const auto* Value) { return reinterpret_cast<const char*>(Value); };
			constexpr const char* Id = "###StudioPalette";
			const auto& IO = ImGui::GetIO();
			const bool Hotkey = IO.KeyCtrl && IO.KeyShift && !IO.KeyAlt && !IO.KeySuper &&
				!IO.WantTextInput && !ImGui::IsAnyItemActive() &&
				!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
				ImGui::IsKeyPressed(ImGuiKey_P, false);
			ImGui::SetCursorPos(Position);
			const bool Enabled = Allowed();
			ImGui::BeginDisabled(!Enabled);
			const bool Button = ImGui::Button(ICON_FA_MAGNIFYING_GLASS "##StudioSearch", {Width, Height});
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("%s", Label("Find a command   Ctrl+Shift+P", Text(u8"Поиск команд   Ctrl+Shift+P")));
			}
			if (Enabled && (Button || Hotkey))
			{
				Filter[0] = 0;
				Selected = 0;
				ImGui::OpenPopup(Id);
			}
			if (!ImGui::IsPopupOpen(Id))
			{
				return;
			}

			const auto* Viewport = ImGui::GetMainViewport();
			const float Em = ImGui::GetFontSize();
			ImGui::SetNextWindowPos({Viewport->WorkPos.x + Viewport->WorkSize.x * .5f,
				Viewport->WorkPos.y + Height * 2.8f}, ImGuiCond_Always, {.5f, 0.f});
			ImGui::SetNextWindowSize({std::min(Em * 35.f, Viewport->WorkSize.x * .92f),
				std::min(Em * 21.f, Viewport->WorkSize.y * .72f)});
			if (!ImGui::BeginPopup(Id, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
			{
				return;
			}
			if (!Enabled || ImGui::IsKeyPressed(ImGuiKey_Escape))
			{
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return;
			}
			const Entry Items[] = {
				{"Level", Text(u8"Уровень"), Text(u8"map world сцена карта локация"), 0},
				{"Models & Animation", Text(u8"Модели и анимация"), Text(u8"actor mesh skeleton клип кости меш npc"), 1},
				{"Terrain", Text(u8"Рельеф"), Text(u8"landscape terrain кисть земля террейн терейн"), 2},
				{"Materials", Text(u8"Материалы"), Text(u8"shader шейдер"), 3},
				{"Particles", Text(u8"Частицы"), Text(u8"fx effects эффекты"), 4},
				{"Frame all", Text(u8"Показать всё"), Text(u8"zoom extent камера вписать"), -1, COMMAND_ZOOM_EXTENTS},
				{"Frame selection", Text(u8"Показать выделение"), Text(u8"zoom selected камера фокус"), -1, COMMAND_ZOOM_EXTENTS, 1},
				{"Toggle grid", Text(u8"Сетка"), Text(u8"вид показать скрыть"), -1, COMMAND_TOGGLE_GRID},
				{"Toggle wireframe", Text(u8"Каркас"), Text(u8"вид полигоны сетка меша"), -1, COMMAND_TOGGLE_RENDER_WIRE},
				{"Preferences", Text(u8"Настройки редактора"), Text(u8"settings параметры"), -1, COMMAND_EDITOR_PREF},
				{"Undo", Text(u8"Отменить действие"), Text(u8"назад ctrl z"), -1, COMMAND_UNDO},
				{"Redo", Text(u8"Повторить действие"), Text(u8"вернуть ctrl y"), -1, COMMAND_REDO}
			};
			const bool Opening = ImGui::IsWindowAppearing();
			if (Opening)
			{
				ImGui::SetKeyboardFocusHere();
			}
			ImGui::SetNextItemWidth(-1);
			const bool Changed = ImGui::InputTextWithHint("##query", Label("Find command or editor...", Text(u8"Найти команду или редактор…")), Filter, sizeof(Filter));
			if (Changed)
			{
				Selected = 0;
			}
			xr_string Query(Filter);
			CommandSearch::Fold(Query);
			const Entry* Results[std::size(Items)];
			int Count = 0;
			for (const auto& Item : Items)
			{
				if (!Available(Item))
				{
					continue;
				}
				xr_string Names = xr_string(Item.En) + " " + Item.Ru + " " + Item.Aliases;
				CommandSearch::Fold(Names);
				if (CommandSearch::Matches({Names.c_str(), Names.size()}, {Query.c_str(), Query.size()}))
				{
					Results[Count++] = &Item;
				}
			}
			const bool Down = ImGui::IsKeyPressed(ImGuiKey_DownArrow);
			const bool Up = ImGui::IsKeyPressed(ImGuiKey_UpArrow);
			Selected = Count ? (Selected + Count + int(Down) - int(Up)) % Count : 0;
			const Entry* Action = !Opening && Count && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
				ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) ? Results[Selected] : nullptr;
			ImGui::Separator();
			if (ImGui::BeginChild("##commands", {0, 0}))
			{
				if (!Count)
				{
					ImGui::TextDisabled("%s", Label("No matching commands", Text(u8"Команды не найдены")));
				}
				for (int I = 0; I < Count; ++I)
				{
					const Entry& Item = *Results[I];
					const char* Icon = Item.Workspace >= 0 ? ICON_FA_LAYER_GROUP : ICON_FA_ANGLE_RIGHT;
					ImGui::AlignTextToFramePadding();
					ImGui::TextColored({1.f, .77f, .4f, 1.f}, "%s", Icon);
					ImGui::SameLine(Em * 2);
					ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(94, 74, 44, 255));
					if (ImGui::Selectable(Label(Item.En, Item.Ru), I == Selected, ImGuiSelectableFlags_DontClosePopups, {0, ImGui::GetFrameHeight()}))
					{
						Action = &Item;
					}
					ImGui::PopStyleColor();
					if (I == Selected && (Up || Down || Opening || Changed))
					{
						ImGui::SetScrollHereY();
					}
				}
			}
			ImGui::EndChild();
			if (Action)
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			if (Action && Allowed() && Available(*Action))
			{
				if (Action->Workspace >= 0)
				{
					Requested = Action->Workspace;
				}
				else
				{
					ExecCommand(Action->Command, Action->Parameter);
				}
			}
		}
	};
}
