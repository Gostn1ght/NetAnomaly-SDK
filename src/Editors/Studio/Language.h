#pragma once
#include <cstdlib>

namespace NetAnomaly
{
inline bool English()
{
	static const bool Enabled = []()
	{
		const char* Language = std::getenv("NETANOMALY_LANGUAGE");
		return Language && Language[0] == 'E';
	}();
	return Enabled;
}

inline const char* Label(const char* EnglishText, const char* RussianText)
{
	return English() ? EnglishText : RussianText;
}
}
