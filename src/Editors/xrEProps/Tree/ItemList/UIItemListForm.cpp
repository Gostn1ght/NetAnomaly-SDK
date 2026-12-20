#include "stdafx.h"
#include "imgui_internal.h"
#include "../../../Studio/Language.h"

UIItemListForm::UIItemListForm()
{
	m_Flags.zero();
	m_UseMenuEdit = false;
}

UIItemListForm::~UIItemListForm()
{
	ClearList();
}

void UIItemListForm::Draw()
{
	m_UseMenuEdit = false;

	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 3));
	DrawMenuEdit();
	// Prefix is display-only. Keep the original keys for selection, drag and drop and file I/O.
	if (ImGui::GetCurrentWindow()->ID == ImHashStr("###NA.Actor.Outliner"))
	{
		for (auto& Entry : m_GeneralNode.Nodes)
		{
			if (Entry.Name == "Bones")
			{
				Entry.Prefix = NetAnomaly::Label("Bones###", "\xd0\x9a\xd0\xbe\xd1\x81\xd1\x82\xd0\xb8###");
			}
			if (Entry.Name == "Object")
			{
				Entry.Prefix = NetAnomaly::Label("Object###", "\xd0\x9e\xd0\xb1\xd1\x8a\xd0\xb5\xd0\xba\xd1\x82###");
			}
			if (Entry.Name == "Surfaces")
			{
				Entry.Prefix = NetAnomaly::Label("Surfaces###", "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x80\xd1\x85\xd0\xbd\xd0\xbe\xd1\x81\xd1\x82\xd0\xb8###");
			}
			if (Entry.Name == "Motions")
			{
				Entry.Prefix = NetAnomaly::Label("Motions###", "\xd0\x90\xd0\xbd\xd0\xb8\xd0\xbc\xd0\xb0\xd1\x86\xd0\xb8\xd0\xb8###");
			}
		}
	}
	DrawNode(&m_GeneralNode);
	ImGui::PopStyleVar(2);
	if (!m_UseMenuEdit)
	{
		m_edit_node = nullptr;
	}
}

void UIItemListForm::ClearList()
{
	m_GeneralNode = Node();

	ClearSelectedItems();
	for (ListItem* item : m_Items)
	{
		xr_delete(item);
	}
	m_Items.clear();
}

void UIItemListForm::RemoveSelectItem()
{
	if (!m_SelectedItems.size() || m_Flags.test(fMultiSelect))
		return;
	for (auto b = m_Items.begin(), e = m_Items.end(); b != e; b++)
	{
		if (*b == m_SelectedItems.back())
		{
			m_Items.erase(b);
			break;
		}
	}
	m_GeneralNode = Node();
	for (ListItem* item : m_Items)
	{
		Node* N = AppendObject(&m_GeneralNode, item->Key());
		VERIFY(N);
		N->Object = item;
	}
}

void UIItemListForm::ClearSelected()
{
	ClearSelectedItems();
	if (!OnItemFocusedEvent.empty())
		OnItemFocusedEvent(0);
	if (m_Flags.test(fMultiSelect))
	{
		if (!OnItemsFocusedEvent.empty())
			OnItemsFocusedEvent(m_SelectedItems);
	}
}

void UIItemListForm::SelectItem(const char* name, bool ClearOld)
{
	if (name == nullptr)
		return;

	Node* N = SelectObject(&m_GeneralNode, name);

	R_ASSERT3(N, "Item not found", name);
	if(!N) {
		return;
	}

	if (ClearOld)
	{
		ClearSelectedItems();
	}

	if (m_Flags.test(fMultiSelect))
	{
		N->Object->selected = true;
		if (N)
			m_SelectedItems.push_back(N->Object);
		if (!OnItemFocusedEvent.empty())
			OnItemFocusedEvent(N->Object);
		if (!OnItemsFocusedEvent.empty())
			OnItemsFocusedEvent(m_SelectedItems);
	}
	else
	{
		if (N)
			m_SelectedItems.push_back(N->Object);
		if (!OnItemFocusedEvent.empty())
			OnItemFocusedEvent(N->Object);
	}
}

