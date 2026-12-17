#pragma once
class CSceneObject;
namespace PlacementAssist
{
    void DrawPanel();
    void OnFrame();
    bool IsHighlighted(const CSceneObject* object);
    void Forget(const CSceneObject* object);
    // Opt-in QA: uses an off-scene duplicate; never saves or changes the map.
    bool RunPlacementSmoke();
}

