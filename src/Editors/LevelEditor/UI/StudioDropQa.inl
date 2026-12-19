#pragma once
#include <imgui_internal.h>
#include <chrono>
#include <filesystem>

// This opt-in test only feeds ImGui events, never system mouse input.
namespace StudioDropQa
{
	using Clock = std::chrono::steady_clock;
	static ImVec2 Source;
	static ImVec2 Target;
	static int Step = -1;
	static ImGuiID Hook = 0;
	static Clock::time_point Next;
	static string_path Map = {};
	static Fvector Origin;
	static Fvector Moved;

	static void Finish(const char* Result)
	{
		Msg("* [Studio drop] %s step=%d", Result, Step);
		xrLogger::FlushLog();
		if (Hook)
		{
			ImGui::RemoveContextHook(ImGui::GetCurrentContext(), Hook);
			Hook = 0;
		}
		Step = -1;
	}

	static void Input(ImGuiContext*, ImGuiContextHook*)
	{
		if (Step < 0 || Step > 4)
		{
			return;
		}
		auto& IO = ImGui::GetIO();
		const ImVec2 Mouse = Step < 2 ? Source : Target;
		IO.AddMousePosEvent(Mouse.x, Mouse.y);
		IO.AddMouseButtonEvent(0, Step == 1 || Step == 2 || Step == 3);
	}

	static void Start()
	{
		if (!strstr(Core.Params, "-studio-drop-check") || !std::filesystem::is_regular_file("import/isolated.flag"))
		{
			return;
		}
		LUI->LoaderEvent.wait();
		FS.update_path(Map, _maps_, "studio_drop_test.level");
		auto Folder = std::filesystem::path(Map).replace_extension();
		if (Scene->ObjCount() || Scene->IsUnsaved() || !Tools->GetEditFileName().empty() ||
			std::filesystem::exists(Map) || std::filesystem::exists(Folder))
		{
			Finish("REFUSED occupied fixture");
			return;
		}
		Step = 0;
		Next = Clock::now() + std::chrono::seconds(3);
	}

	static void Tick()
	{
		if (Step < 0 || Clock::now() < Next)
		{
			return;
		}
		Next = Clock::now() + std::chrono::milliseconds(500);
		if (!Step)
		{
			auto* Window = ImGui::FindWindowByName("Render##0");
			if (!Window || Source.x <= 0 || Source.y <= 0 || Scene->ObjCount() || Scene->IsUnsaved())
			{
				Finish("FAIL missing visible fixture");
				return;
			}
			Target = ImVec2(Window->Pos.x + Window->Size.x * .50f, Window->Pos.y + Window->Size.y * .67f);
			ImGuiContextHook Config{};
			Config.Type = ImGuiContextHookType_NewFramePre;
			Config.Callback = Input;
			Hook = ImGui::AddContextHook(ImGui::GetCurrentContext(), &Config);
			Msg("* [Studio drop] source %.1f %.1f target %.1f %.1f", Source.x, Source.y, Target.x, Target.y);
		}
		if (Step <= 4)
		{
			const auto* Payload = ImGui::GetDragDropPayload();
			Msg("* [Studio drop] input %d payload=%s", Step, Payload ? Payload->DataType : "none");
			xrLogger::FlushLog();
			++Step;
			return;
		}
		if (Hook)
		{
			ImGui::RemoveContextHook(ImGui::GetCurrentContext(), Hook);
			Hook = 0;
		}
		if (Scene->ObjCount(OBJCLASS_SCENEOBJECT) != 1)
		{
			Finish("FAIL object count");
			return;
		}
		auto* Object = Scene->ListObj(OBJCLASS_SCENEOBJECT).front();
		if (!Object->RefName() || xr_strcmp(Object->RefName(), "burer") != 0)
		{
			Finish("FAIL object reference");
			return;
		}
		const Fvector Position = Object->GetPosition();
		Msg("* [Studio drop] step=%d xyz=%.4f %.4f %.4f undo=%d redo=%d", Step, Position.x, Position.y, Position.z, Scene->GetUndoCount(), Scene->GetRedoCount());
		xrLogger::FlushLog();
		switch (Step)
		{
		case 5:
			Origin = Position;
			Moved = Origin;
			Moved.x += 1.25f;
			Object->NumSetPosition(Moved);
			Object->UpdateTransform(true);
			Scene->UndoSave();
			break;
		case 6:
			if (!Position.similar(Moved) || !Scene->Undo())
			{
				Finish("FAIL undo");
				return;
			}
			break;
		case 7:
			if (!Position.similar(Origin) || !Scene->Redo())
			{
				Finish("FAIL redo");
				return;
			}
			break;
		case 8:
			if (!Position.similar(Moved) || std::filesystem::exists(Map))
			{
				Finish("FAIL transformed position or occupied output");
				return;
			}
			Scene->SaveLTX(Map, false, true);
			break;
		case 9:
			if (!std::filesystem::is_regular_file(Map))
			{
				Finish("FAIL save");
				return;
			}
			Scene->Unload(true);
			if (!Scene->LoadLTX(Map, false))
			{
				Finish("FAIL reopen");
				return;
			}
			break;
		case 10:
			Finish(Position.similar(Moved, 0.001f) ? "PASS" : "FAIL restored position");
			return;
		}
		++Step;
	}
}

void RecordDropSource(ImVec2 TopLeft)
{
	StudioDropQa::Source = ImVec2(TopLeft.x + 20, TopLeft.y + 20);
}