bool UIItemListForm::GetSelected(RStringVec& items) const
{
	for (ListItem* prop : m_SelectedItems)
	{
		items.push_back(prop->key);
	}
	return true;
}
int UIItemListForm::GetSelected(const char* pref, ListItemsVec& items, bool bOnlyObject)
{
	for (ListItem* prop : m_SelectedItems)
	{
		if (prop && (!bOnlyObject || (bOnlyObject && prop->m_Object)))
		{
			xr_string key = *prop->key;
			if (pref)
			{
				if (0 == key.find(pref))
					items.push_back(prop);
			}
			else
				items.push_back(prop);
		}
	}
	return items.size();
}
void UIItemListForm::AssignItems(ListItemsVec& items, const char* name_selection, bool clear_Folder, bool save_selected)
{
	RStringVec selection_items;

	if (save_selected)
		GetSelected(selection_items);

	ClearList();

	m_Items = items;

	if (!clear_Folder)
	{
		ClearObject(&m_GeneralNode);
	}
	else
	{
		m_GeneralNode = Node();
	}

	for (ListItem* item : m_Items)
	{
		item->Parent = this;
		Node* N = AppendObject(&m_GeneralNode, item->Key());
		VERIFY(N);

		if (N)
		{
			N->Object = item;
			N->Prefix = item->Prefix();
		}
	}
	if (name_selection)
	{
		Node* N = SelectObject(&m_GeneralNode, name_selection);
		ClearSelectedItems();
		if (m_Flags.test(fMultiSelect))
		{
			N->Object->selected = true;
		}
		if (N)
			m_SelectedItems.push_back(N->Object);
	}
	if (save_selected)
	{
		for (shared_str& name : selection_items)
		{
			Node* N = Find(&m_GeneralNode, name.c_str());
			if (N)
			{
				if (m_Flags.test(fMultiSelect))
				{
					N->Object->selected = true;
				}
				m_SelectedItems.push_back(N->Object);
			}
		}
	}
}

