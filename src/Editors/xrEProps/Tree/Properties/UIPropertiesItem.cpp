#include "stdafx.h"
#include "../../../Studio/Language.h"
#include "WaveForm.h"
#include "imgui_internal.h"

namespace
{
const char* DisplayProperty(const char* Key)
{
	if (NetAnomaly::English() || !Key)
	{
		return Key;
	}
	struct Caption
	{
		const char* Key;
		const char* Text;
	};
	static constexpr Caption Items[] = {
		{"Object", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82"},
		{"Reference", "\xd0\x9e\xd0\xb1\xd1\x80\xd0\xb0\xd0\xb7\xd0\xb5\xd1\x86"},
		{"Name", "\xd0\x98\xd0\xbc\xd1\x8f"},
		{"Type", "\xd0\xa2\xd0\xb8\xd0\xbf"},
		{"Texture", "\xd0\xa2\xd0\xb5\xd0\xba\xd1\x81\xd1\x82\xd1\x83\xd1\x80\xd0\xb0"},
		{"Shader", "\xd0\xa8\xd0\xb5\xd0\xb9\xd0\xb4\xd0\xb5\xd1\x80"},
		{"Material", "\xd0\x9c\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb"},
		{"Game Material", "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xb2\xd0\xbe\xd0\xb9 \xd0\xbc\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb"},
		{"Surface", "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd1\x85\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"},
		{"Color", "\xd0\xa6\xd0\xb2\xd0\xb5\xd1\x82"},
		{"Position", "\xd0\x9f\xd0\xbe\xd0\xbb\xd0\xbe\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5"},
		{"Rotation", "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xbe\xd1\x80\xd0\xbe\xd1\x82"},
		{"Scale", "\xd0\x9c\xd0\xb0\xd1\x81\xd1\x88\xd1\x82\xd0\xb0\xd0\xb1"},
		{"Size", "\xd0\xa0\xd0\xb0\xd0\xb7\xd0\xbc\xd0\xb5\xd1\x80"},
		{"Speed", "\xd0\xa1\xd0\xba\xd0\xbe\xd1\x80\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"},
		{"Time", "\xd0\x92\xd1\x80\xd0\xb5\xd0\xbc\xd1\x8f"},
		{"Life Time", "\xd0\x92\xd1\x80\xd0\xb5\xd0\xbc\xd1\x8f \xd0\xb6\xd0\xb8\xd0\xb7\xd0\xbd\xd0\xb8"},
		{"Gravity", "\xd0\x93\xd1\x80\xd0\xb0\xd0\xb2\xd0\xb8\xd1\x82\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f"},
		{"Velocity", "\xd0\xa1\xd0\xba\xd0\xbe\xd1\x80\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"},
		{"Motion", "\xd0\x94\xd0\xb2\xd0\xb8\xd0\xb6\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5"},
		{"Bone", "\xd0\x9a\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c"},
		{"Flags", "\xd0\xa4\xd0\xbb\xd0\xb0\xd0\xb3\xd0\xb8"},
		{"General", "\xd0\x9e\xd1\x81\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xbd\xd0\xbe\xd0\xb5"},
		{"Parameters", "\xd0\x9f\xd0\xb0\xd1\x80\xd0\xb0\xd0\xbc\xd0\xb5\xd1\x82\xd1\x80\xd1\x8b"},
		{"Properties", "\xd0\xa1\xd0\xb2\xd0\xbe\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb0"},
		{"Transform", "\xd0\x9f\xd1\x80\xd0\xb5\xd0\xbe\xd0\xb1\xd1\x80\xd0\xb0\xd0\xb7\xd0\xbe\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xb5"},
		{"Enabled", "\xd0\x92\xd0\xba\xd0\xbb\xd1\x8e\xd1\x87\xd0\xb5\xd0\xbd\xd0\xbe"},
		{"Animation", "\xd0\x90\xd0\xbd\xd0\xb8\xd0\xbc\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f"},
		{"Preview", "\xd0\x9f\xd1\x80\xd0\xbe\xd1\x81\xd0\xbc\xd0\xbe\xd1\x82\xd1\x80"},
		{"Actions", "\xd0\x94\xd0\xb5\xd0\xb9\xd1\x81\xd1\x82\xd0\xb2\xd0\xb8\xd1\x8f"},
		{"Direction", "\xd0\x9d\xd0\xb0\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xb8\xd0\xb5"},
		{"Radius", "\xd0\xa0\xd0\xb0\xd0\xb4\xd0\xb8\xd1\x83\xd1\x81"},
		{"Description", "\xd0\x9e\xd0\xbf\xd0\xb8\xd1\x81\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xb5"},
	};
	for (const auto& Item : Items)
	{
		if (xr_strcmp(Key, Item.Key) == 0)
		{
			return Item.Text;
		}
	}
	return Key;
}
}

UIPropertiesItem::UIPropertiesItem(shared_str Name, UIPropertiesForm* propertiesFrom):
	UITreeItem(Name),
	PropertiesFrom(propertiesFrom)
{
	PItem = nullptr;
}

UIPropertiesItem::~UIPropertiesItem()
{
}

void UIPropertiesItem::Draw()
{
	const float   TableRowHeight	= XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::TableRowHeight);
	const ImColor RowColor0			= ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
	const ImColor RowColor1			= ImGui::GetStyleColorVec4(ImGuiCol_Header);
	const ImColor RowColor2			= ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
	const ImVec2  CellPadding		= ImVec2(XRay::ImGui::GetEditorSize(XRay::ImGui::ButtonTextPaddingY), XRay::ImGui::GetEditorSize(XRay::ImGui::TableTextPaddingY));

