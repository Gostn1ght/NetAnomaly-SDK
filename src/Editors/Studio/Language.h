#pragma once
#include <cstdlib>

namespace NetAnomaly
{
inline bool English()
{
	const char* Language = std::getenv("NETANOMALY_LANGUAGE");
	return Language && Language[0] == 'E';
}

inline const char* WorkspaceTitle(int Index)
{
	const char* Names[] = {"Level", "Models & Animation", "Terrain", "Materials", "Particles"};
	const char* Localized[] = {"\xd0\xa3\xd1\x80\xd0\xbe\xd0\xb2\xd0\xb5\xd0\xbd\xd1\x8c", "\xd0\x9c\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbb\xd0\xb8 \xd0\xb8 \xd0\xb0\xd0\xbd\xd0\xb8\xd0\xbc\xd0\xb0\xd1\x86\xd0\xb8\xd1\x8f", "\xd0\xa0\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84", "\xd0\x9c\xd0\xb0\xd1\x82\xd0\xb5\xd1\x80\xd0\xb8\xd0\xb0\xd0\xbb\xd1\x8b", "\xd0\xa7\xd0\xb0\xd1\x81\xd1\x82\xd0\xb8\xd1\x86\xd1\x8b"};
	return English() ? Names[Index] : Localized[Index];
}

inline const char* Label(const char* EnglishText, const char* RussianText)
{
	return English() ? EnglishText : RussianText;
}

inline const char* TerrainTitle()
{
	return NetAnomaly::Label("Terrain###TerrainProject", "\xd0\xa0\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84###TerrainProject");
}

inline const char* BrushTitle()
{
	return NetAnomaly::Label("Brush settings###TerrainBrush", "\xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8 \xd0\xba\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8###TerrainBrush");
}
}