void UIItemListForm::DrawMenuEdit()
{
	if (ImGui::BeginPopupContextItem("MenuEdit"))
	{
		ImGui::PopStyleVar(2);
		m_UseMenuEdit = true;

		Node* N = m_edit_node == 0 ? &m_GeneralNode : m_edit_node;
		
		if (VerifyItemCreateFunc(N))
		{
			if (ImGui::MenuItem(NetAnomaly::Label("Create", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c")))
			{
				for (int i = 0; i < 256; i++)
				{
					string4096 name;
					if (i == 0)
						xr_strcpy(name, "new");
					else
						xr_sprintf(name, "new_%d", i);

					string_path path;
					path[0] = 0;
					if (N->Path.c_str() && N->Path.c_str()[0])
					{
						xr_strcpy(path, N->Path.c_str());
					}
					if (N->IsFolder() && N->Name.c_str() && N->Name.c_str()[0])
					{
						if (path[0])
							xr_strcat(path, "\\");
						xr_strcat(path, N->Name.c_str());
					}
					if (path[0])
						xr_strcat(path, "\\");
					xr_strcat(path, name);
					if (!Find(&m_GeneralNode, path))
					{
						OnItemCreateEvent(path);
						ImGui::CloseCurrentPopup();
						m_edit_node = nullptr;
						break;
					}
				}
			}
			if (ImGui::IsItemHovered())
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		}
		if (VerifyItemCloneFunc(N))
		{
			if (ImGui::MenuItem(NetAnomaly::Label("Clone", "\xd0\x9a\xd0\xbe\xd0\xbf\xd0\xb8\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c")))
			{
				string_path parent_path;
				parent_path[0] = 0;
				Node* N = m_edit_node == 0 ? &m_GeneralNode : m_edit_node;
				GetFullPath(N, parent_path);
				for (int i = 0; i < 256; i++)
				{
					string4096 name;
					if (i == 0)
						xr_sprintf(name, "%s_clone", m_edit_node->Name.c_str());
					else
						xr_sprintf(name, "%s_clone_%d", m_edit_node->Name.c_str(), i);

					Node* N = m_edit_node == 0 ? &m_GeneralNode : m_edit_node;
					string_path path;
					path[0] = 0;
					if (N->Path.c_str() && N->Path.c_str()[0])
					{
						xr_strcpy(path, N->Path.c_str());
					}
					if (IsNodeTrueFolder(*m_edit_node))
					{
						if (path[0])
							xr_strcat(path, "\\");
						xr_strcat(path, m_edit_node->Name.c_str());
					}
					if (path[0])
						xr_strcat(path, "\\");
					xr_strcat(path, name);
					if (!Find(&m_GeneralNode, path))
					{
						OnItemCloneEvent(parent_path, path);
						ImGui::CloseCurrentPopup();
						m_edit_node = nullptr;
						break;
					}
				}
			}
			if (ImGui::IsItemHovered())
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (!OnItemCreateEvent.empty() || !OnItemCloneEvent.empty())
			{
				ImGui::Separator();
			}
		}

		if (VerifyFolderCreateFunc(N))
		{
			if (ImGui::MenuItem(NetAnomaly::Label("Create Folder", "\xd0\xa1\xd0\xbe\xd0\xb7\xd0\xb4\xd0\xb0\xd1\x82\xd1\x8c \xd0\xbf\xd0\xb0\xd0\xbf\xd0\xba\xd1\x83")))
			{
				for (int i = 0; i < 256; i++)
				{
					string4096 full_path, name;
					if (i == 0)
						xr_strcpy(name, "new_Folder");
					else
						xr_sprintf(name, "new_Folder_%d", i);

					if (N->Path.c_str() && N->Path.c_str()[0])
						xr_strcpy(full_path, N->Path.c_str());
					else
						full_path[0] = 0;
					if (N->IsFolder() && N->Name.c_str() && N->Name.c_str()[0])
					{
						if (full_path[0])
							xr_strcat(full_path, "\\");
						xr_strcat(full_path, N->Name.c_str());
					}
					if (full_path[0])
						xr_strcat(full_path, "\\");
					xr_strcat(full_path, name);

					if (!FindFolder(&m_GeneralNode, full_path) && AppendFolder(&m_GeneralNode, full_path))
					{
						ImGui::CloseCurrentPopup();
						m_edit_node = nullptr;
						break;
					}
				}
			}
		}
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		if (m_edit_node && m_edit_node != &m_GeneralNode)
		{
			ImGui::Separator();
			if (VerifyItemRenameFunc(N))
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Rename", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd0\xb8\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x82\xd1\x8c")))
				{
					ImGui::InputText(NetAnomaly::Label("New Name", "\xd0\x9d\xd0\xbe\xd0\xb2\xd0\xbe\xd0\xb5 \xd0\xb8\xd0\xbc\xd1\x8f"), m_edit_name, sizeof(m_edit_name));
					if (ImGui::Button(NetAnomaly::Label("Ok", "\xd0\x9e\xd0\x9a")))
					{
						string4096 full_path;
						if (m_edit_node->Path.c_str() && m_edit_node->Path.c_str()[0])
							xr_strcpy(full_path, m_edit_node->Path.c_str());
						else
							full_path[0] = 0;

						if (full_path[0])
							xr_strcat(full_path, "\\");
						xr_strcat(full_path, m_edit_name);
						if (Move(&m_GeneralNode, m_edit_node, full_path))
						{
							ImGui::CloseCurrentPopup();
							m_edit_node = nullptr;
						}
					}
					if (ImGui::IsItemHovered())
						ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::SameLine();
					if (ImGui::Button(NetAnomaly::Label("Cancel", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb0")))
					{
						ImGui::CloseCurrentPopup();
					}
					if (ImGui::IsItemHovered())
						ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					ImGui::EndMenu();
				}
			}
			if (ImGui::IsItemHovered())
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (VerifyItemMoveFunc(N))
			{
				if (ImGui::BeginMenu(NetAnomaly::Label("Move", "\xd0\x9f\xd0\xb5\xd1\x80\xd0\xb5\xd0\xbc\xd0\xb5\xd1\x81\xd1\x82\xd0\xb8\xd1\x82\xd1\x8c")))
				{
					auto Action = ItemMoveActionSlots.find(GetItemMoveActionSlot.empty() ? ENodeMoveActionSlot::Default : GetItemMoveActionSlot(N));
					R_ASSERT(Action != ItemMoveActionSlots.end());
					if (Action->second(N))
					{
						m_edit_node = nullptr;
					}
					ImGui::EndMenu();
				}
			}
			if (ImGui::IsItemHovered())
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::MenuItem(NetAnomaly::Label("Delete", "\xd0\xa3\xd0\xb4\xd0\xb0\xd0\xbb\xd0\xb8\xd1\x82\xd1\x8c")))
			{
				Remove(&m_GeneralNode, m_edit_node, true, false);
				ImGui::CloseCurrentPopup();
				m_edit_node = nullptr;
			}
			if (ImGui::IsItemHovered())
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		}

		ImGui::EndPopup();
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 3));
	}
}

