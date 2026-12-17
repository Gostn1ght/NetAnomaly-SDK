#pragma once
#include <fswatcher/filewatch.hpp>

#include "ThmProperties.h"
#include "SpawnPalette.h"

class CContentView:
	public IEditorWnd
{
	friend class CLevelPreferences;

private:

	struct DragDropData 
	{
		xr_string FileName;
	};

	struct IconData 
	{
		ref_texture Icon;
		bool UseButtonColor = false;
	};

	struct HintItem
	{
		xr_string Name;
		ImVec2 Pos;
		bool Active = false;
	};

	struct FileOptData
	{
		xr_path File;
		bool IsDir = false;
		shared_str ISESect;
	};

	struct RenameObjectData
	{
		xr_string RenameBuf;
		xr_path Path{};
		bool Active{ false };
		bool Focus{ false };
		bool SetText{ false };
	};

	struct FolderNode
	{
		xr_string Name;
		xr_string FullPath;
		xr_vector<FolderNode> Children;
	};

	enum class EViewMode
	{
		Tile,
		List
	};

public:
	CContentView();
	virtual void Draw() override;
	void DrawHeader();
	void StartAssetImport(bool smoke = false);
	// Stable project dock; preview backends opt in without changing the Asset Browser.
	void OpenLogicWorkspace();
	void OpenAssetsWorkspace();
	void OpenGamePreviewWorkspace();
	void SetGamePreviewPanel(void (*Panel)());

	void FindFile();
	void DrawISEDir(size_t& HorBtnIter, const size_t IterCount);
	void DrawParticlesDir(size_t& HorBtnIter, const size_t IterCount);
	void DrawRootDir(size_t& HorBtnIter, const size_t& IterCount, xr_string& NextDir);
	void DrawOtherDir(size_t& HorBtnIter, const size_t IterCount, xr_string& NextDir);

	void ClearFileList();

	void RescanISEDirectory(const xr_string& path);
	void RescanParticlesDirectory(const xr_string& path);
	void RescanDirectory();

	virtual void Init();
	virtual void Destroy();
	virtual void ResetBegin();
	virtual void ResetEnd();

	void RemoveCustomIcon(const xr_string&);
	void LoadCustomIcons();

private:

	void DrawWorkspaceTabs();
	void DrawAssetsWorkspace();
	void DrawLogicWorkspace();
	void DrawAssetShortcuts();
	void DrawMountedAssetList();
	void GoToAssetFolder(const char* Alias, const char* Subdirectory);
	void RebuildMountedAssets();
	void RefreshMountedAssetFilter();
	enum class EMountedAssetKind { None, Textures, Meshes };
	void SelectMountedAssets(EMountedAssetKind Kind);
	enum class ELogicPage { Spawns, Routes, Traders, Npcs, NpcRoutes };
	struct MountedAssetEntry { xr_string Path, Caption; };

	bool WorkspaceDockInitialized = false;
	bool FocusWorkspace = false;
	int PendingWorkspaceTab = -1;
	ELogicPage LogicPage = ELogicPage::Spawns;
	LevelEditorSpawnPalette WorkspaceSpawnPalette;
	void (*GamePreviewPanel)() = nullptr;
	EMountedAssetKind MountedAssetKind = EMountedAssetKind::None;
	ImGuiTextFilter MountedAssetFilter;
	xr_vector<MountedAssetEntry> MountedAssets;
	xr_vector<size_t> VisibleMountedAssets;
	xr_vector<xr_string> MountedFolders;
	xr_string MountedAssetFolder;
	xr_string SelectedMountedPath;
	ref_texture SelectedMountedTexture;

	void CollectAllFolder();
	void PollAssetImport();
	void* AssetImportProcess = nullptr;
	bool AssetImportSmoke = false;
	void DrawFolderNode(FolderNode& Node);
	void DrawFolderTree();
	void DrawLayout();
	bool DrawItem(const FileOptData& FilePath, size_t& HorBtnIter, const size_t IterCount);
	bool DrawItemHelper(xr_path& FilePath, xr_string& FileName, const CContentView::FileOptData& InitFileName, CContentView::IconData* IconPtr, bool isSelected);
	bool DrawItemN(const FileOptData& FilePath, size_t& HorBtnIter, const size_t IterCount);
	bool DrawFormContext();
	bool DrawContext(const xr_path& Path);
	bool Contains(const ImVec2&);
	IconData& GetTexture(const xr_string& IconPath);

	xr_map<xr_string, FileOptData> ScanConfigs(const xr_string& StartPath);
	void ScanConfigsRecursive(xr_map<xr_string, CContentView::FileOptData>& TempPath, const xr_string& ParseStr);
	void CheckFileNameRecursive(xr_path&FilePath, const xr_string&) const;

	bool CheckFile(const xr_path& File) const;

	void CopyAction(/*const xr_path&*/) /*const*/;
	void PasteAction(const xr_string&) /*const*/;
	void DeleteAction(const xr_path&) /*const*/;
	void CutAction(/*const xr_path&*/) /*const*/;
	void CreateAction() /*const*/;
	void RenameAction(const xr_path& FilePath,const xr_string NewName);

	void RenameActionActivate(const xr_path& Path);
	void RenameActionEnd();

	bool ShouldTheFileHaveTHM(const xr_path&) const;

	void AcceptDragDropAction(const CContentView::FileOptData& );
	bool BeginDragDropAction(xr_path&, xr_string&, const CContentView::FileOptData&, CContentView::IconData*);

	void LoadExtDest();
private:
	EViewMode ViewMode = EViewMode::Tile;

	HintItem CurrentItemHint;

	DragDropData Data;
	xr_vector<FileOptData> Files;
	filewatch::FileWatch<std::string>* WatcherPtr;

	ref_texture MenuIcon;

	xr_vector<xr_path> SelectedObjects;
	mutable xr_vector <xr_path> CopiedObjects;

	RenameObjectData RenameObject;
	//mutable xr_path CopyObjectPath;
	mutable bool IsCutting;

	xr_string CurrentDir;
	xr_string RootDir;
	xr_string LogsDir;
	ImVec2 BtnSize{};

	xr_hash_map<xr_string, IconData> Icons;

	xr_hash_map<xr_string, void*> ParticlesCache;
	xr_hash_map<xr_string, xr_string> ExtDesc;

	bool IsDelWatcher = false;
	bool IsSpawnElement = false;
	bool IsParticles = false;
	bool IsFindResult = false;

	bool IsThmMode = false;
	bool IsTempMode = false;

	bool IsWndDestroyed = false;
	xr_string VirtualPath;
	string32 FindStr = {};

	volatile xr_atomic_bool NeedRescan = false;

	float TextHeight = 0.f;

	CUIThmProperties ThmPropWnd;
	xr_vector<xr_string> GameDialogs;
	xr_vector<xr_string> DirCollection;
	FolderNode Root{ "root" };
};

extern CContentView* GContentView;
