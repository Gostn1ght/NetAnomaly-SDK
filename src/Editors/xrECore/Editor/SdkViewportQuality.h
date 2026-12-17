#pragma once
ECORE_API void SdkSetTerrainPreview(bool enabled);
ECORE_API bool SdkTerrainPreview();
ECORE_API bool SdkUseLegacyTerrainQa();
ECORE_API void SdkSetTerrainBaseline(bool enabled);
ECORE_API void SdkSetLegacyMeshPass(bool enabled);
ECORE_API bool SdkLegacyMeshPass();
ECORE_API bool SdkSaveViewportFrame(const char* path);