	ImGui::TableNextRow(ImGuiTableRowFlags_None, TableRowHeight + 1.f);	// Important inner border size compensation
	ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGui::GetStyle().Colors[ImGuiCol_ChildBg]));
	ImGui::TableNextColumn();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1.0f);												// Important move away from horizontal inner border

	if (PItem&&PItem->m_Flags.test(PropItem::flShowCB))
	{
			const char* CheckName = make_string<const char*>("##value_%s", PItem->Key());
			if (ImGui::CheckboxFlags(CheckName, &PItem->m_Flags.flags, PropItem::flCBChecked))
			{
				PItem->OnChange();
				PropertiesFrom->Modified();
			}
			ImGui::SameLine(0, 2);
	}

	// ---------------------- //
	// Table Collapse buttons //
	// ---------------------- //
	if (!Items.empty())
	{
		ImVec2 node_cursor = ImGui::GetCursorScreenPos();

		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, RowColor1);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, CellPadding);
		ImGui::PushStyleColor(ImGuiCol_Header, RowColor1.Value);

		ImGui::SetNextItemOpen(IsOpen, ImGuiCond_Always);
		bool open = XRay::ImGui::CollapsingHeader(DisplayProperty(*Name), ImGuiTreeNodeFlags_None);
		IsOpen = open;

		ImGui::PopStyleColor();
		ImGui::PopStyleVar();

		if (open)
		{
			for (UITreeItem* Item : Items)
			{
				static_cast<UIPropertiesItem*>(Item)->Draw();
			}
			ImGui::TreePop();
		}
	}
	else
	{
		if (IsTexture)
		{
			MultiChooseValue* Prop = (MultiChooseValue*)PItem->GetFrontValue();

			if (Prop != nullptr && !Prop->Values.empty())
			{
				shared_str TexName = Prop->Values[0]->value ? Prop->Values[0]->GetValue() : "";
				if (TexName.size() > 0)
				{
					float TexSize = (TableRowHeight + 1.f) * 4.f;
					//ImVec2 Rect = ImGui::GetCurrentTable().;
					float CellWhdth = ImGui::GetContentRegionMax().x;

					ImTextureID Image = GUIManager->LoadTexture(*TexName);
					//ImGui::SetCursorPosX(ImGui::GetCursorPosX());
					ImGui::SetCursorPosX((CellWhdth - TexSize) / 2.f);
					ImGui::Image(Image, { TexSize, TexSize });

					if (Prop->DropCallback != nullptr && GUIManager->DnDType == EDragDropType::File)
					{
						if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
						{
							ImDrawList* DrawList = ImGui::GetWindowDrawList();
							ImVec2 RectMin = ImGui::GetItemRectMin();
							ImVec2 RectMax = ImGui::GetItemRectMax();

							DrawList->AddRect(RectMin, RectMax, IM_COL32(100, 150, 255, 180), 4.0f, 0, 2.0f);
							DrawList->AddRectFilled(RectMin, RectMax, IM_COL32(100, 150, 255, 30), 4.0f);
						}

						if (ImGui::BeginDragDropTarget())
						{
							struct DragDropData
							{
								xr_string FileName;
							};

							if (auto ImData = ImGui::AcceptDragDropPayload("OTHR"))
							{
								DragDropData Data = *(DragDropData*)ImData->Data;
								Prop->DropCallback(Data.FileName.c_str());
								ImGui::EndDragDropTarget();
							}
						}
					}
				}
			}
		}
		else
		{
			const bool Odd = (ImGui::TableGetRowIndex() & 1) != 0;
			ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, Odd ? ImGui::GetColorU32(RowColor0.Value) : ImGui::GetColorU32(ImGuiCol_ChildBg));
			//ImGui::SetCursorPos(ImGui::GetCursorPos() + CellPadding);
			//ImGui::TextUnformatted(*Name);
			const char* Caption = DisplayProperty(*Name);
			const bool Clipped = Caption && ImGui::CalcTextSize(Caption).x + 8.f > ImGui::GetContentRegionAvail().x;
			XRay::ImGui::TextFramed(Caption, { -1, -1 }, { 0.f, 0.5f }, false);
			if (Clipped && ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("%s", Caption);
			}
		}

		ImGui::TableNextColumn();
		ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(RowColor2.Value));
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1.0f); // Important move away from horizontal inner border
		DrawItem();
	}
}

