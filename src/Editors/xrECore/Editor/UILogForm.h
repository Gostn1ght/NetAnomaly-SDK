#pragma once

class ECORE_API UILogForm 
{
	friend class CLevelPreferences;

public:
	static void AddMessage( const xr_string& msg);
	static void Show();
	static void SetActive();
	static void Hide();
	static void Update();
	using SidebarToggle = void (*)(bool);
	static void SetSidebarToggle(SidebarToggle toggle);
	static void RequestVisible(bool shown);
	static void DrawEmbedded();
	static void Destroy();

	static void Clear();
	static bool ClearInPIE();

private:
	static xr_vector<xr_string>*List;
	static xr_vector<xr_string>* GetList();
	static void DrawContents(bool compact, bool& firstRun);
	static xr_vector<bool*> SelectedItems;
	static bool bAutoScroll;
	static bool bClearInPIE;
	static string_path Filter;
	static string_path Exec;
};