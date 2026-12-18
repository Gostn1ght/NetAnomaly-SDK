#include "LauncherModel.h"
#include <cassert>
#include <set>
using namespace NetAnomaly::Studio;
int main()
{
    const auto all=Filter(Category::All,L"");
    assert(all.size()==5 && (all==std::vector<std::size_t>{0,1,2,3,4}));
    assert((Filter(Category::World,L"")==std::vector<std::size_t>{0,2}));
    assert((Filter(Category::Visuals,L"")==std::vector<std::size_t>{3,4}));
    assert((Filter(Category::Characters,L"")==std::vector<std::size_t>{1}));
    assert((Filter(Category::All,L"  МОДЕЛИ ")==std::vector<std::size_t>{1}));
    assert((Filter(Category::All,L".OGF")==std::vector<std::size_t>{1}));
    assert((Filter(Category::All,L"LANDSCAPE")==std::vector<std::size_t>{2}));
    assert(Filter(Category::World,L"material").empty());
    assert(Filter(Category::All,L"unknown edit mode").empty());
    assert(Contains(L"Ёж",L"ёЖ") && !Contains(L"Я",L"A"));
    assert(KeepSelection(all,4)==4 && KeepSelection({},0)==Tools.size());
    assert(KeepSelection(Filter(Category::World,L""),1)==0);
    assert(StepSelection(all,0,-1)==0 && StepSelection(all,0,3)==3 && StepSelection(all,3,3)==4);
    assert(StepSelection({},1,3)==Tools.size());
    std::set<std::wstring_view> dlls;
    for(const auto& a:Tools){assert(a.Dll.starts_with(L"Studio.") && a.Dll.ends_with(L".dll"));assert(a.Dll.find_first_of(L"/\\:")==std::wstring_view::npos);assert(dlls.insert(a.Dll).second);}
}
