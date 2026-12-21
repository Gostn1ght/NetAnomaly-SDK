#pragma once
class EDetailManager;
class TUI_CustomControl;
class CCustomObject;

// View-only preferences and rendering/brush integration scoped to LevelEditor.
namespace SdkGrass
{
TUI_CustomControl* CreateControl(EDetailManager* manager);
bool ShowGrass();
ObjectList* RenderGrounds();
void OnGrassSync(EDetailManager* manager);
void ForgetGround(CCustomObject* object);
bool CleanView();
void SetCleanView(bool Clean);
bool HideTool(int classId);
bool HideObject(CCustomObject* object);
void DrawMenu();
void DrawScenePreview();
void DrawPanel();
void DrawRing();
void NoteDraw(EDetailManager& manager);
bool RunNativeQa();
bool AimTerrainQa();
void UpdateHover();
void FinishStroke();
void ApplyLaunchView(bool focusCordon);
}