bool UIItemListForm::ItemMoveActionDefault(Node* Node)
{
	bool IsProcessed = false;
	ImGui::InputText(NetAnomaly::Label("New Path", "\xd0\x9d\xd0\xbe\xd0\xb2\xd1\x8b\xd0\xb9 \xd0\xbf\xd1\x83\xd1\x82\xd1\x8c"), m_edit_path, sizeof(m_edit_path));
	if (ImGui::Button(NetAnomaly::Label("Ok", "\xd0\x9e\xd0\x9a")))
	{
		string4096 full_path;
		xr_strcpy(full_path, m_edit_path);
		if (m_edit_path[0])
		{
			xr_strcat(full_path, "\\");
		}
		xr_strcat(full_path, m_edit_node->Name.c_str());
		if (Move(&m_GeneralNode, m_edit_node, full_path))
		{
			ImGui::CloseCurrentPopup();
			IsProcessed = true;
		}
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
	}
	ImGui::SameLine();
	if (ImGui::Button(NetAnomaly::Label("Cancel", "\xd0\x9e\xd1\x82\xd0\xbc\xd0\xb5\xd0\xbd\xd0\xb0")))
	{
		ImGui::CloseCurrentPopup();
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
	}
	return IsProcessed;
}

void UIItemListForm::DrawAfterFolderNode(bool is_open, Node* Node)
{
	if (m_Flags.is(fMenuEdit))
	{
		if (ImGui::OpenPopupOnItemClick2("MenuEdit", 1))
		{
			m_UseMenuEdit = true;
			m_edit_node = Node;
			xr_strcpy(m_edit_path, Node->Path.c_str());
			xr_strcpy(m_edit_name, Node->Name.c_str());
		}
	}
	if (is_open && m_Flags.is(fMenuEdit))
	{
		DrawMenuEdit();
	}
}

void UIItemListForm::DrawItem(Node* Node)
{
	if (!Node->Object->Visible())
		return;
	ImGuiTreeNodeFlags Flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	if (m_Flags.test(fMultiSelect))
	{
		if (Node->Object && Node->Object->selected)
			Flags |= ImGuiTreeNodeFlags_Bullet;
		if (m_SelectedItems.size() && m_SelectedItems.back() == Node->Object)
			Flags |= ImGuiTreeNodeFlags_Selected;
	}
	else
	{
		if (m_SelectedItems.size() && m_SelectedItems.back() == Node->Object)
			Flags |= ImGuiTreeNodeFlags_Selected;
	}
	if (m_edit_node == Node)
		Flags |= ImGuiTreeNodeFlags_Selected;
	xr_string builder = Node->Prefix.c_str();
	builder.append(Node->Name.c_str());
	ImGui::TreeNodeEx(builder.c_str(), Flags);

	if (m_Flags.is(fMenuEdit))
	{
		if (ImGui::OpenPopupOnItemClick2("MenuEdit", 1))
		{
			m_UseMenuEdit = true;
			m_edit_node = Node;
			xr_strcpy(m_edit_path, Node->Path.c_str());
			xr_strcpy(m_edit_name, Node->Name.c_str());
		}
	}

	if (ImGui::IsItemClicked())
	{
		if (m_Flags.test(fMultiSelect))
		{
			if (!ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyShift)
			{
				ClearSelectedItems();
			}
			if (Node->Object->selected)
			{
				Node->Object->selected = false;
				auto p = std::find_if(m_SelectedItems.begin(), m_SelectedItems.end(), [&Node](ListItem* a)
					{
						return a == Node->Object;
					});
				VERIFY(p != m_SelectedItems.end());
				m_SelectedItems.erase(p);

				if (!OnItemUnfocusedEvent.empty())
					OnItemUnfocusedEvent(Node->Object);
			}
			else
			{
				if (ImGui::GetIO().KeyShift && !m_SelectedItems.empty())
				{
					ListItem* LastItem = m_SelectedItems.back();
					auto Begin = std::find(m_Items.begin(), m_Items.end(), LastItem);
					auto End = std::find(m_Items.begin(), m_Items.end(), Node->Object);

					ptrdiff_t Dis = std::distance(Begin, End);
					if (Dis < 0)
					{
						std::swap(Begin, End);
					}

					for (auto Iter = Begin; Iter < End; Iter++)
					{
						ListItem* NodeObj = *Iter;
						NodeObj->selected = true;
						m_SelectedItems.push_back(NodeObj);
						if (!OnItemFocusedEvent.empty())
							OnItemFocusedEvent(NodeObj);
						if (!OnItemsFocusedEvent.empty())
							OnItemsFocusedEvent(m_SelectedItems);
					}
				}
				else
				{
					Node->Object->selected = true;
					m_SelectedItems.push_back(Node->Object);
					if (!OnItemFocusedEvent.empty())
						OnItemFocusedEvent(Node->Object);
					if (!OnItemsFocusedEvent.empty())
						OnItemsFocusedEvent(m_SelectedItems);
				}
			}
		}
		else
		{
			ClearSelectedItems();
			m_SelectedItems.push_back(Node->Object);
			if (!OnItemFocusedEvent.empty())
				OnItemFocusedEvent(Node->Object);
		}
	}
}

