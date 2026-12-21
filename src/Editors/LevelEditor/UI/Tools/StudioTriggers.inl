#pragma once
#include "../../../Studio/Language.h"
#include "../../Editor/Entry/WayPoint/WayPoint.h"
#include "../../../../xrServerEntities/xrServer_Objects_ALife.h"

namespace StudioTriggers
{
	using NetAnomaly::Label;

	static void Commit()
	{
		ExecCommand(COMMAND_UPDATE_PROPERTIES);
		Scene->UndoSave();
	}

	static void AddVolume(CSpawnPoint& Spawn, CEditShape* Shape, bool Sphere)
	{
		const bool Attach = !Shape;
		if (Attach)
		{
			string256 Name = {};
			Scene->GenObjectName(OBJCLASS_SHAPE, Name, "trigger");
			Shape = static_cast<CEditShape*>(Scene->GetOTool(OBJCLASS_SHAPE)->CreateObject(nullptr, Name));
			Shape->SetPosition(Spawn.GetPosition());
			Shape->SetRotation(Spawn.GetRotation());
		}
		if (Sphere)
		{
			Fsphere Ball;
			Ball.P.set(0.f, 1.f, 0.f);
			Ball.R = 1.5f;
			Shape->add_sphere(Ball);
		}
		else
		{
			Fmatrix Box;
			Box.scale(2.f, 2.5f, 1.f);
			Box.c.set(0.f, 1.25f, 0.f);
			Shape->add_box(Box);
		}
		if (Attach)
		{
			if (!Spawn.AttachObject(Shape))
			{
				xr_delete(Shape);
				return;
			}
			Spawn.Select(true);
		}
		Commit();
	}

