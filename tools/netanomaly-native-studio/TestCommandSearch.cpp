#include <cassert>
#include <string>
#include "../../src/Editors/Studio/CommandSearch.h"

int main()
{
	using namespace NetAnomaly::CommandSearch;
	std::string Name = "Models & Animation Модели и анимация КОСТИ ЁЖ";
	Fold(Name);
	assert(Matches(Name, "  "));
	assert(Matches(Name, "  моде   anim "));
	assert(Matches(Name, "кости"));
	assert(Matches(Name, "ёж"));
	assert(!Matches(Name, "кости частицы"));
	assert(!Matches(Name, "shader"));
}
