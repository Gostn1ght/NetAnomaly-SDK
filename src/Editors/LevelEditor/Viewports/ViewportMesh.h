#pragma once
#include "IViewport.h"

class CViewportMesh final : public IViewport
{
public:
	CViewportMesh();
	~CViewportMesh() override;
	void Draw() override;
	void Render() override;

	static void Open(const xr_string& File);
	static void RequestPreview();
	static void RequestLevel();
	static bool Active();
	static void Update();
	static void Shutdown();
	static void DrawWorkspace();
	static void DrawControls();
	static void CheckTransition();

private:
	CEditableObject* Mesh = nullptr;
	bool Focus = false;
	u32 RenderCount = 0;
};