	static void EditVolume(CEditShape& Shape, CShapeData::shape_def& Part)
	{
		bool Changed = false;
		bool Finished = false;
		auto Vector = [&](const char* Caption, Fvector& Value, float Minimum, float Maximum)
		{
			ImGui::TextUnformatted(Caption);
			ImGui::SetNextItemWidth(-1.f);
			ImGui::PushID(Caption);
			const bool Edited = ImGui::DragFloat3("##xyz", &Value.x, .025f, Minimum, Maximum, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			Finished |= ImGui::IsItemDeactivatedAfterEdit();
			ImGui::PopID();
			return Edited;
		};
		const char* Offset = Label("Local offset, m", "\xd0\xa1\xd0\xbc\xd0\xb5\xd1\x89\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5 XYZ, \xd0\xbc");
		if (Part.type == CShapeData::cfSphere)
		{
			Fsphere& Sphere = Part.data.sphere;
			Changed |= Vector(Offset, Sphere.P, -10000.f, 10000.f);
			Changed |= ImGui::DragFloat(Label("Radius", "\xd0\xa0\xd0\xb0\xd0\xb4\xd0\xb8\xd1\x83\xd1\x81"), &Sphere.R, .025f, .01f, 5000.f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
			Finished |= ImGui::IsItemDeactivatedAfterEdit();
		}
		else if (Part.type == CShapeData::cfBox)
		{
			Fmatrix& Box = Part.data.box;
			Changed |= Vector(Offset, Box.c, -10000.f, 10000.f);
			Fvector Size = {Box.i.magnitude(), Box.j.magnitude(), Box.k.magnitude()};
			if (Size.x > EPS_S && Size.y > EPS_S && Size.z > EPS_S)
			{
				Fmatrix Rotation = Box;
				Rotation.i.normalize();
				Rotation.j.normalize();
				Rotation.k.normalize();
				Fvector Angles;
				Rotation.getXYZ(Angles);
				Angles.mul(180.f / PI);
				const bool Resize = Vector(Label("Size XYZ, m", "\xd0\xa0\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x80 XYZ, \xd0\xbc"), Size, .01f, 10000.f);
				const bool Turn = Vector(Label("Rotation XYZ, degrees", "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xbe\xd1\x80\xd0\xbe\xd1\x82 XYZ, \xd0\xb3\xd1\x80\xd0\xb0\xd0\xb4\xd1\x83\xd1\x81\xd1\x8b"), Angles, -360.f, 360.f);
				if (Resize || Turn)
				{
					if (Turn)
					{
						Angles.mul(PI / 180.f);
						Rotation.setXYZ(Angles);
					}
					Box.i.mul(Rotation.i, Size.x);
					Box.j.mul(Rotation.j, Size.y);
					Box.k.mul(Rotation.k, Size.z);
					Changed = true;
				}
			}
		}
		if (Changed)
		{
			Shape.ComputeBounds();
			Scene->Modified();
			UI->RedrawScene();
		}
		if (Finished)
		{
			Commit();
		}
	}

	static bool Waypoint(const char* Caption, xr_string& Selected)
	{
		bool Changed = false;
		if (ImGui::BeginCombo(Caption, Selected.size() ? Selected.c_str() : "..."))
		{
			for (auto* Object : Scene->ListObj(OBJCLASS_WAY))
			{
				const char* Name = Object->GetName();
				if (Name && *Name && !Object->IsDeleted() && static_cast<CWayObject*>(Object)->SdkPointCount() && !strpbrk(Name, "\r\n;[]=,") && ImGui::Selectable(Name))
				{
					Selected = Name;
					Changed = true;
				}
			}
			ImGui::EndCombo();
		}
		return Changed;
	}

	static void Destination(CSpawnPoint& Spawn, CSE_Abstract& Entity)
	{
		if (auto* Route = smart_cast<CSE_ALifeLevelChanger*>(&Entity))
		{
			ImGui::TextWrapped("%s  /  %s", Route->m_caLevelToChange.size() ? Route->m_caLevelToChange.c_str() : "...",
				Route->m_caLevelPointToChange.size() ? Route->m_caLevelPointToChange.c_str() : "...");
			ImGui::TextWrapped("%s", Label("Choose the destination level and graph point in Properties.", "\xd0\xa3\xd0\xba\xd0\xb0\xd0\xb6\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbb\xd0\xbe\xd0\xba\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8e \xd0\xb8 \xd0\xb8\xd0\xbc\xd1\x8f \xd0\xb3\xd1\x80\xd0\xb0\xd1\x84-\xd1\x82\xd0\xbe\xd1\x87\xd0\xba\xd0\xb8 \xd0\xbd\xd0\xb0\xd0\xb7\xd0\xbd\xd0\xb0\xd1\x87\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f \xd0\xb2 \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0\xd1\x85."));
			if (ImGui::Checkbox(Label("Silent transition", "\xd0\x91\xd0\xb5\xd0\xb7 \xd0\xbf\xd0\xbe\xd0\xb4\xd1\x82\xd0\xb2\xd0\xb5\xd1\x80\xd0\xb6\xd0\xb4\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x8f"), &Route->m_bSilentMode))
			{
				Commit();
			}
		}
		if (!Spawn.RefCompare("space_restrictor"))
		{
			return;
		}
		if (Entity.m_ini_string.size() && strstr(Entity.m_ini_string.c_str(), "; studio-local-teleport\r\n[logic]") != Entity.m_ini_string.c_str())
		{
			ImGui::TextWrapped("%s", Label("Existing custom logic. Edit it in Properties.", "\xd0\xa3 \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb9 \xd0\xb7\xd0\xbe\xd0\xbd\xd1\x8b \xd1\x83\xd0\xb6\xd0\xb5 \xd0\xb5\xd1\x81\xd1\x82\xd1\x8c \xd0\xbb\xd0\xbe\xd0\xb3\xd0\xb8\xd0\xba\xd0\xb0. \xd0\x98\xd1\x81\xd0\xbf\xd0\xbe\xd0\xbb\xd1\x8c\xd0\xb7\xd1\x83\xd0\xb9\xd1\x82\xd0\xb5 \xd1\x81\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0."));
			return;
		}
		static xr_string Point, Look;
		static int Delay = 0;
		static xr_string Last;
		const xr_string Key = xr_string(Spawn.GetName()) + "\n" + (Entity.m_ini_string.size() ? Entity.m_ini_string.c_str() : "");
		if (Key != Last)
		{
			Last = Key;
			Point.clear();
			Look.clear();
			Delay = 0;
			if (Entity.m_ini_string.size())
			{
				const xr_string Data = Entity.m_ini_string.c_str();
				const auto ReadLine = [&](const char* Field) -> xr_string
				{
					const auto Start = Data.find(Field);
					if (Start == xr_string::npos)
					{
						return {};
					}
					const auto Value = Start + xr_strlen(Field);
					return Data.substr(Value, Data.find_first_of("\r\n", Value) - Value);
				};
				Point = ReadLine("point1 = ");
				Look = ReadLine("look1 = ");
				Delay = atoi(ReadLine("timeout = ").c_str());
				clamp(Delay, 0, 60000);
			}
		}
		ImGui::TextWrapped("%s", Label("Teleport between two patrol paths on this map.", "\xd0\xa2\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82 \xd0\xbd\xd0\xb0 \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb9 \xd0\xba\xd0\xb0\xd1\x80\xd1\x82\xd0\xb5. \xd0\x92\xd1\x8b\xd0\xb1\xd0\xb5\xd1\x80\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbf\xd1\x83\xd1\x82\xd0\xb8 \xd0\xbf\xd1\x80\xd0\xb8\xd0\xb1\xd1\x8b\xd1\x82\xd0\xb8\xd1\x8f \xd0\xb8 \xd0\xb2\xd0\xb7\xd0\xb3\xd0\xbb\xd1\x8f\xd0\xb4\xd0\xb0."));
		Waypoint(Label("Arrival", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb1\xd1\x8b\xd1\x82\xd0\xb8\xd0\xb5"), Point);
		Waypoint(Label("Look at", "\xd0\x92\xd0\xb7\xd0\xb3\xd0\xbb\xd1\x8f\xd0\xb4"), Look);
		ImGui::DragInt(Label("Delay, ms", "\xd0\x9f\xd0\xb0\xd1\x83\xd0\xb7\xd0\xb0, \xd0\xbc\xd1\x81"), &Delay, 10.f, 0, 60000, "%d", ImGuiSliderFlags_AlwaysClamp);
		const bool Valid = Point.size() && Look.size() && Point != Look && Point.size() + Look.size() < 3500 &&
			!strpbrk(Point.c_str(), "\r\n;[]=,") && !strpbrk(Look.c_str(), "\r\n;[]=,") &&
			Scene->FindObjectByName(Point.c_str(), OBJCLASS_WAY) && Scene->FindObjectByName(Look.c_str(), OBJCLASS_WAY);
		ImGui::BeginDisabled(!Valid || !Spawn.m_AttachedObject);
		if (ImGui::Button(Label("Apply teleport", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb8\xd1\x82\xd1\x8c \xd1\x82\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82")))
		{
			string4096 Logic = {};
			xr_sprintf(Logic, "; studio-local-teleport\r\n[logic]\r\nactive = sr_teleport\r\n[sr_teleport]\r\npoint1 = %s\r\nlook1 = %s\r\nprob1 = 100\r\ntimeout = %d\r\n", Point.c_str(), Look.c_str(), Delay);
			Entity.m_ini_string = Logic;
			xr_delete(Entity.m_ini_file);
			Commit();
		}
		ImGui::EndDisabled();
	}

	static void Draw(const char*& Current, bool& Attach)
	{
		if (!Scene || Scene->locked() || Scene->IsPlayInEditor() || UI->GetEState() != esEditScene ||
			!Scene->GetOTool(OBJCLASS_SPAWNPOINT)->IsEditable() || !Scene->GetOTool(OBJCLASS_SHAPE)->IsEditable())
		{
			return;
		}
		if (!ImGui::CollapsingHeader(Label("Transitions and volumes", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd1\x85\xd0\xbe\xd0\xb4\xd1\x8b \xd0\xb8 \xd0\xb7\xd0\xbe\xd0\xbd\xd1\x8b"), ImGuiTreeNodeFlags_DefaultOpen))
		{
			return;
		}
		auto Place = [&](const char* Section, const char* Text)
		{
			if (pSettings->section_exist(Section) && ImGui::Button(Text, ImVec2(-1.f, 0.f)))
			{
				Current = Section;
				Attach = false;
				ExecCommand(COMMAND_CHANGE_ACTION, etaAdd);
			}
		};
		Place("level_changer", Label("+ Level transition", "+ \xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd1\x85\xd0\xbe\xd0\xb4 \xd0\xbd\xd0\xb0 \xd0\xbb\xd0\xbe\xd0\xba\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8e"));
		Place("graph_point", Label("+ Graph point", "+ \xd0\x93\xd1\x80\xd0\xb0\xd1\x84-\xd1\x82\xd0\xbe\xd1\x87\xd0\xba\xd0\xb0"));
		Place("space_restrictor", Label("+ Local teleport zone", "+ \xd0\x97\xd0\xbe\xd0\xbd\xd0\xb0 \xd1\x82\xd0\xb5\xd0\xbb\xd0\xb5\xd0\xbf\xd0\xbe\xd1\x80\xd1\x82\xd0\xb0"));
		ObjectList Selected;
		if (Scene->GetQueryObjects(Selected, OBJCLASS_SPAWNPOINT, 1, 1, 0) != 1)
		{
			ImGui::TextWrapped("%s", Label("Place in viewport, then select one spawn.", "\xd0\x9f\xd0\xbe\xd1\x81\xd1\x82\xd0\xb0\xd0\xb2\xd1\x8c\xd1\x82\xd0\xb5 \xd0\xb2 3D-\xd0\xb2\xd0\xb8\xd0\xb4\xd0\xb5 \xd0\xb8 \xd0\xb2\xd1\x8b\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8\xd1\x82\xd0\xb5 \xd0\xbe\xd0\xb4\xd0\xb8\xd0\xbd \xd1\x81\xd0\xbf\xd0\xb0\xd0\xb2\xd0\xbd."));
			return;
		}
		auto* Spawn = static_cast<CSpawnPoint*>(Selected.front());
		auto* Entity = Spawn->m_SpawnData.GetEntity();
		if (!Entity || !Entity->shape() || !Spawn->Editable() || Spawn->IsDeleted() || Spawn->GetOwner())
		{
			return;
		}
		auto* Shape = smart_cast<CEditShape*>(Spawn->m_AttachedObject);
		if (Spawn->m_AttachedObject && !Shape)
		{
			return;
		}
		ImGui::PushID(Spawn);
		ImGui::TextUnformatted(Spawn->GetName());
		Destination(*Spawn, *Entity);
		ImGui::BeginDisabled(Shape && Shape->GetShapes().size() >= 255);
		const bool Box = ImGui::Button(Label("+ Box", "+ \xd0\x91\xd0\xbe\xd0\xba\xd1\x81"));
		ImGui::SameLine();
		const bool Sphere = ImGui::Button(Label("+ Sphere", "+ \xd0\xa1\xd1\x84\xd0\xb5\xd1\x80\xd0\xb0"));
		ImGui::EndDisabled();
		if (Box || Sphere)
		{
			AddVolume(*Spawn, Shape, Sphere);
		}
		else if (Shape)
		{
			auto& Parts = Shape->GetShapes();
			for (u32 Index = 0; Index < Parts.size(); ++Index)
			{
				ImGui::PushID(static_cast<int>(Index));
				const bool Expanded = ImGui::TreeNodeEx("##part", Parts.size() == 1 ? ImGuiTreeNodeFlags_DefaultOpen : 0, "%s %u",
					Parts[Index].type == CShapeData::cfSphere ? Label("Sphere", "\xd0\xa1\xd1\x84\xd0\xb5\xd1\x80\xd0\xb0") : Label("Box", "\xd0\x91\xd0\xbe\xd0\xba\xd1\x81"), Index + 1);
				if (Expanded)
				{
					EditVolume(*Shape, Parts[Index]);
					const bool Remove = Parts.size() > 1 && ImGui::Button(Label("Remove volume", "\xd0\xa3\xd0\xb1\xd1\x80\xd0\xb0\xd1\x82\xd1\x8c \xd0\xbe\xd0\xb1\xd1\x8a\xd1\x91\xd0\xbc"));
					ImGui::TreePop();
					if (Remove)
					{
						Parts.erase(Parts.begin() + Index);
						Shape->ComputeBounds();
						Commit();
						ImGui::PopID();
						break;
					}
				}
				ImGui::PopID();
			}
		}
		ImGui::PopID();
	}
}
