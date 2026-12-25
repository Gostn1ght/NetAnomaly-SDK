#pragma once
#include <string_view>

namespace NetAnomaly::CommandSearch
{
	// Case folding for the two Studio UI languages. Keep UTF-8 bytes intact
	// outside those alphabets and never depend on the Windows ANSI code page.
	template<class String>
	void Fold(String& Text)
	{
		for (size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = static_cast<unsigned char>(Text[I]);
			if (C >= 'A' && C <= 'Z')
			{
				Text[I] = char(C + 32);
			}
			else if (C == 0xd0 && I + 1 < Text.size())
			{
				const auto Next = static_cast<unsigned char>(Text[I + 1]);
				if (Next == 0x81)
				{
					Text[I] = char(0xd1);
					Text[I + 1] = char(0x91);
				}
				else if (Next >= 0x90 && Next <= 0xaf)
				{
					Text[I] = char(Next >= 0xa0 ? 0xd1 : 0xd0);
					Text[I + 1] = char(Next >= 0xa0 ? Next - 32 : Next + 32);
				}
				++I;
			}
		}
	}

	inline bool Matches(std::string_view Haystack, std::string_view Query)
	{
		while (!Query.empty())
		{
			const size_t Start = Query.find_first_not_of(" \t");
			if (Start == std::string_view::npos)
			{
				break;
			}
			Query.remove_prefix(Start);
			const size_t End = Query.find_first_of(" \t");
			if (Haystack.find(Query.substr(0, End)) == std::string_view::npos)
			{
				return false;
			}
			if (End == std::string_view::npos)
			{
				break;
			}
			Query.remove_prefix(End);
		}
		return true;
	}
}