bool UIItemListForm::IsDrawFolder(Node* node)
{
	if (node->Object)
		return node->Object->Visible();
	bool result = m_Flags.test(fMenuEdit);
	;
	for (Node& N : node->Nodes)
	{
		result = result | IsDrawFolder(&N);
	}
	return result;
}

void UIItemListForm::IsItemClicked(Node* Node)
{
	ClearSelectedItems();
	Node->Object->selected = true;
	m_SelectedItems.push_back(Node->Object);
	if (!OnItemFocusedEvent.empty())
		OnItemFocusedEvent(Node->Object);
	if (m_Flags.test(fMultiSelect))
	{
		if (!OnItemsFocusedEvent.empty())
			OnItemsFocusedEvent(m_SelectedItems);
	}
}

bool UIItemListForm::IsFolderBullet(Node* Node)
{
	return false;
}

bool UIItemListForm::IsFolderSelected(Node* Node)
{
	if (m_Flags.test(fMultiSelect))
	{
		return Node->Object && Node->Object->selected;
	}
	else if (m_SelectedItems.size() && m_SelectedItems.back() == Node->Object)
	{
		return true;
	}
	return Node == m_edit_node;
}

bool UIItemListForm::VerifyItemCloneFunc(UIItemListForm::Node* Node)
{
	if (!VerifyItemClone.empty() && !VerifyItemClone(Node))
	{
		return false;
	}
	return !OnItemCloneEvent.empty() && m_edit_node && !IsNodeTrueFolder(*m_edit_node);
}

bool UIItemListForm::VerifyItemCreateFunc(UIItemListForm::Node* Node)
{
	if (!VerifyItemCreate.empty() && !VerifyItemCreate(Node))
	{
		return false;
	}
	return !OnItemCreateEvent.empty();
}

bool UIItemListForm::VerifyFolderCreateFunc(UIItemListForm::Node* Node)
{
	return VerifyFolderCreate.empty() || VerifyFolderCreate(Node);
}

bool UIItemListForm::VerifyItemRenameFunc(UIItemListForm::Node* Node)
{
	return VerifyItemRename.empty() || VerifyItemRename(Node);
}

bool UIItemListForm::VerifyItemMoveFunc(UIItemListForm::Node* Node)
{
	return VerifyItemMove.empty() || VerifyItemMove(Node);
}

void UIItemListForm::EventRenameNode(Node* Node, const char* old_path, const char* new_path)
{
	EItemType type = TYPE_FOLDER;
	if (Node->IsObject())
	{
		type = TYPE_OBJECT;
		Node->Object->key = new_path;
	}
	if (!OnItemRenameEvent.empty())
		OnItemRenameEvent(*Node, old_path, new_path, type);
}

void UIItemListForm::EventRemoveNode(Node* Node, const char* path)
{
	if (!OnItemRemoveEvent.empty())
	{
		OnItemRemoveEvent(*Node);
	}
}

bool UIItemListForm::EventPreRemoveNode(Node* Node)
{
	if (!OnItemPreRemoveEvent.empty())
	{
		return OnItemPreRemoveEvent(*Node);
	}
	return true;
}

void UIItemListForm::ClearSelectedItems()
{
	for (auto ptr : m_SelectedItems)
	{
		ptr->selected = false;
	}
	m_SelectedItems.clear();
}

void UIItemListForm::ClearObject(Node* N)
{
	for (int i = N->Nodes.size() - 1; i >= 0; i--)
	{
		if (N->Nodes[i].IsObject())
		{
			N->Nodes.erase(N->Nodes.begin() + i);
		}
		else
		{
			ClearObject(&N->Nodes[i]);
		}
	}
}