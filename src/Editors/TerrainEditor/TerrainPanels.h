#pragma once
#include "../Studio/Language.h"

namespace NetAnomaly
{
inline const char* TerrainPanelTitle()
{
	return NetAnomaly::Label("\xef\x9b\xbc" "  Terrain###TerrainProject", "\xef\x9b\xbc" "  \xd0\xa0\xd0\xb5\xd0\xbb\xd1\x8c\xd0\xb5\xd1\x84###TerrainProject");
}
inline const char* BrushPanelTitle()
{
	return NetAnomaly::Label("\xef\x87\xbc" "  Brush settings###TerrainBrush", "\xef\x87\xbc" "  \xd0\x9d\xd0\xb0\xd1\x81\xd1\x82\xd1\x80\xd0\xbe\xd0\xb9\xd0\xba\xd0\xb8 \xd0\xba\xd0\xb8\xd1\x81\xd1\x82\xd0\xb8###TerrainBrush");
}
}