void UIPropertiesItem::DrawRoot()
{
	VERIFY(PItem == nullptr);

	for (UITreeItem* Item : Items)
	{
		static_cast<UIPropertiesItem*>(Item)->Draw();
	}
}

void UIPropertiesItem::DrawItem()
{
    const float   TableRowHeight	= XRay::ImGui::GetEditorSize(XRay::ImGui::EEditorSizes::TableRowHeight);
	const ImVec2  CellPadding		= ImVec2(XRay::ImGui::GetEditorSize(XRay::ImGui::ButtonTextPaddingY), XRay::ImGui::GetEditorSize(XRay::ImGui::TableTextPaddingY));
	const ImColor RowColor1			= XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::PanelTint);
	const ImColor RowColor2			= XRay::ImGui::GetEditorColor(XRay::ImGui::EEditorColors::TableTint);
	const ImVec2  ButtonPadding		= ImVec2(XRay::ImGui::GetEditorSize(XRay::ImGui::ButtonPaddingW), XRay::ImGui::GetEditorSize(XRay::ImGui::ButtonPaddingH));

	if (!PItem)
		return;

	EPropType type = PItem->Type();
	switch (type)
	{
		case PROP_WAVE:
		{
			WaveValue* V = dynamic_cast<WaveValue*>(PItem->GetFrontValue());
			WaveForm edit_val = V->GetValue();
			PItem->BeforeEdit<WaveValue, WaveForm>(edit_val);

			if (CWaveForm::form == nullptr)
			{
				CWaveForm::form = new CWaveForm;
				GUIManager->Push(CWaveForm::form, false);
			}
			ImGui::PushID(V);
			if (XRay::ImGui::Button("[Wave]"))
			{
				CWaveForm::form->ItemKey = PItem->Key();
				CWaveForm::form->Run(&edit_val);
			}
			ImGui::PopID();

			if (CWaveForm::form->ItemKey == PItem->Key())
			{
				if (WaveForm* WaveInfo = CWaveForm::form->GetResult())
				{
					if (PItem->AfterEdit<WaveValue, WaveForm>(*WaveInfo))
					{
						if (PItem->ApplyValue<WaveValue, WaveForm>(*WaveInfo))
						{
							PropertiesFrom->Modified();
						}
					}
				}
			}
			break;
		}
		case PROP_UNDEF: break;
		
		case PROP_CANVAS:
		{
			if (PItem->m_Flags.test(PropItem::flMixed))
			{
				ImGui::TextDisabled(PItem->GetDrawText().c_str());

			}
			else
			{
				ImGui::PushItemWidth(-1);
				CanvasValue* val = dynamic_cast<CanvasValue*>(PItem->GetFrontValue()); R_ASSERT(val);
				if (!val->OnDrawCanvasEvent.empty())
				{
					val->OnDrawCanvasEvent(val);
				}
			}
		}
		break;
		case PROP_BUTTON:
		{
			if (PItem->m_Flags.test(PropItem::flMixed))
			{
				ImGui::TextDisabled(PItem->GetDrawText().c_str());
			}
			else
			{
				ImGui::PushID(Name.c_str());
				bool bRes = false;
				bool bSafe = false;
				ButtonValue* V = dynamic_cast<ButtonValue*>(PItem->GetFrontValue()); R_ASSERT(V);
				if (!V->value.empty())
				{
					const float Available = std::max(1.f, ImGui::GetContentRegionAvail().x);
					constexpr float Gap = 2.f;
					float Minimum = 1.f;
					for (const auto& Caption : V->value)
					{
						Minimum = std::max(Minimum, ImGui::CalcTextSize(Caption.c_str(), nullptr, true).x + 2.f * ImGui::GetStyle().FramePadding.x);
					}
					const int Count = static_cast<int>(V->value.size());
					const int Columns = std::max(1, std::min(Count, static_cast<int>((Available + Gap) / (Minimum + Gap))));
					V->btn_num = Count;
					for (int Index = 0; Index < Count; ++Index)
					{
						const int Column = Index % Columns;
						const int RowCount = std::min(Columns, Count - Index + Column);
						const float Width = (Available - Gap * (RowCount - 1)) / RowCount;
						if (Column)
						{
							ImGui::SameLine(0.f, Gap);
						}
						const char* Caption = V->value[Index].c_str();
						if (XRay::ImGui::Button(Caption, ImVec2(Width, TableRowHeight)))
						{
							V->btn_num = Index;
							bRes |= V->OnBtnClick(bSafe);
							break;
						}
						if (Width < Minimum && ImGui::IsItemHovered())
						{
							ImGui::SetTooltip("%s", Caption);
						}
					}
				}
				else
				{
					ImGui::Text("");
				}
				ImGui::PopID();
			}

			break;
		}
		case PROP_CAPTION:
		{
			ImGui::SetCursorPos(ImGui::GetCursorPos() + CellPadding);
			ImGui::TextDisabled(PItem->GetDrawText().c_str());
			break;
		}

		case PROP_CHOOSE_TEXTURE:
		{
			MultiChooseValue* Prop = (MultiChooseValue*)PItem->GetFrontValue();

			ImVec2 originalCellPadding = ImGui::GetStyle().CellPadding;
			ImVec2 originalFramePadding = ImGui::GetStyle().FramePadding;
			ImVec2 originalItemSpacing = ImGui::GetStyle().ItemSpacing;

			// Óáèðàåì âåðòèêàëüíûå îòñòóïû
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(originalCellPadding.x, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(originalFramePadding.x, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(originalItemSpacing.x, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

			ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(RowColor1.Value));
			ImGui::PushStyleColor(ImGuiCol_Button, RowColor2.Value);

			if (ImGui::BeginTable("##multi_choose_table", 2, ImGuiTableFlags_BordersInner))
			{
				// If you are implementing UI localization, forgive us this hardcoded width :'-)
				ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthFixed);
				ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

				for (ChooseValue* ChooseItem : Prop->Values)
				{
					xr_string text = ChooseItem->Owner()->Key();
					xr_string TextValue = ChooseItem->Owner()->GetDrawText();

					if (TextValue.empty())
					{
						text = NONE_CAPTION;
						TextValue = NONE_CAPTION;
					}
					else
					{
						xr_path ExtractName = text;
						text = ExtractName.xfilename();
					}

					ImGui::PushID(ChooseItem);
					ImGui::TableNextRow(ImGuiTableRowFlags_None, TableRowHeight + 1.f);	// Important inner border size compensation

					ImGui::TableSetColumnIndex(0);

					XRay::ImGui::TextFramed(text.c_str(), { 0, -1 }, { 0.f, 0.5f }, false);

					ImGui::TableSetColumnIndex(1);
					ImGui::NextColumn();
					ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1.0f);												// Important move away from horizontal inner border
					if (ImGui::Button(TextValue.c_str(), ImVec2(-1, TableRowHeight)))
					{
						ChooseValue* V = dynamic_cast<ChooseValue*>(ChooseItem->Owner()->GetFrontValue());
						VERIFY(V);

						shared_str edit_val = V->GetValue();
						if (!edit_val.size())
						{
							edit_val = V->m_StartPath;
						}

						ChooseItem->Owner()->BeforeEdit<ChooseValue, shared_str>(edit_val);

						ChooseItemVec Items;
						if (!V->OnChooseFillEvent.empty())
						{
							V->m_Items = &Items;
							V->OnChooseFillEvent(V);
						}

						UIChooseForm::SelectItem(V->m_ChooseID, V->subitem, edit_val.c_str(), 0, V->m_FillParam, 0, !Items.empty() ? &Items : 0, V->m_ChooseFlags);
						PropertiesFrom->m_EditChooseValue = ChooseItem->Owner();
					}
					ImGui::PopID();
				}

				ImGui::EndTable();
			}
			ImGui::PopStyleColor();
			ImGui::PopStyleVar(4);
			break;
		}
		default:
		{
			ImGui::PushID(Name.c_str());
			if (PropertiesFrom->IsReadOnly())
			{
				if (type == PROP_BOOLEAN)
				{
					FlagValueCustom* V = dynamic_cast<FlagValueCustom*>(PItem->GetFrontValue()); VERIFY(V);
					ImGui::TextDisabled(V->GetValueEx() ? "true" : "false");
				}
				else
				{
					ImGui::TextDisabled(PItem->GetDrawText().c_str());
				}
			}
			else if (PItem->m_Flags.test(PropItem::flMixed) && !PItem->m_Flags.test(PropItem::flIgnoreMixed))
			{
				if (XRay::ImGui::Button("(Mixed)", ImVec2(-1, 0)))
				{
					RemoveMixed();
				}
			}
			else
			{
				ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ButtonPadding.y, CellPadding.y));
				if (PItem->m_Flags.test(PropItem::flDisabled))
				{
					//if (type == PROP_FLAG)
					//{
					//	FlagValueCustom* V = dynamic_cast<FlagValueCustom*>(PItem->GetFrontValue()); VERIFY(V);
					//	ImGui::TextDisabled(V->GetValueEx() ? "true" : "false");
					//}
					//else
					//{
						ImGui::BeginDisabled();
						DrawProp();
						ImGui::EndDisabled();
					//}
				}
				else
				{
					ImGui::PushItemWidth(-1);
					DrawProp();
				}
				ImGui::PopStyleVar();
			}
			ImGui::PopID();
			break;
		}
	}
}

UITreeItem* UIPropertiesItem::CreateItem(shared_str Name)
{
	return new UIPropertiesItem(Name,PropertiesFrom);
}